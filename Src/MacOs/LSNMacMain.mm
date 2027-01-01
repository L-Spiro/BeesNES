/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The macOS (Cocoa) front end.  Software rendering through the software filters, OpenAL audio, keyboard and USB controller input.
 *
 * Usage: open BeesNES.app (File > Open... or a ROM or ZIP passed as the first argument).
 */

#ifdef __APPLE__

#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>

#include "../Input/LSNControllerManager.h"
#include "../Input/LSNKeyboardState.h"
#include "../Portable/LSNPortableCheatsModel.h"
#include "../Portable/LSNPortableEmulator.h"
#include "../Portable/LSNPortableInputModels.h"
#include "../Portable/LSNPortableStrings.h"
#include "../Utilities/LSNUtilities.h"
#include "LSNMacAboutWindow.h"
#include "LSNMacAudioWindow.h"
#include "LSNMacCheatsWindow.h"
#include "LSNMacInputMovieWindow.h"
#include "LSNMacPatchWindow.h"
#include "LSNMacVideoRecordingWindow.h"
#include "LSNMacVideoWindow.h"
#include "LSNMacWavEditorWindow.h"
#include "LSNMacInputWindows.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

/**
 * Protocol LSNCheatKeys
 * \brief Receives the key presses of the main window that can be cheat hotkeys.
 *
 * Description: Receives the key presses of the main window that can be cheat hotkeys (implemented by the application delegate).
 */
@protocol LSNCheatKeys
/**
 * Passes a key press of the main window to the cheat hotkeys.
 *
 * \param _peEvent The key-down event.
 */
- ( void )												cheatKeyDown:( NSEvent * )_peEvent;
@end

/**
 * Class LSNFrameView
 * \brief Draws the emulator's frames (already scaled to the view), letterboxed.
 *
 * Description: Draws the emulator's frames (already scaled to the view by the filters' bi-linear post-process), letterboxed.  The mouse
 *	cursor is hidden over the view in full screen.
 */
@interface LSNFrameView : NSView {
	/** The current frame image. */
	CGImageRef											m_iImage;
	/** The invisible cursor (full screen). */
	NSCursor *											m_pcBlank;
}
/** The display aspect ratio. */
@property ( nonatomic ) double							ratio;
/** If YES, the mouse cursor is hidden over the view. */
@property ( nonatomic ) BOOL							hideCursor;
/**
 * Replaces the frame being displayed.
 *
 * \param _pui32Pixels The BGRA pixels.
 * \param _ui32Width The width of the frame.
 * \param _ui32Height The height of the frame.
 */
- ( void )												showPixels:( const uint32_t * )_pui32Pixels width:( uint32_t )_ui32Width height:( uint32_t )_ui32Height;
/**
 * Gets the letterboxed area in which the frame is drawn.
 *
 * \return Returns the area in view coordinates.
 */
- ( NSRect )											frameRect;
/**
 * Clears the frame shown by the view.
 */
- ( void )												clearPixels;
@end

/**
 * Class LSNMetalView
 * \brief A layer-backed view whose CAMetalLayer the Vulkan (MoltenVK) GPU filters draw to.
 *
 * Description: A layer-backed view whose CAMetalLayer the Vulkan (MoltenVK) GPU filters draw to.
 */
@interface LSNMetalView : NSView
@end

@implementation LSNMetalView
/**
 * Lets the view use its layer directly.
 *
 * \return Returns YES.
 */
- ( BOOL )												wantsUpdateLayer { return YES; }

/**
 * Creates the opaque CAMetalLayer that backs the view.
 *
 * \return Returns the layer.
 */
- ( CALayer * )											makeBackingLayer {
	CAMetalLayer * pmlLayer = [CAMetalLayer layer];
	pmlLayer.opaque = YES;
	return pmlLayer;
}

/**
 * Tells AppKit that the view draws every pixel.
 *
 * \return Returns YES.
 */
- ( BOOL )												isOpaque { return YES; }

/**
 * Lets mouse events pass through the view.
 *
 * \param _pPoint The point.
 * \return Returns nil.
 */
- ( NSView * )											hitTest:( NSPoint )_pPoint { return nil; }
@end

@implementation LSNFrameView

/**
 * Releases the frame image.
 */
- ( void )												dealloc {
	if ( m_iImage ) { ::CGImageRelease( m_iImage ); }
}

/**
 * Indicates that the view is opaque.
 *
 * \return Returns YES.
 */
- ( BOOL )												isOpaque { return YES; }

/**
 * Lets the view receive key events.
 *
 * \return Returns YES.
 */
- ( BOOL )												acceptsFirstResponder { return YES; }

/**
 * Records a key press (and toggles full screen on Escape).
 *
 * \param _peEvent The event.
 */
- ( void )												keyDown:( NSEvent * )_peEvent {
	if ( !(_peEvent.modifierFlags & NSEventModifierFlagCommand) ) { lsn::CKeyboardState::SetKey( lsn::CKeyboardState::FromNative( _peEvent.keyCode ), true ); }
	if ( !_peEvent.isARepeat && [NSApp.delegate conformsToProtocol:@protocol( LSNCheatKeys )] ) {
		[(id<LSNCheatKeys>)NSApp.delegate cheatKeyDown:_peEvent];
	}
	if ( _peEvent.keyCode == 53 && !_peEvent.isARepeat ) {
		[self.window toggleFullScreen:nil];
	}
}

/**
 * Records a key release.
 *
 * \param _peEvent The event.
 */
- ( void )												keyUp:( NSEvent * )_peEvent {
	lsn::CKeyboardState::SetKey( lsn::CKeyboardState::FromNative( _peEvent.keyCode ), false );
}

/**
 * Records the press or release of a modifier key.
 *
 * \param _peEvent The event.
 */
- ( void )												flagsChanged:( NSEvent * )_peEvent {
	const uint32_t ui32Mask = lsn::CMacInputDialogs::ModifierMask( _peEvent.keyCode );
	if ( ui32Mask ) {
		lsn::CKeyboardState::SetKey( lsn::CKeyboardState::FromNative( _peEvent.keyCode ), (uint32_t( _peEvent.modifierFlags ) & ui32Mask) != 0 );
	}
}

/**
 * Clears the frame shown by the view.
 */
- ( void )												clearPixels {
	if ( m_iImage ) {
		::CGImageRelease( m_iImage );
		m_iImage = nullptr;
	}
	self.layer.contents = nil;
}

/**
 * Shows or hides the mouse cursor over the view.
 *
 * \param _bHide If YES, the cursor is hidden.
 */
- ( void )												setHideCursor:( BOOL )_bHide {
	_hideCursor = _bHide;
	if ( _bHide && !m_pcBlank ) {
		NSImage * piImage = [[NSImage alloc] initWithSize:NSMakeSize( 1.0, 1.0 )];
		m_pcBlank = [[NSCursor alloc] initWithImage:piImage hotSpot:NSZeroPoint];
	}
	[self.window invalidateCursorRectsForView:self];
	if ( _bHide ) { [m_pcBlank set]; }
	else { [[NSCursor arrowCursor] set]; }
}

/**
 * Sets the cursor rectangle (the invisible cursor over the whole view in full screen).
 */
- ( void )												resetCursorRects {
	if ( self.hideCursor && m_pcBlank ) { [self addCursorRect:self.bounds cursor:m_pcBlank]; }
}

/**
 * Gets the letterboxed area in which the frame is drawn.
 *
 * \return Returns the area in view coordinates.
 */
- ( NSRect )											frameRect {
	NSRect rBounds = [self bounds];
	const double dRatio = self.ratio > 0.0 ? self.ratio : (4.0 / 3.0);
	CGFloat fW = rBounds.size.width, fH = CGFloat( rBounds.size.width / dRatio );
	if ( fH > rBounds.size.height ) {
		fH = rBounds.size.height;
		fW = CGFloat( rBounds.size.height * dRatio );
	}
	NSRect rDst = NSMakeRect( (rBounds.size.width - fW) * 0.5, (rBounds.size.height - fH) * 0.5, fW, fH );
	return [self backingAlignedRect:rDst options:NSAlignAllEdgesNearest];
}

/**
 * Replaces the frame being displayed.
 *
 * \param _pui32Pixels The BGRA pixels.
 * \param _ui32Width The width of the frame.
 * \param _ui32Height The height of the frame.
 */
- ( void )												showPixels:( const uint32_t * )_pui32Pixels width:( uint32_t )_ui32Width height:( uint32_t )_ui32Height {
	if ( m_iImage ) {
		::CGImageRelease( m_iImage );
		m_iImage = nullptr;
	}
	const size_t sSize = size_t( _ui32Width ) * _ui32Height * sizeof( uint32_t );
	CFDataRef dData = ::CFDataCreate( kCFAllocatorDefault, reinterpret_cast<const UInt8 *>(_pui32Pixels), CFIndex( sSize ) );
	if ( !dData ) { return; }
	CGDataProviderRef dpProvider = ::CGDataProviderCreateWithCFData( dData );
	::CFRelease( dData );
	if ( !dpProvider ) { return; }
	CGColorSpaceRef csSpace = ::CGColorSpaceCreateWithName( kCGColorSpaceSRGB );
	m_iImage = ::CGImageCreate( _ui32Width, _ui32Height, 8, 32, size_t( _ui32Width ) * sizeof( uint32_t ), csSpace,
		kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst, dpProvider, nullptr, false, kCGRenderingIntentDefault );
	::CGColorSpaceRelease( csSpace );
	::CGDataProviderRelease( dpProvider );
	self.layer.contents = (__bridge id)m_iImage;
}

/**
 * Indicates that the view draws by setting its layer's contents (Core Animation scales and composites the frame on the GPU).
 *
 * \return Returns YES.
 */
- ( BOOL )												wantsUpdateLayer { return YES; }

/**
 * Sets up the layer (black, letterboxed, nearest-neighbor).
 */
- ( void )												updateLayer {
	self.layer.backgroundColor = [NSColor blackColor].CGColor;
	self.layer.contentsGravity = kCAGravityResizeAspect;
	self.layer.magnificationFilter = kCAFilterNearest;
	self.layer.contents = (__bridge id)m_iImage;
}

@end


/**
 * Class LSNAppDelegate
 * \brief Owns the emulator, the window, the settings, the menus, and the frame timer.
 *
 * Description: Owns the emulator, the window, the settings, the menus, and the frame timer.  The window resizes in steps of 1/8 scale, as
 *	on Windows.
 */
@interface LSNAppDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate, NSMenuDelegate, NSMenuItemValidation, LSNCheatKeys> {
	/** The emulator. */
	std::unique_ptr<lsn::CPortableEmulator>				m_ppeEmu;
	/** The window scale (the client area is the source height * scale tall), saved by the emulator (CPortableEmulator::SetScale()). */
	double												m_dScale;
	/** The last frame rendered by the emulator. */
	std::vector<uint32_t>								m_vFrame;
	/** The width of the last frame. */
	uint32_t											m_ui32FrameW;
	/** The height of the last frame. */
	uint32_t											m_ui32FrameH;
	/** The number of the last frame rendered by the emulator. */
	uint64_t											m_ui64Frame;
	/** A ROM Finder asked to open before launching finished. */
	NSString *											m_psPending;
	/** Set once the ROM database has been loaded. */
	BOOL												m_bDatabaseLoaded;
	/** The emulator's frame height (points at scale 1). */
	uint32_t											m_ui32SrcHeight;
	/** The display aspect ratio. */
	double												m_dRatio;
	/** Set if audio started. */
	BOOL												m_bAudioStarted;
	/** Set from when the window starts entering full screen until it has left it. */
	BOOL												m_bFullScreen;
	/** When the status line was last printed. */
	CFAbsoluteTime										m_atLastStatus;
	/** The frame number at the last status line. */
	uint64_t											m_ui64StatusFrame;
	/** The render time at the last status line, in microseconds. */
	uint64_t											m_ui64StatusRenderUs;
	/** The rendered-frame count at the last status line. */
	uint64_t											m_ui64StatusRendered;
	/** The number of frames shown. */
	uint64_t											m_ui64Shown;
	/** The number of frames shown at the last status line. */
	uint64_t											m_ui64StatusShown;
	/** The path of the last ROM loaded (for Reload ROM). */
	std::u16string										m_u16LastRom;
	/** The size of the Metal layer, in pixels. */
	CGSize												m_sMetalSize;
	/** The USB controller manager. */
	lsn::CControllerManager								m_cmControllers;
	/** The generation of the controller list last given to the emulator. */
	uint64_t											m_ui64ControllerGen;
	/** The options of the last input movie played. */
	lsn::LSN_INPUT_MOVIE_OPTIONS						m_imoInputMovie;
	/** The UTF-8 path of the last input movie played. */
	std::string											m_sInputMoviePath;
}
/** Keeps App Nap and timer coalescing off while the application runs. */
@property ( strong ) id<NSObject>						activity;
/** The window. */
@property ( strong ) NSWindow *							window;
/** The view that shows the frames. */
@property ( strong ) LSNFrameView *						view;
@property ( strong ) LSNMetalView *						metalView;
/** The frame timer. */
@property ( strong ) NSTimer *							timer;
/** The Open Recent menu. */
@property ( strong ) NSMenu *							recentMenu;
/**
 * Loads and starts a ROM (or a ROM inside a ZIP file).
 *
 * \param _pPath The ROM or ZIP path.
 * \param _psEntry The ZIP entry, or nil to ask when the ZIP holds more than 1 ROM.
 * \return Returns YES if the ROM was loaded.
 */
- ( BOOL )												loadRom:( NSString * )_pPath entry:( NSString * )_psEntry;
@end

namespace {

	/**
	 * Converts UTF-16 to an NSString.
	 *
	 * \param _u16Text The text.
	 * \return Returns the NSString.
	 */
	NSString *											ToNs( const std::u16string &_u16Text ) {
		return [NSString stringWithCharacters:reinterpret_cast<const unichar *>(_u16Text.c_str()) length:_u16Text.size()];
	}

	/**
	 * Converts UTF-8 to an NSString.
	 *
	 * \param _pcText The text.
	 * \return Returns the NSString.
	 */
	NSString *											ToNs( const char * _pcText ) {
		return [NSString stringWithUTF8String:_pcText];
	}

	/**
	 * Converts an NSString to UTF-16.
	 *
	 * \param _psText The text.
	 * \return Returns the UTF-16 text.
	 */
	std::u16string										ToU16( NSString * _psText ) {
		std::u16string u16Ret;
		if ( !_psText ) { return u16Ret; }
		u16Ret.resize( _psText.length );
		[_psText getCharacters:reinterpret_cast<unichar *>(u16Ret.data()) range:NSMakeRange( 0, _psText.length )];
		return u16Ret;
	}

}	// namespace

@implementation LSNAppDelegate

/**
 * Gets the writable data folder (~/Library/Application Support/BeesNES).
 *
 * \return Returns the data folder.
 */
- ( std::filesystem::path )								dataFolder {
	NSArray<NSString *> * paSupport = NSSearchPathForDirectoriesInDomains( NSApplicationSupportDirectory, NSUserDomainMask, YES );
	if ( paSupport.count ) { return std::filesystem::path( [paSupport[0] fileSystemRepresentation] ) / "BeesNES"; }
	return std::filesystem::path( [NSHomeDirectory() fileSystemRepresentation] ) / "Library" / "Application Support" / "BeesNES";
}

/**
 * Gets the folder for temporary caches (~/Library/Caches/BeesNES).
 *
 * \return Returns the cache folder.
 */
- ( std::filesystem::path )								cacheFolder {
	NSArray<NSString *> * paCaches = NSSearchPathForDirectoriesInDomains( NSCachesDirectory, NSUserDomainMask, YES );
	if ( paCaches.count ) { return std::filesystem::path( [paCaches[0] fileSystemRepresentation] ) / "BeesNES"; }
	return std::filesystem::path( [NSHomeDirectory() fileSystemRepresentation] ) / "Library" / "Caches" / "BeesNES";
}

/**
 * Gets the client (content) size for a scale (as CMainWindow::FinalWidth()/FinalHeight() on Windows).
 *
 * \param _dScale The scale.
 * \return Returns the content size.
 */
- ( NSSize )											contentSizeForScale:( double )_dScale {
	return NSMakeSize( CGFloat( std::round( m_ui32SrcHeight * _dScale * m_dRatio ) ), CGFloat( std::round( m_ui32SrcHeight * _dScale ) ) );
}

/**
 * Adds a menu item that this object handles.
 *
 * \param _pmMenu The menu.
 * \param _pcTitle The UTF-8 title.
 * \param _sAction The action.
 * \param _iTag The tag.
 * \return Returns the item.
 */
- ( NSMenuItem * )										addItem:( NSMenu * )_pmMenu title:( const char * )_pcTitle action:( SEL )_sAction tag:( NSInteger )_iTag {
	NSMenuItem * pmiItem = [_pmMenu addItemWithTitle:ToNs( _pcTitle ) action:_sAction keyEquivalent:@""];
	pmiItem.target = self;
	pmiItem.tag = _iTag;
	return pmiItem;
}

/**
 * Creates the menus:  the application menu, File, Edit (the standard text-editing commands, sent to whichever control has the keyboard focus), Game, Options, Tools, and Help.
 */
- ( void )												createMenus {
	NSMenu * pmBar = [[NSMenu alloc] init];

	NSMenuItem * pmiApp = [[NSMenuItem alloc] init];
	[pmBar addItem:pmiApp];
	NSMenu * pmApp = [[NSMenu alloc] init];
	[self addItem:pmApp title:lsn::CPortableStrings::m_pcAboutBeesNes action:@selector( showAbout: ) tag:0];
	[pmApp addItem:[NSMenuItem separatorItem]];
	[pmApp addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcQuit ) action:@selector( terminate: ) keyEquivalent:@"q"];
	[pmiApp setSubmenu:pmApp];

	NSMenuItem * pmiFile = [[NSMenuItem alloc] init];
	[pmBar addItem:pmiFile];
	NSMenu * pmFile = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcFile )];
	NSMenuItem * pmiOpen = [self addItem:pmFile title:lsn::CPortableStrings::m_pcOpenRom action:@selector( openDocument: ) tag:0];
	pmiOpen.keyEquivalent = @"o";
	NSMenuItem * pmiRecent = [pmFile addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcOpenRecent ) action:nil keyEquivalent:@""];
	self.recentMenu = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcOpenRecent )];
	self.recentMenu.delegate = self;
	[pmiRecent setSubmenu:self.recentMenu];
	[pmiFile setSubmenu:pmFile];

	NSMenuItem * pmiEdit = [[NSMenuItem alloc] init];
	[pmBar addItem:pmiEdit];
	NSMenu * pmEdit = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcEdit )];
	[pmEdit addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcEditUndo ) action:@selector( undo: ) keyEquivalent:@"z"];
	NSMenuItem * pmiRedo = [pmEdit addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcEditRedo ) action:@selector( redo: ) keyEquivalent:@"z"];
	pmiRedo.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagShift;
	[pmEdit addItem:[NSMenuItem separatorItem]];
	[pmEdit addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcEditCut ) action:@selector( cut: ) keyEquivalent:@"x"];
	[pmEdit addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcEditCopy ) action:@selector( copy: ) keyEquivalent:@"c"];
	[pmEdit addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcEditPaste ) action:@selector( paste: ) keyEquivalent:@"v"];
	[pmEdit addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcEditDelete ) action:@selector( delete: ) keyEquivalent:@""];
	[pmEdit addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcWeSelectAll ) action:@selector( selectAll: ) keyEquivalent:@"a"];
	[pmiEdit setSubmenu:pmEdit];

	NSMenuItem * pmiGame = [[NSMenuItem alloc] init];
	[pmBar addItem:pmiGame];
	NSMenu * pmGame = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcGame )];
	pmGame.autoenablesItems = YES;
	NSMenuItem * pmiPause = [self addItem:pmGame title:lsn::CPortableStrings::m_pcPause action:@selector( togglePause: ) tag:0];
	pmiPause.keyEquivalent = [NSString stringWithFormat:@"%C", unichar( NSF2FunctionKey )];
	pmiPause.keyEquivalentModifierMask = 0;
	[pmGame addItem:[NSMenuItem separatorItem]];
	NSMenuItem * pmiReset = [self addItem:pmGame title:lsn::CPortableStrings::m_pcReset action:@selector( resetRom: ) tag:0];
	pmiReset.keyEquivalent = [NSString stringWithFormat:@"%C", unichar( NSF1FunctionKey )];
	pmiReset.keyEquivalentModifierMask = 0;
	NSMenuItem * pmiPowerCycle = [self addItem:pmGame title:lsn::CPortableStrings::m_pcPowerCycle action:@selector( powerCycle: ) tag:0];
	pmiPowerCycle.keyEquivalent = [NSString stringWithFormat:@"%C", unichar( NSF1FunctionKey )];
	pmiPowerCycle.keyEquivalentModifierMask = NSEventModifierFlagControl;
	[self addItem:pmGame title:lsn::CPortableStrings::m_pcReloadRom action:@selector( reloadRom: ) tag:0];
	[pmGame addItem:[NSMenuItem separatorItem]];
	[self addItem:pmGame title:lsn::CPortableStrings::m_pcPowerOff action:@selector( powerOff: ) tag:0];
	[pmiGame setSubmenu:pmGame];

	NSMenuItem * pmiOptions = [[NSMenuItem alloc] init];
	[pmBar addItem:pmiOptions];
	NSMenu * pmOptions = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcOptions )];
	NSMenuItem * pmiSize = [pmOptions addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcVideoSize ) action:nil keyEquivalent:@""];
	NSMenu * pmSize = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcVideoSize )];
	for ( size_t I = 0; I < std::size( lsn::CPortableStrings::m_siSizes ); ++I ) {
		[self addItem:pmSize title:lsn::CPortableStrings::m_siSizes[I].pcText action:@selector( setVideoSize: ) tag:NSInteger( I )];
	}
	[pmiSize setSubmenu:pmSize];
	NSMenuItem * pmiFull = [self addItem:pmOptions title:lsn::CPortableStrings::m_pcFullScreen action:@selector( toggleFull: ) tag:0];
	pmiFull.keyEquivalent = @"\e";
	pmiFull.keyEquivalentModifierMask = 0;
	NSMenuItem * pmiFilter = [pmOptions addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcVideoFilter ) action:nil keyEquivalent:@""];
	NSMenu * pmFilter = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcVideoFilter )];
	for ( const auto & fiThis : lsn::CPortableStrings::m_fiFilters ) {
		if ( fiThis.bSeparatorBefore ) { [pmFilter addItem:[NSMenuItem separatorItem]]; }
		[self addItem:pmFilter title:fiThis.pcText action:@selector( setVideoFilter: ) tag:NSInteger( fiThis.fFilter )];
	}
#ifdef LSN_VULKAN1
	[pmFilter addItem:[NSMenuItem separatorItem]];
	NSMenuItem * pmiVulkan = [pmFilter addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcVulkan ) action:nil keyEquivalent:@""];
	NSMenu * pmVulkan = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcVulkan )];
	for ( const auto & fiThis : lsn::CPortableStrings::m_fiVulkanFilters ) {
		if ( fiThis.bSeparatorBefore ) { [pmVulkan addItem:[NSMenuItem separatorItem]]; }
		[self addItem:pmVulkan title:fiThis.pcText action:@selector( setVideoFilter: ) tag:NSInteger( fiThis.fFilter )];
	}
	[pmiVulkan setSubmenu:pmVulkan];
#endif
	[pmiFilter setSubmenu:pmFilter];
	NSMenuItem * pmiRegion = [pmOptions addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcRegion ) action:nil keyEquivalent:@""];
	NSMenu * pmRegion = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcRegion )];
	for ( size_t I = 0; I < std::size( lsn::CPortableStrings::m_riRegions ); ++I ) {
		[self addItem:pmRegion title:lsn::CPortableStrings::m_riRegions[I].pcText action:@selector( setRegion: ) tag:NSInteger( I )];
		if ( I == 0 ) { [pmRegion addItem:[NSMenuItem separatorItem]]; }
	}
	[pmiRegion setSubmenu:pmRegion];
	[pmOptions addItem:[NSMenuItem separatorItem]];
	[self addItem:pmOptions title:lsn::CPortableStrings::m_pcInput action:@selector( showInput: ) tag:0];
	[self addItem:pmOptions title:lsn::CPortableStrings::m_pcVideo action:@selector( showVideo: ) tag:0];
	[self addItem:pmOptions title:lsn::CPortableStrings::m_pcAudio action:@selector( showAudio: ) tag:0];
	[pmiOptions setSubmenu:pmOptions];

	NSMenuItem * pmiTools = [[NSMenuItem alloc] init];
	[pmBar addItem:pmiTools];
	NSMenu * pmTools = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcTools )];
	[self addItem:pmTools title:lsn::CPortableStrings::m_pcPatchMenu action:@selector( showPatch: ) tag:0];
	[self addItem:pmTools title:lsn::CPortableStrings::m_pcWeWavEditor action:@selector( showWavEditor: ) tag:0];
	[self addItem:pmTools title:lsn::CPortableStrings::m_pcCheatsMenu action:@selector( showCheats: ) tag:0];
	[pmTools addItem:[NSMenuItem separatorItem]];
	NSMenuItem * pmiRecord = [self addItem:pmTools title:lsn::CPortableStrings::m_pcVrRecordVideo action:nil tag:0];
	NSMenu * pmRecord = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcVrRecordVideo )];
	NSMenuItem * pmiRecordToggle = [self addItem:pmRecord title:lsn::CPortableStrings::m_pcVrRecord action:@selector( toggleRecording: ) tag:0];
	pmiRecordToggle.keyEquivalent = [NSString stringWithFormat:@"%C", unichar( NSF9FunctionKey )];
	pmiRecordToggle.keyEquivalentModifierMask = 0;
	[pmRecord addItem:[NSMenuItem separatorItem]];
	[self addItem:pmRecord title:lsn::CPortableStrings::m_pcVrRecordingSettings action:@selector( showRecordingSettings: ) tag:0];
	[self addItem:pmRecord title:lsn::CPortableStrings::m_pcOpenMoviesFolder action:@selector( openOutputFolder: ) tag:lsn::CBeesNes::LSN_OF_MOVIES];
	[pmiRecord setSubmenu:pmRecord];

	NSMenuItem * pmiScreenshotMenu = [self addItem:pmTools title:lsn::CPortableStrings::m_pcScreenshotMenu action:nil tag:0];
	NSMenu * pmScreenshot = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcScreenshotMenu )];
	NSMenuItem * pmiScreenshot = [self addItem:pmScreenshot title:lsn::CPortableStrings::m_pcScreenshot action:@selector( takeScreenshot: ) tag:0];
	pmiScreenshot.keyEquivalent = [NSString stringWithFormat:@"%C", unichar( NSF3FunctionKey )];
	pmiScreenshot.keyEquivalentModifierMask = 0;
	[pmScreenshot addItem:[NSMenuItem separatorItem]];
	[self addItem:pmScreenshot title:lsn::CPortableStrings::m_pcOpenScreenshotsFolder action:@selector( openOutputFolder: ) tag:lsn::CBeesNes::LSN_OF_SCREENSHOTS];
	[pmiScreenshotMenu setSubmenu:pmScreenshot];

	NSMenuItem * pmiSignalMenu = [self addItem:pmTools title:lsn::CPortableStrings::m_pcSignalMenu action:nil tag:0];
	NSMenu * pmSignal = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcSignalMenu )];
	NSMenuItem * pmiExportSignal = [self addItem:pmSignal title:lsn::CPortableStrings::m_pcExportSignal action:@selector( exportPpuSignal: ) tag:0];
	pmiExportSignal.keyEquivalent = [NSString stringWithFormat:@"%C", unichar( NSF4FunctionKey )];
	pmiExportSignal.keyEquivalentModifierMask = 0;
	[pmSignal addItem:[NSMenuItem separatorItem]];
	[self addItem:pmSignal title:lsn::CPortableStrings::m_pcOpenSignalsFolder action:@selector( openOutputFolder: ) tag:lsn::CBeesNes::LSN_OF_SIGNALS];
	[pmiSignalMenu setSubmenu:pmSignal];

	NSMenuItem * pmiPlaybackMenu = [self addItem:pmTools title:lsn::CPortableStrings::m_pcImInputPlayback action:nil tag:0];
	NSMenu * pmPlayback = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcImInputPlayback )];
	[self addItem:pmPlayback title:lsn::CPortableStrings::m_pcImPlayInputMovie action:@selector( playInputMovie: ) tag:0];
	[self addItem:pmPlayback title:lsn::CPortableStrings::m_pcImStopPlayback action:@selector( stopInputMovie: ) tag:0];
	[pmPlayback addItem:[NSMenuItem separatorItem]];
	[self addItem:pmPlayback title:lsn::CPortableStrings::m_pcImFindMoviesMenu action:@selector( findInputMovies: ) tag:0];
	[pmiPlaybackMenu setSubmenu:pmPlayback];
	[pmTools addItem:[NSMenuItem separatorItem]];
	[self addItem:pmTools title:lsn::CPortableStrings::m_pcOpenBeesNesFolder action:@selector( openOutputFolder: ) tag:lsn::CBeesNes::LSN_OF_DATA];
	[pmiTools setSubmenu:pmTools];

	NSMenuItem * pmiHelp = [[NSMenuItem alloc] init];
	[pmBar addItem:pmiHelp];
	NSMenu * pmHelp = [[NSMenu alloc] initWithTitle:ToNs( lsn::CPortableStrings::m_pcHelp )];
	[self addItem:pmHelp title:lsn::CPortableStrings::m_pcAboutMenu action:@selector( showAbout: ) tag:0];
	[pmiHelp setSubmenu:pmHelp];

	[NSApp setMainMenu:pmBar];
	[NSApp setHelpMenu:pmHelp];
}

/**
 * Creates the menu and window, starts audio, then opens a ROM from the command line or asks for one.
 *
 * \param _nNotification The notification.
 */
- ( void )												applicationDidFinishLaunching:( NSNotification * )_nNotification {
	// Emulation needs 1-millisecond timer accuracy; without this, macOS can throttle the emulation thread.
	self.activity = [[NSProcessInfo processInfo] beginActivityWithOptions:(NSActivityUserInitiated | NSActivityLatencyCritical)
		reason:@"Emulating"];
	m_bAudioStarted = lsn::CPortableEmulator::InitializeAudio();
	::fprintf( stderr, "BeesNES: audio %s.\n", m_bAudioStarted ? "started" : "failed to start" );
	lsn::CPortableEmulator::SetFolders( std::filesystem::path( [[[NSBundle mainBundle] resourcePath] fileSystemRepresentation] ), [self dataFolder], [self cacheFolder] );
	m_ppeEmu = std::make_unique<lsn::CPortableEmulator>();
	m_ppeEmu->LoadSettings();
	m_dScale = m_ppeEmu->Scale();
	lsn::CStdControllerModel::m_fKeyName = []( uint32_t _ui32Code ) { return lsn::CMacInputDialogs::KeyName( _ui32Code ); };
	m_cmControllers.Start();
	m_ui64ControllerGen = m_cmControllers.Generation();
	m_ppeEmu->UpdatePeripherals( m_cmControllers.Controllers() );
	m_ui64Frame = ~0ULL;
	m_ui32SrcHeight = 240;
	m_dRatio = m_ppeEmu->Ratio();

	[self createMenus];

	NSSize sContent = [self contentSizeForScale:m_dScale];
	NSRect rFrame = NSMakeRect( 0, 0, sContent.width, sContent.height );
	self.window = [[NSWindow alloc] initWithContentRect:rFrame
		styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable)
		backing:NSBackingStoreBuffered defer:NO];
	self.window.releasedWhenClosed = NO;
	self.window.title = ToNs( lsn::CPortableStrings::m_pcBeesNes );
	self.window.delegate = self;
	self.window.collectionBehavior = NSWindowCollectionBehaviorFullScreenPrimary;
	self.window.contentMinSize = [self contentSizeForScale:1.0 / lsn::CBeesNes::LSN_SCALE_STEPS];
	self.view = [[LSNFrameView alloc] initWithFrame:rFrame];
	self.view.wantsLayer = YES;
	self.view.layerContentsRedrawPolicy = NSViewLayerContentsRedrawOnSetNeedsDisplay;
	self.view.ratio = m_dRatio;
	self.window.contentView = self.view;
	self.metalView = [[LSNMetalView alloc] initWithFrame:self.view.bounds];
	self.metalView.wantsLayer = YES;
	self.metalView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
	self.metalView.hidden = YES;
	[self.view addSubview:self.metalView];
	{
		const NSSize sPixels = [self.metalView convertSizeToBacking:self.metalView.bounds.size];
		CAMetalLayer * pmlLayer = (CAMetalLayer *)self.metalView.layer;
		pmlLayer.contentsScale = self.window.backingScaleFactor;
		pmlLayer.drawableSize = sPixels;
		m_sMetalSize = sPixels;
		lsn::CPortableEmulator::SetVulkanTarget( (__bridge void *)pmlLayer, uint32_t( std::max( sPixels.width, 1.0 ) ), uint32_t( std::max( sPixels.height, 1.0 ) ) );
	}
	m_ppeEmu->SetFilter( m_ppeEmu->PreferredFilter() );
	[self.window center];
	[self.window makeKeyAndOrderFront:nil];
	[self.window makeFirstResponder:self.view];
	[NSApp activateIgnoringOtherApps:YES];

	self.timer = [NSTimer scheduledTimerWithTimeInterval:(1.0 / 120.0) target:self selector:@selector( pollFrame: ) userInfo:nil repeats:YES];
	[[NSRunLoop currentRunLoop] addTimer:self.timer forMode:NSRunLoopCommonModes];

	if ( m_psPending ) {
		NSString * psPath = m_psPending;
		m_psPending = nil;
		if ( [self loadRom:psPath entry:nil] ) { return; }
	}
	NSArray<NSString *> * paArgs = [[NSProcessInfo processInfo] arguments];
	for ( NSUInteger I = 1; I < paArgs.count; ++I ) {
		if ( [paArgs[I] hasPrefix:@"-"] ) {
			++I;
			continue;
		}
		BOOL bDir = NO;
		if ( [[NSFileManager defaultManager] fileExistsAtPath:paArgs[I] isDirectory:&bDir] && !bDir ) {
			if ( [self loadRom:paArgs[I] entry:nil] ) { return; }
		}
	}
}

/**
 * Opens a ROM from Finder ("Open With" or dropped on the icon).
 *
 * \param _paApp The application.
 * \param _paUrls The files to open.
 */
- ( void )												application:( NSApplication * )_paApp openURLs:( NSArray<NSURL *> * )_paUrls {
	if ( !_paUrls.count ) { return; }
	if ( !self.window ) {
		m_psPending = _paUrls[0].path;		// Not launched yet.
		return;
	}
	[self loadRom:_paUrls[0].path entry:nil];
}

/**
 * Shows an open panel and loads the selected ROM.
 *
 * \param _pSender The sender.
 */
- ( void )												openDocument:( id )_pSender {
	NSOpenPanel * popPanel = [NSOpenPanel openPanel];
	popPanel.title = ToNs( lsn::CPortableStrings::m_pcOpenRom );
	popPanel.allowedFileTypes = @[ @"nes", @"NES", @"zip", @"ZIP" ];
	popPanel.allowsMultipleSelection = NO;
	if ( m_ppeEmu && !m_ppeEmu->DefaultRomFolder().empty() ) {
		popPanel.directoryURL = [NSURL fileURLWithPath:ToNs( m_ppeEmu->DefaultRomFolder().u16string() ) isDirectory:YES];
	}
	if ( [popPanel runModal] == NSModalResponseOK && popPanel.URLs.count ) {
		[self loadRom:popPanel.URLs[0].path entry:nil];
	}
}

/**
 * Opens a file from the Open Recent menu.
 *
 * \param _pmiItem The menu item (its represented object is the recent-files path).
 */
- ( void )												openRecent:( NSMenuItem * )_pmiItem {
	std::filesystem::path pFile;
	std::u16string u16Entry;
	lsn::CPortableEmulator::SplitRomPath( ToU16( _pmiItem.representedObject ), pFile, u16Entry );
	[self loadRom:[NSString stringWithUTF8String:reinterpret_cast<const char *>(pFile.u8string().c_str())]
		entry:u16Entry.size() ? ToNs( u16Entry ) : nil];
}

/**
 * Clears the Open Recent menu.
 *
 * \param _pSender The sender.
 */
- ( void )												clearRecent:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	m_ppeEmu->ClearRecentFiles();
	m_ppeEmu->SaveSettings();
}

/**
 * Rebuilds the Open Recent menu before it opens.
 *
 * \param _pmMenu The menu.
 */
- ( void )												menuNeedsUpdate:( NSMenu * )_pmMenu {
	if ( _pmMenu != self.recentMenu || !m_ppeEmu ) { return; }
	[_pmMenu removeAllItems];
	for ( const auto & aThis : m_ppeEmu->RecentFiles() ) {
		std::filesystem::path pFile;
		std::u16string u16Entry;
		lsn::CPortableEmulator::SplitRomPath( aThis, pFile, u16Entry );
		std::u16string u16Title = pFile.filename().u16string();
		if ( u16Entry.size() ) { u16Title += u" → " + std::filesystem::path( u16Entry ).filename().u16string(); }
		NSMenuItem * pmiItem = [_pmMenu addItemWithTitle:ToNs( u16Title ) action:@selector( openRecent: ) keyEquivalent:@""];
		pmiItem.target = self;
		pmiItem.representedObject = ToNs( aThis );
		pmiItem.toolTip = ToNs( aThis );
	}
	if ( m_ppeEmu->RecentFiles().size() ) { [_pmMenu addItem:[NSMenuItem separatorItem]]; }
	NSMenuItem * pmiClear = [_pmMenu addItemWithTitle:ToNs( lsn::CPortableStrings::m_pcClearRecent ) action:@selector( clearRecent: ) keyEquivalent:@""];
	pmiClear.target = self;
	pmiClear.enabled = m_ppeEmu->RecentFiles().size() != 0;
}

/**
 * Sets the check marks of the Video Size, Full Screen, and Video Filter items.
 *
 * \param _pmiItem The menu item.
 * \return Returns YES if the item is enabled.
 */
- ( BOOL )												validateMenuItem:( NSMenuItem * )_pmiItem {
	if ( _pmiItem.action == @selector( setVideoSize: ) ) {
		const size_t sIdx = size_t( _pmiItem.tag );
		_pmiItem.state = (!m_bFullScreen && sIdx < std::size( lsn::CPortableStrings::m_siSizes ) &&
			m_dScale == lsn::CPortableStrings::m_siSizes[sIdx].dScale) ? NSControlStateValueOn : NSControlStateValueOff;
	}
	else if ( _pmiItem.action == @selector( setVideoFilter: ) ) {
		_pmiItem.state = (m_ppeEmu && NSInteger( m_ppeEmu->Filter() ) == _pmiItem.tag) ? NSControlStateValueOn : NSControlStateValueOff;
		if ( lsn::CPortableEmulator::IsVulkanFilter( lsn::CFilterBase::LSN_FILTERS( _pmiItem.tag ) ) ) {
			return lsn::CPortableEmulator::VulkanAvailable();
		}
	}
	else if ( _pmiItem.action == @selector( togglePause: ) ) {
		_pmiItem.title = ToNs( (m_ppeEmu && m_ppeEmu->IsPaused()) ? lsn::CPortableStrings::m_pcUnpause : lsn::CPortableStrings::m_pcPause );
		return m_ppeEmu != nullptr;
	}
	else if ( _pmiItem.action == @selector( resetRom: ) || _pmiItem.action == @selector( powerCycle: ) || _pmiItem.action == @selector( powerOff: ) ) {
		return m_ppeEmu && m_ppeEmu->IsRomLoaded();
	}
	else if ( _pmiItem.action == @selector( reloadRom: ) ) {
		return m_u16LastRom.size() != 0;
	}
	else if ( _pmiItem.action == @selector( setRegion: ) ) {
		const size_t sIdx = size_t( _pmiItem.tag );
		_pmiItem.state = (sIdx < std::size( lsn::CPortableStrings::m_riRegions ) && m_ppeEmu && m_ppeEmu->Options().pmRegion == lsn::CPortableStrings::m_riRegions[sIdx].pmRegion) ?
			NSControlStateValueOn : NSControlStateValueOff;
	}
	else if ( _pmiItem.action == @selector( toggleFull: ) ) {
		_pmiItem.state = m_bFullScreen ? NSControlStateValueOn : NSControlStateValueOff;
	}
	else if ( _pmiItem.action == @selector( clearRecent: ) ) {
		return m_ppeEmu && m_ppeEmu->RecentFiles().size() != 0;
	}
	else if ( _pmiItem.action == @selector( toggleRecording: ) ) {
		if ( !m_ppeEmu ) { return NO; }
		_pmiItem.title = ToNs( m_ppeEmu->IsVideoRecordingPending() ? lsn::CPortableStrings::m_pcVrRecordingPending :
			(m_ppeEmu->IsRecordingVideo() ? lsn::CPortableStrings::m_pcVrStopRecording : lsn::CPortableStrings::m_pcVrRecord) );
		_pmiItem.state = m_ppeEmu->IsRecordingVideo() ? NSControlStateValueOn : NSControlStateValueOff;
	}
	else if ( _pmiItem.action == @selector( takeScreenshot: ) || _pmiItem.action == @selector( exportPpuSignal: ) || _pmiItem.action == @selector( playInputMovie: ) ) {
		return m_ppeEmu && m_ppeEmu->IsRomLoaded();
	}
	else if ( _pmiItem.action == @selector( stopInputMovie: ) ) {
		return m_ppeEmu && m_ppeEmu->IsPlayingInputMovie();
	}
	return YES;
}

/**
 * Sets the scale from the Video Size menu (as LSN_SET_SCALE() on Windows).  In full screen, it applies when full screen ends.
 *
 * \param _pmiItem The menu item (its tag indexes CPortableStrings::m_siSizes).
 */
- ( void )												setVideoSize:( NSMenuItem * )_pmiItem {
	const size_t sIdx = size_t( _pmiItem.tag );
	if ( sIdx >= std::size( lsn::CPortableStrings::m_siSizes ) ) { return; }
	m_dScale = lsn::CBeesNes::SnapScale( lsn::CPortableStrings::m_siSizes[sIdx].dScale );
	if ( m_ppeEmu ) {
		m_ppeEmu->SetScale( m_dScale );
		m_ppeEmu->SaveSettings();
	}
	if ( !m_bFullScreen && self.window ) { [self.window setContentSize:[self contentSizeForScale:m_dScale]]; }
}

/**
 * Sets the filter from the Video Filter menu.
 *
 * \param _pmiItem The menu item (its tag is the filter).
 */
- ( void )												setVideoFilter:( NSMenuItem * )_pmiItem {
	const lsn::CFilterBase::LSN_FILTERS fFilter = lsn::CFilterBase::LSN_FILTERS( _pmiItem.tag );
	if ( !m_ppeEmu ) { return; }
	if ( !lsn::CPortableEmulator::IsSoftwareFilter( fFilter ) && !(lsn::CPortableEmulator::IsVulkanFilter( fFilter ) && lsn::CPortableEmulator::VulkanAvailable()) ) { return; }
	m_ppeEmu->SetFilter( fFilter );
	m_ppeEmu->SaveSettings();
}

/**
 * Handles Options > Region.
 *
 * \param _pmiItem The menu item of the region.
 */
- ( void )												setRegion:( NSMenuItem * )_pmiItem {
	const size_t sIdx = size_t( _pmiItem.tag );
	if ( sIdx >= std::size( lsn::CPortableStrings::m_riRegions ) ) { return; }
	if ( !m_ppeEmu ) { return; }
	m_ppeEmu->Options().pmRegion = lsn::CPortableStrings::m_riRegions[sIdx].pmRegion;
	m_ppeEmu->SaveSettings();
}

/**
 * Handles Options > Input:  shows the Input dialog and applies and saves the options if OK is pressed.
 *
 * \param _pSender The sender.
 */
- ( void )												showInput:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	lsn::LSN_INPUT_OPTIONS ioGlobal = m_ppeEmu->Options().ioGlobalInputOptions;
	lsn::LSN_INPUT_OPTIONS ioGame = m_ppeEmu->Options().ioThisGameInputOptions;
	if ( lsn::CMacInputDialogs::ShowInput( &m_cmControllers, &m_ppeEmu->TurboPatterns(), ioGlobal, ioGame ) ) {
		m_ppeEmu->SetInputOptions( ioGlobal, ioGame );
		m_ppeEmu->SaveSettings();
		m_ppeEmu->SavePerGameInput();
	}
	else {
		m_ppeEmu->UpdatePeripherals( m_cmControllers.Controllers() );
	}
	[self.window makeKeyAndOrderFront:nil];
	[self.window makeFirstResponder:self.view];
}

/**
 * Handles Options > Audio:  shows the Audio dialog and applies and saves the options if OK is pressed.
 *
 * \param _pSender The sender.
 */
- ( void )												showAudio:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	lsn::LSN_OPTIONS oTmp = m_ppeEmu->Options();
	if ( lsn::CMacAudioDialog::Show( oTmp, m_ppeEmu->ApuHz() ) ) {
		m_ppeEmu->Options().ui16AudioOptionsTab = oTmp.ui16AudioOptionsTab;
		m_ppeEmu->SetAudioOptions( oTmp );
		m_ppeEmu->SaveSettings();
		m_ppeEmu->SavePerGameAudio();
	}
	[self.window makeKeyAndOrderFront:nil];
	[self.window makeFirstResponder:self.view];
}

/**
 * Handles Options > Video:  shows the Video dialog and saves the options if OK is pressed.
 *
 * \param _pSender The sender.
 */
- ( void )												showVideo:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	if ( lsn::CMacVideoDialog::Show( (*m_ppeEmu) ) ) {
		m_ppeEmu->SaveSettings();
		m_ppeEmu->SavePerGameVideo();
	}
	[self.window makeKeyAndOrderFront:nil];
	[self.window makeFirstResponder:self.view];
}

/**
 * Handles Tools > Cheats:  shows the Cheats dialog.
 *
 * \param _pSender The sender.
 */
- ( void )												showCheats:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	lsn::CMacCheatsDialog::Show( m_ppeEmu->CheatManager() );
	[self.window makeKeyAndOrderFront:nil];
	[self.window makeFirstResponder:self.view];
}

/**
 * Passes a key press of the main window to the cheat hotkeys.
 *
 * \param _peEvent The key-down event.
 */
- ( void )												cheatKeyDown:( NSEvent * )_peEvent {
	if ( !m_ppeEmu ) { return; }
	m_ppeEmu->CheatKeyPressed( uint32_t( _peEvent.keyCode ), lsn::CMacCheatsDialog::Modifiers( uint64_t( _peEvent.modifierFlags ) ) );
}

/**
 * Handles Tools > WAV Editor:  shows the WAV Editor dialog (which keeps its characteristics in the presets folder).
 *
 * \param _pSender The sender.
 */
- ( void )												showWavEditor:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	lsn::CMacWavEditorDialog::Show( lsn::CBeesNes::PresetsFolder(), m_ppeEmu->Options().wewoWavEditorWindow, [self]() {
		if ( self->m_ppeEmu ) { self->m_ppeEmu->SaveSettings(); }
	} );
}

/**
 * Closes the WAV Editor when the main window closes (so that the application can quit).
 *
 * \param _nNotification The notification.
 */
- ( void )												windowWillClose:( NSNotification * )_nNotification {
	if ( _nNotification.object == self.window ) {
		[self.timer invalidate];
		self.timer = nil;
		lsn::CMacWavEditorDialog::Close();
	}
}

/**
 * Shows an error in an alert.
 *
 * \param _pcTitle The UTF-8 title.
 * \param _sText The UTF-8 message.
 */
- ( void )												showError:( const char * )_pcTitle text:( const std::string & )_sText {
	NSAlert * paAlert = [[NSAlert alloc] init];
	paAlert.alertStyle = NSAlertStyleWarning;
	paAlert.messageText = ToNs( _pcTitle );
	paAlert.informativeText = ToNs( lsn::CCheatsModel::Lines( _sText ).c_str() );
	[paAlert runModal];
}

/**
 * Handles Tools > Record Video > Record:  starts recording a video if not recording, otherwise stops recording (or cancels a recording
 *	that is waiting for its start condition).  Any error is shown in an alert.
 *
 * \param _pSender The sender.
 */
- ( void )												toggleRecording:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	NSEvent * peEvent = [NSApp currentEvent];
	if ( peEvent && peEvent.type == NSEventTypeKeyDown && peEvent.isARepeat ) { return; }
	std::string sError;
	const bool bOk = m_ppeEmu->IsRecordingVideo() ? m_ppeEmu->StopVideoRecording( sError ) : m_ppeEmu->StartVideoRecording( sError );
	if ( !bOk || sError.size() ) { [self showError:lsn::CPortableStrings::m_pcVeTitle text:sError]; }
}

/**
 * Handles Tools > Take Screenshot:  saves the next frame as a PNG file in the Screenshots folder.
 *
 * \param _pSender The sender.
 */
- ( void )												takeScreenshot:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	NSEvent * peEvent = [NSApp currentEvent];
	if ( peEvent && peEvent.type == NSEventTypeKeyDown && peEvent.isARepeat ) { return; }
	m_ppeEmu->TakeScreenshot();
}

/**
 * Handles the Open Movies/Screenshots/Signals Folder menu items:  opens the folder in Finder (creating it first if nothing has been saved
 *	into it yet).
 *
 * \param _pSender The menu item, whose tag is the lsn::CBeesNes::LSN_OUTPUT_FOLDER to open.
 */
- ( void )												openOutputFolder:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	const std::wstring wsFolder = m_ppeEmu->PrepareOutputFolder( static_cast<lsn::CBeesNes::LSN_OUTPUT_FOLDER>([( NSMenuItem * )_pSender tag]) );
	if ( wsFolder.empty() ) {
		NSBeep();
		return;
	}
	const std::string sFolder = lsn::CFfmpegProcess::ToUtf8( wsFolder );
	[[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:sFolder.c_str()] isDirectory:YES]];
}

/**
 * Handles Tools > Export PPU Signal:  exports the composite signal of the last complete frame to the Signals folder.
 *
 * \param _pSender The sender.
 */
- ( void )												exportPpuSignal:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	NSEvent * peEvent = [NSApp currentEvent];
	if ( peEvent && peEvent.type == NSEventTypeKeyDown && peEvent.isARepeat ) { return; }
	m_ppeEmu->ExportPpuSignal();
}

/**
 * Handles Tools > Record Video > Recording Settings:  shows the Video Recording Settings dialog and saves the options if OK is pressed.
 *	Changes apply to the next recording.
 *
 * \param _pSender The sender.
 */
- ( void )												showRecordingSettings:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	lsn::LSN_VIDEO_EXPORT_OPTIONS veoOptions = m_ppeEmu->Options().veoVideoExport;
	if ( lsn::CMacVideoRecordingDialog::Show( veoOptions, m_ppeEmu->ConsoleFrameRate(), lsn::CFfmpegProcess::ToUtf8( lsn::CPortableEmulator::DefaultMoviesFolder() ) ) ) {
		m_ppeEmu->Options().veoVideoExport = veoOptions;
		m_ppeEmu->SaveSettings();
	}
	[self.window makeKeyAndOrderFront:nil];
	[self.window makeFirstResponder:self.view];
}

/**
 * Handles Tools > Input Playback > Play Input Movie:  shows the Play Input Movie dialog and starts playing the chosen movie (and recording
 *	a video of it if asked).  Any error is shown in an alert.
 *
 * \param _pSender The sender.
 */
- ( void )												playInputMovie:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	if ( !m_ppeEmu->IsRomLoaded() ) {
		[self showError:lsn::CPortableStrings::m_pcImTitle text:lsn::CPortableStrings::m_pcImNoRom];
		return;
	}
	const std::u8string u8Folder = std::filesystem::path( m_ppeEmu->Options().wsInputMovieFolder ).u8string();
	std::string sFolder( u8Folder.begin(), u8Folder.end() );
	lsn::CInputMovie imMovie;
	const bool bPlay = lsn::CMacInputMovieDialog::Show( m_imoInputMovie, m_sInputMoviePath, sFolder, imMovie );
	m_ppeEmu->Options().wsInputMovieFolder = std::filesystem::path( std::u8string( sFolder.begin(), sFolder.end() ) ).wstring();
	m_ppeEmu->SaveSettings();
	[self.window makeKeyAndOrderFront:nil];
	[self.window makeFirstResponder:self.view];
	if ( !bPlay ) { return; }
	std::string sError;
	const bool bOk = m_ppeEmu->StartInputMovie( std::move( imMovie ), m_imoInputMovie, sError );
	if ( sError.size() ) { [self showError:(bOk ? lsn::CPortableStrings::m_pcVeTitle : lsn::CPortableStrings::m_pcImTitle) text:sError]; }
}

/**
 * Handles Tools > Input Playback > Stop Playback:  stops playing the input movie, and stops the video recording that was started with it.
 *
 * \param _pSender The sender.
 */
- ( void )												stopInputMovie:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	std::string sError;
	m_ppeEmu->StopInputMovie( sError );
	if ( sError.size() ) { [self showError:lsn::CPortableStrings::m_pcVeTitle text:sError]; }
}

/**
 * Handles Tools > Input Playback > Find Movies on TASVideos:  opens the NES movies of TASVideos in the browser.
 *
 * \param _pSender The sender.
 */
- ( void )												findInputMovies:( id )_pSender {
	[[NSWorkspace sharedWorkspace] openURL:[NSURL URLWithString:@"https://tasvideos.org/Movies-NES"]];
}

/**
 * Handles Tools > Patch:  shows the Patch dialog and saves its folders.
 *
 * \param _pSender The sender.
 */
- ( void )												showPatch:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	lsn::LSN_OPTIONS & oOptions = m_ppeEmu->Options();
	lsn::CMacPatchDialog::Show( oOptions );
	m_ppeEmu->SaveSettings();
	[self.window makeKeyAndOrderFront:nil];
	[self.window makeFirstResponder:self.view];
}

/**
 * Handles Game > Pause.
 *
 * \param _pSender The sender.
 */
- ( void )												togglePause:( id )_pSender {
	if ( m_ppeEmu ) { m_ppeEmu->TogglePause(); }
}

/**
 * Handles Game > Reset.
 *
 * \param _pSender The sender.
 */
- ( void )												resetRom:( id )_pSender {
	if ( m_ppeEmu && m_ppeEmu->IsRomLoaded() ) { m_ppeEmu->Reset(); }
}

/**
 * Handles Game > Power Cycle.
 *
 * \param _pSender The sender.
 */
- ( void )												powerCycle:( id )_pSender {
	if ( m_ppeEmu && m_ppeEmu->IsRomLoaded() ) { m_ppeEmu->PowerCycle(); }
}

/**
 * Handles Game > Reload ROM:  loads the last ROM again.
 *
 * \param _pSender The sender.
 */
- ( void )												reloadRom:( id )_pSender {
	if ( m_u16LastRom.empty() ) { return; }
	std::filesystem::path pFile;
	std::u16string u16Entry;
	lsn::CPortableEmulator::SplitRomPath( m_u16LastRom, pFile, u16Entry );
	[self loadRom:[NSString stringWithUTF8String:reinterpret_cast<const char *>(pFile.u8string().c_str())]
		entry:u16Entry.size() ? ToNs( u16Entry ) : nil];
}

/**
 * Handles Game > Power Off:  closes the ROM and clears the window.
 *
 * \param _pSender The sender.
 */
- ( void )												powerOff:( id )_pSender {
	if ( !m_ppeEmu ) { return; }
	m_ppeEmu->PowerOff();
	m_vFrame.clear();
	m_ui64Frame = ~0ULL;
	[self.view clearPixels];
	self.metalView.hidden = YES;
	self.window.title = ToNs( lsn::CPortableStrings::m_pcBeesNes );
}

/**
 * Enters or leaves full screen.
 *
 * \param _pSender The sender.
 */
- ( void )												toggleFull:( id )_pSender {
	[self.window toggleFullScreen:_pSender];
}

/**
 * Shows the About dialog (modal).
 *
 * \param _pSender The sender.
 */
- ( void )												showAbout:( id )_pSender {
	[LSNMacAboutWindow runModalForParent:self.window];
}

/**
 * Asks which ROM to load from a ZIP file that holds more than 1.
 *
 * \param _vRoms The ROMs in the ZIP file.
 * \return Returns the selected entry or nil if canceled.
 */
- ( NSString * )										askForZipEntry:( const std::vector<std::u16string> & )_vRoms {
	NSAlert * paAlert = [[NSAlert alloc] init];
	paAlert.messageText = ToNs( lsn::CPortableStrings::m_pcSelectRom );
	paAlert.informativeText = ToNs( lsn::CPortableStrings::m_pcZipMultipleRoms );
	[paAlert addButtonWithTitle:ToNs( lsn::CPortableStrings::m_pcOpen )];
	[paAlert addButtonWithTitle:ToNs( lsn::CPortableStrings::m_pcCancel )];
	NSPopUpButton * ppbList = [[NSPopUpButton alloc] initWithFrame:NSMakeRect( 0, 0, 360, 26 ) pullsDown:NO];
	for ( const auto & aThis : _vRoms ) {
		[ppbList addItemWithTitle:ToNs( aThis )];
	}
	paAlert.accessoryView = ppbList;
	if ( [paAlert runModal] != NSAlertFirstButtonReturn ) { return nil; }
	NSInteger iSel = ppbList.indexOfSelectedItem;
	return iSel >= 0 && size_t( iSel ) < _vRoms.size() ? ToNs( _vRoms[size_t( iSel )] ) : nil;
}

/**
 * Loads and starts a ROM (or a ROM inside a ZIP file).
 *
 * \param _pPath The ROM or ZIP path.
 * \param _psEntry The ZIP entry, or nil to ask when the ZIP holds more than 1 ROM.
 * \return Returns YES if the ROM was loaded.
 */
- ( BOOL )												loadRom:( NSString * )_pPath entry:( NSString * )_psEntry {
	std::string sError;
	std::filesystem::path pRes( [[[NSBundle mainBundle] resourcePath] fileSystemRepresentation] );
	std::filesystem::path pRom( [_pPath fileSystemRepresentation] );
	std::u16string u16Entry = ToU16( _psEntry );
	if ( lsn::CPortableEmulator::IsZip( pRom ) && u16Entry.empty() ) {
		std::vector<std::u16string> vRoms;
		if ( !lsn::CPortableEmulator::GatherZipRoms( pRom, vRoms ) || vRoms.empty() ) {
			NSAlert * paAlert = [[NSAlert alloc] init];
			paAlert.messageText = ToNs( lsn::CPortableStrings::m_pcUnableToLoadRom );
			paAlert.informativeText = ToNs( lsn::CPortableStrings::m_pcZipNoRoms );
			[paAlert runModal];
			return NO;
		}
		if ( vRoms.size() == 1 ) { u16Entry = vRoms[0]; }
		else {
			NSString * psEntry = [self askForZipEntry:vRoms];
			if ( !psEntry ) { return NO; }
			u16Entry = ToU16( psEntry );
		}
	}
	if ( !m_bDatabaseLoaded ) {
		lsn::CPortableEmulator::LoadDatabase( pRes, [self cacheFolder] );
		m_bDatabaseLoaded = YES;
	}
	if ( !m_ppeEmu->LoadRomFile( pRom, u16Entry, sError ) ) {
		NSAlert * paAlert = [[NSAlert alloc] init];
		paAlert.messageText = ToNs( lsn::CPortableStrings::m_pcUnableToLoadRom );
		paAlert.informativeText = [NSString stringWithUTF8String:sError.c_str()];
		[paAlert runModal];
		return NO;
	}
	m_u16LastRom = m_ppeEmu->RomPath();
	m_ppeEmu->Options().wsDefaultRomPath = pRom.parent_path().wstring();
	m_ppeEmu->SaveSettings();

	std::u8string u8Name = lsn::CUtilities::Utf16ToUtf8( lsn::CUtilities::NoExtension( m_ppeEmu->RomName() ).c_str() );
	NSString * psName = [NSString stringWithUTF8String:reinterpret_cast<const char *>(u8Name.c_str())];
	m_ui32SrcHeight = std::max( m_ppeEmu->Height(), 1U );
	m_dRatio = m_ppeEmu->Ratio();
	if ( self.window ) {
		NSString * psTitle = [NSString stringWithFormat:@"%@: %@", ToNs( lsn::CPortableStrings::m_pcBeesNes ), psName ? psName : @""];
		if ( const char * pcNote = m_ppeEmu->SupportNote() ) {
			psTitle = [psTitle stringByAppendingFormat:@" (%@)", ToNs( pcNote )];
		}
		self.window.title = psTitle;
		self.view.ratio = m_dRatio;
		self.window.contentMinSize = [self contentSizeForScale:1.0 / lsn::CBeesNes::LSN_SCALE_STEPS];
		if ( !m_bFullScreen ) { [self.window setContentSize:[self contentSizeForScale:m_dScale]]; }
	}
	m_ui64Frame = ~0ULL;
	m_ui64StatusFrame = 0;
	m_ui64StatusRenderUs = m_ui64StatusRendered = 0;
	m_ui64Shown = m_ui64StatusShown = 0;
	m_atLastStatus = ::CFAbsoluteTimeGetCurrent();
	m_ppeEmu->SetInBackground( !self.window.keyWindow );
	lsn::CMacCheatsDialog::ResolveCheatsFromOtherRom( m_ppeEmu->CheatManager() );
	m_ppeEmu->Start();
	return YES;
}

/**
 * Snaps the window to the nearest 1/8 scale while it is being resized (as CMainWindow::Sizing() on Windows).
 *
 * \param _pwWindow The window.
 * \param _sFrameSize The proposed frame size.
 * \return Returns the frame size to use.
 */
- ( NSSize )											windowWillResize:( NSWindow * )_pwWindow toSize:( NSSize )_sFrameSize {
	if ( m_bFullScreen ) { return _sFrameSize; }
	NSRect rCurContent = [_pwWindow contentRectForFrameRect:_pwWindow.frame];
	NSRect rNewContent = [_pwWindow contentRectForFrameRect:NSMakeRect( 0, 0, _sFrameSize.width, _sFrameSize.height )];
	const NSSize sUnit = [self contentSizeForScale:1.0];
	// Dragging a horizontal edge sets the height, a vertical edge the width; for corners, whichever changed more.
	const double dChangeW = std::fabs( rNewContent.size.width - rCurContent.size.width ) / sUnit.width;
	const double dChangeH = std::fabs( rNewContent.size.height - rCurContent.size.height ) / sUnit.height;
	const double dScale = lsn::CBeesNes::SnapScale( dChangeH >= dChangeW ?
		rNewContent.size.height / sUnit.height :
		rNewContent.size.width / sUnit.width );
	m_dScale = dScale;
	NSSize sContent = [self contentSizeForScale:dScale];
	return [_pwWindow frameRectForContentRect:NSMakeRect( 0, 0, sContent.width, sContent.height )].size;
}

/**
 * Hides the mouse cursor when full screen starts.
 *
 * \param _nNotification The notification.
 */
- ( void )												windowWillEnterFullScreen:( NSNotification * )_nNotification {
	m_bFullScreen = YES;
	self.view.hideCursor = YES;
}

/**
 * Shows the mouse cursor and restores the stepped size when full screen ends.
 *
 * \param _nNotification The notification.
 */
- ( void )												windowDidExitFullScreen:( NSNotification * )_nNotification {
	m_bFullScreen = NO;
	self.view.hideCursor = NO;
	[self.window setContentSize:[self contentSizeForScale:m_dScale]];
}

/**
 * Keeps the cursor hidden if entering full screen fails.
 *
 * \param _pwWindow The window.
 */
- ( void )												windowDidFailToEnterFullScreen:( NSWindow * )_pwWindow {
	m_bFullScreen = NO;
	self.view.hideCursor = NO;
}

/**
 * Uses the normal volume while the window is key.
 *
 * \param _nNotification The notification.
 */
- ( void )												windowDidBecomeKey:( NSNotification * )_nNotification {
	if ( m_ppeEmu ) { m_ppeEmu->SetInBackground( false ); }
}

/**
 * Uses the background volume while the window is not key.
 *
 * \param _nNotification The notification.
 */
- ( void )												windowDidResignKey:( NSNotification * )_nNotification {
	lsn::CKeyboardState::Clear();
	if ( m_ppeEmu ) { m_ppeEmu->SetInBackground( true ); }
}

/**
 * Renders a new frame through the selected filter, if there is one, at the size it will be shown.
 *
 * \param _tTimer The timer.
 */
- ( void )												pollFrame:( NSTimer * )_tTimer {
	if ( !m_ppeEmu || !self.view || !self.window || !self.window.isVisible ) { return; }
	if ( m_ppeEmu->VideoRecordingNeedsStop() ) {
		// The recording failed or reached its end condition.  Stop it (which finishes what can be finished) and report any error.
		std::string sError;
		const bool bOk = m_ppeEmu->StopVideoRecording( sError );
		if ( !bOk || sError.size() ) { [self showError:lsn::CPortableStrings::m_pcVeTitle text:sError]; }
	}
	if ( m_cmControllers.Generation() != m_ui64ControllerGen ) {
		m_ui64ControllerGen = m_cmControllers.Generation();
		m_ppeEmu->UpdatePeripherals( m_cmControllers.Controllers() );
	}
	if ( m_ppeEmu->Ratio() != m_dRatio && self.window ) {
		m_dRatio = m_ppeEmu->Ratio();
		self.view.ratio = m_dRatio;
		self.window.contentMinSize = [self contentSizeForScale:1.0 / lsn::CBeesNes::LSN_SCALE_STEPS];
		if ( !m_bFullScreen ) { [self.window setContentSize:[self contentSizeForScale:m_dScale]]; }
		[self.view setNeedsDisplay:YES];
	}
	const NSRect rPixels = [self.view convertRectToBacking:[self.view frameRect]];
	const uint32_t ui32W = uint32_t( std::max( std::lround( rPixels.size.width ), 1L ) );
	const uint32_t ui32H = uint32_t( std::max( std::lround( rPixels.size.height ), 1L ) );
	if ( self.metalView ) {
		const BOOL bGpu = m_ppeEmu->IsRomLoaded() && m_ppeEmu->UsingGpuFilter();
		if ( bGpu ) {
			const NSSize sTarget = [self.metalView convertSizeToBacking:self.metalView.bounds.size];
			CAMetalLayer * pmlLayer = (CAMetalLayer *)self.metalView.layer;
			if ( !CGSizeEqualToSize( m_sMetalSize, sTarget ) || pmlLayer.contentsScale != self.window.backingScaleFactor ) {
				pmlLayer.contentsScale = self.window.backingScaleFactor;
				m_sMetalSize = sTarget;
			}
			const uint32_t ui32TargetW = uint32_t( std::max( std::lround( sTarget.width ), 1L ) );
			const uint32_t ui32TargetH = uint32_t( std::max( std::lround( sTarget.height ), 1L ) );
			const int32_t i32Left = int32_t( std::lround( rPixels.origin.x ) );
			const int32_t i32Top = int32_t( ui32TargetH ) - int32_t( std::lround( rPixels.origin.y ) ) - int32_t( ui32H );
			m_ppeEmu->SetGpuViewport( ui32TargetW, ui32TargetH, i32Left, i32Top, ui32W, ui32H );
		}
		if ( self.metalView.hidden == bGpu ) { self.metalView.hidden = !bGpu; }
	}
	if ( m_ppeEmu->Render( ui32W, ui32H, m_vFrame, m_ui32FrameW, m_ui32FrameH, m_ui64Frame ) && m_vFrame.size() ) {
		[self.view showPixels:m_vFrame.data() width:m_ui32FrameW height:m_ui32FrameH];
		++m_ui64Shown;
	}
#ifdef DEBUG
	const CFAbsoluteTime atNow = ::CFAbsoluteTimeGetCurrent();
	if ( atNow - m_atLastStatus >= 1.0 && m_ppeEmu->IsRunning() ) {
		const double dSecs = atNow - m_atLastStatus;
		uint64_t ui64Us, ui64Rendered;
		m_ppeEmu->RenderStats( ui64Us, ui64Rendered );
		const uint64_t ui64Count = ui64Rendered - m_ui64StatusRendered;
		const uint64_t ui64EmuFrame = m_ppeEmu->FrameCount();
		const bool bGpu = m_ppeEmu->UsingGpuFilter();
		::fprintf( stderr, "BeesNES: %.1f FPS emulated, %.1f shown, %s %.2f ms (%ux%u), %llu long gaps, longest gap %.1f ms, audio %s.\n",
			double( ui64EmuFrame - std::min( m_ui64StatusFrame, ui64EmuFrame ) ) / dSecs,
			double( bGpu ? ui64Count : (m_ui64Shown - m_ui64StatusShown) ) / dSecs,
			bGpu ? "GPU filter+present" : "filter+scale",
			ui64Count ? double( ui64Us - m_ui64StatusRenderUs ) / 1000.0 / double( ui64Count ) : 0.0,
			bGpu ? uint32_t( m_sMetalSize.width ) : m_ui32FrameW, bGpu ? uint32_t( m_sMetalSize.height ) : m_ui32FrameH,
			static_cast<unsigned long long>(m_ppeEmu->LongGaps()), m_ppeEmu->MaxGapMicros() / 1000.0,
			m_bAudioStarted ? "on" : "off" );
		m_atLastStatus = atNow;
		m_ui64StatusFrame = ui64EmuFrame;
		m_ui64StatusRenderUs = ui64Us;
		m_ui64StatusRendered = ui64Rendered;
		m_ui64StatusShown = m_ui64Shown;
	}
#endif	// #ifdef DEBUG
}

/**
 * Quits when the window closes.
 *
 * \param _paApp The application.
 * \return Returns YES.
 */
- ( BOOL )												applicationShouldTerminateAfterLastWindowClosed:( NSApplication * )_paApp { return YES; }

/**
 * Stops the emulator and audio and saves the settings before quitting.
 *
 * \param _nNotification The notification.
 */
- ( void )												applicationWillTerminate:( NSNotification * )_nNotification {
	lsn::CMacWavEditorDialog::Close();
	[self.timer invalidate];
	self.timer = nil;
	if ( m_ppeEmu ) {
		if ( m_ppeEmu->IsRecordingVideo() ) {
			// Let FFmpeg finish the movie file.
			std::string sError;
			if ( !m_ppeEmu->StopVideoRecording( sError ) ) { ::fprintf( stderr, "BeesNES: %s\n", sError.c_str() ); }
		}
		m_ppeEmu->Stop();
		m_ppeEmu->SetScale( m_dScale );
		m_ppeEmu->SaveSettings();
		m_ppeEmu.reset();
	}
	lsn::CPortableEmulator::SetVulkanTarget( nullptr, 0, 0 );
	m_cmControllers.Stop();
	lsn::CPortableEmulator::ShutdownAudio();
	if ( self.activity ) {
		[[NSProcessInfo processInfo] endActivity:self.activity];
		self.activity = nil;
	}
}

@end

/**
 * The program entry point.
 *
 * \param _iArgC The number of arguments.
 * \param _ppcArgV The arguments.
 * \return Returns 0 on success.
 */
int main( int _iArgC, const char ** _ppcArgV ) {
	@autoreleasepool {
		NSApplication * paApp = [NSApplication sharedApplication];
		[paApp setActivationPolicy:NSApplicationActivationPolicyRegular];
		LSNAppDelegate * padDelegate = [[LSNAppDelegate alloc] init];
		paApp.delegate = padDelegate;
		[paApp run];
	}
	return 0;
}

#endif	// #ifdef __APPLE__
