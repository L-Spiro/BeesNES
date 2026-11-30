/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The macOS (Cocoa) front end.  Software rendering, OpenAL audio, no input yet.
 *
 * Usage: open BeesNES.app (File > Open... or a ROM or ZIP passed as the first argument).
 */

#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

#include "../Portable/LSNPortableEmulator.h"
#include "../Portable/LSNPortableSettings.h"
#include "../Utilities/LSNUtilities.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

/**
 * Class LSNFrameView
 * \brief Draws the emulator's frames, scaled (nearest neighbor) and letterboxed.
 *
 * Description: Draws the emulator's frames, scaled (nearest neighbor) and letterboxed.
 */
@interface LSNFrameView : NSView {
	/** The current frame image. */
	CGImageRef											m_iImage;
}
/** The display aspect ratio. */
@property ( nonatomic ) double							ratio;
/**
 * Replaces the frame being displayed.
 *
 * \param _pui32Pixels The BGRA pixels.
 * \param _ui32Width The width of the frame.
 * \param _ui32Height The height of the frame.
 */
- ( void )												showPixels:( const uint32_t * )_pui32Pixels width:( uint32_t )_ui32Width height:( uint32_t )_ui32Height;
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
	[self setNeedsDisplay:YES];
}

/**
 * Draws the frame.
 *
 * \param _rDirty The area to draw.
 */
- ( void )												drawRect:( NSRect )_rDirty {
	CGContextRef cContext = [[NSGraphicsContext currentContext] CGContext];
	NSRect rBounds = [self bounds];
	::CGContextSetRGBFillColor( cContext, 0.0, 0.0, 0.0, 1.0 );
	::CGContextFillRect( cContext, NSRectToCGRect( rBounds ) );
	if ( !m_iImage ) { return; }

	// Letterbox.
	const double dRatio = self.ratio > 0.0 ? self.ratio : (4.0 / 3.0);
	CGFloat fW = rBounds.size.width, fH = CGFloat( rBounds.size.width / dRatio );
	if ( fH > rBounds.size.height ) {
		fH = rBounds.size.height;
		fW = CGFloat( rBounds.size.height * dRatio );
	}
	CGRect rDst = ::CGRectMake( (rBounds.size.width - fW) * 0.5, (rBounds.size.height - fH) * 0.5, fW, fH );
	::CGContextSetInterpolationQuality( cContext, kCGInterpolationNone );
	::CGContextDrawImage( cContext, rDst, m_iImage );
}

@end


/**
 * Class LSNAppDelegate
 * \brief Owns the emulator, the window, the settings, and the frame timer.
 *
 * Description: Owns the emulator, the window, the settings, and the frame timer.  The window resizes in steps of 1/8 scale, as on Windows.
 */
@interface LSNAppDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate, NSMenuDelegate> {
	/** The emulator. */
	std::unique_ptr<lsn::CPortableEmulator>				m_ppeEmu;
	/** The settings. */
	lsn::CPortableSettings								m_psSettings;
	/** The last frame copied from the emulator. */
	std::vector<uint32_t>								m_vFrame;
	/** The number of the last frame copied from the emulator. */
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
	/** When the status line was last printed. */
	CFAbsoluteTime										m_atLastStatus;
	/** The frame number at the last status line. */
	uint64_t											m_ui64StatusFrame;
}
/** Keeps App Nap and timer coalescing off while the application runs. */
@property ( strong ) id<NSObject>						activity;
/** The window. */
@property ( strong ) NSWindow *							window;
/** The view that shows the frames. */
@property ( strong ) LSNFrameView *						view;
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
 * Gets the settings file.
 *
 * \return Returns the path to the settings file.
 */
- ( std::filesystem::path )								settingsFile {
	return [self dataFolder] / "BeesNES.json";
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
 * Creates the menu and window, starts audio, then opens a ROM from the command line or asks for one.
 *
 * \param _nNotification The notification.
 */
- ( void )												applicationDidFinishLaunching:( NSNotification * )_nNotification {
	// Emulation needs 1-millisecond timer accuracy; without this, macOS can throttle the emulation thread.
	self.activity = [[NSProcessInfo processInfo] beginActivityWithOptions:(NSActivityUserInitiated | NSActivityLatencyCritical)
		reason:@"Emulating"];
	m_psSettings.Load( [self settingsFile] );
	m_bAudioStarted = lsn::CPortableEmulator::InitializeAudio();
	::fprintf( stderr, "BeesNES: audio %s.\n", m_bAudioStarted ? "started" : "failed to start" );
	m_ppeEmu = std::make_unique<lsn::CPortableEmulator>();
	m_ppeEmu->SetAudioOptions( m_psSettings.aoAudio );
	m_ui64Frame = ~0ULL;
	m_ui32SrcHeight = 240;
	m_dRatio = 256.0 * 8.0 / 7.0 / 240.0;

	// Menu: BeesNES > Quit, File > Open/Open Recent.
	NSMenu * pmBar = [[NSMenu alloc] init];
	NSMenuItem * pmiApp = [[NSMenuItem alloc] init];
	[pmBar addItem:pmiApp];
	NSMenu * pmApp = [[NSMenu alloc] init];
	[pmApp addItemWithTitle:@"Quit BeesNES" action:@selector( terminate: ) keyEquivalent:@"q"];
	[pmiApp setSubmenu:pmApp];
	NSMenuItem * pmiFile = [[NSMenuItem alloc] init];
	[pmBar addItem:pmiFile];
	NSMenu * pmFile = [[NSMenu alloc] initWithTitle:@"File"];
	[pmFile addItemWithTitle:@"Open…" action:@selector( openDocument: ) keyEquivalent:@"o"];
	NSMenuItem * pmiRecent = [pmFile addItemWithTitle:@"Open Recent" action:nil keyEquivalent:@""];
	self.recentMenu = [[NSMenu alloc] initWithTitle:@"Open Recent"];
	self.recentMenu.delegate = self;
	[pmiRecent setSubmenu:self.recentMenu];
	[pmiFile setSubmenu:pmFile];
	[NSApp setMainMenu:pmBar];

	NSSize sContent = [self contentSizeForScale:m_psSettings.dScale];
	NSRect rFrame = NSMakeRect( 0, 0, sContent.width, sContent.height );
	self.window = [[NSWindow alloc] initWithContentRect:rFrame
		styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable)
		backing:NSBackingStoreBuffered defer:NO];
	self.window.title = @"BeesNES";
	self.window.delegate = self;
	self.window.contentMinSize = [self contentSizeForScale:1.0 / lsn::CPortableSettings::LSN_PORTABLE_SCALE_STEPS];
	self.view = [[LSNFrameView alloc] initWithFrame:rFrame];
	self.view.ratio = m_dRatio;
	self.window.contentView = self.view;
	[self.window center];
	[self.window makeKeyAndOrderFront:nil];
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
		if ( ![paArgs[I] hasPrefix:@"-"] ) {		// Skip -NSDocumentRevisionsDebugMode etc.
			if ( [self loadRom:paArgs[I] entry:nil] ) { return; }
		}
	}
	[self openDocument:nil];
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
	popPanel.title = @"Open ROM";
	popPanel.allowedFileTypes = @[ @"nes", @"NES", @"zip", @"ZIP" ];
	popPanel.allowsMultipleSelection = NO;
	if ( m_psSettings.u16DefaultRomPath.size() ) {
		popPanel.directoryURL = [NSURL fileURLWithPath:ToNs( m_psSettings.u16DefaultRomPath ) isDirectory:YES];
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
	m_psSettings.vRecentFiles.clear();
	m_psSettings.Save( [self settingsFile] );
}

/**
 * Rebuilds the Open Recent menu before it opens.
 *
 * \param _pmMenu The menu.
 */
- ( void )												menuNeedsUpdate:( NSMenu * )_pmMenu {
	if ( _pmMenu != self.recentMenu ) { return; }
	[_pmMenu removeAllItems];
	for ( const auto & aThis : m_psSettings.vRecentFiles ) {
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
	if ( m_psSettings.vRecentFiles.size() ) { [_pmMenu addItem:[NSMenuItem separatorItem]]; }
	NSMenuItem * pmiClear = [_pmMenu addItemWithTitle:@"Clear Menu" action:@selector( clearRecent: ) keyEquivalent:@""];
	pmiClear.target = self;
	pmiClear.enabled = m_psSettings.vRecentFiles.size() != 0;
}

/**
 * Asks which ROM to load from a ZIP file that holds more than 1.
 *
 * \param _vRoms The ROMs in the ZIP file.
 * \return Returns the selected entry or nil if canceled.
 */
- ( NSString * )										askForZipEntry:( const std::vector<std::u16string> & )_vRoms {
	NSAlert * paAlert = [[NSAlert alloc] init];
	paAlert.messageText = @"Select ROM";
	paAlert.informativeText = @"The ZIP file contains more than 1 ROM.";
	[paAlert addButtonWithTitle:@"Open"];
	[paAlert addButtonWithTitle:@"Cancel"];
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
			paAlert.messageText = @"Unable to load the ROM.";
			paAlert.informativeText = @"The ZIP file contains no .NES ROMs.";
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
		lsn::CPortableEmulator::LoadDatabase( pRes, [self dataFolder] );
		m_bDatabaseLoaded = YES;
	}
	if ( !m_ppeEmu->LoadRomFile( pRom, u16Entry, pRes, [self dataFolder] / "Saves", sError ) ) {
		NSAlert * paAlert = [[NSAlert alloc] init];
		paAlert.messageText = @"Unable to load the ROM.";
		paAlert.informativeText = [NSString stringWithUTF8String:sError.c_str()];
		[paAlert runModal];
		return NO;
	}
	m_psSettings.AddRecent( m_ppeEmu->RomPath() );
	m_psSettings.u16DefaultRomPath = pRom.parent_path().u16string();
	m_psSettings.Save( [self settingsFile] );

	std::u8string u8Name = lsn::CUtilities::Utf16ToUtf8( lsn::CUtilities::NoExtension( m_ppeEmu->RomName() ).c_str() );
	NSString * psName = [NSString stringWithUTF8String:reinterpret_cast<const char *>(u8Name.c_str())];
	m_ui32SrcHeight = std::max( m_ppeEmu->Height(), 1U );
	m_dRatio = m_ppeEmu->Ratio();
	if ( self.window ) {
		self.window.title = [NSString stringWithFormat:@"BeesNES: %@", psName ? psName : @""];
		self.view.ratio = m_dRatio;
		self.window.contentMinSize = [self contentSizeForScale:1.0 / lsn::CPortableSettings::LSN_PORTABLE_SCALE_STEPS];
		[self.window setContentSize:[self contentSizeForScale:m_psSettings.dScale]];
	}
	m_ui64Frame = ~0ULL;
	m_ui64StatusFrame = 0;
	m_atLastStatus = ::CFAbsoluteTimeGetCurrent();
	m_ppeEmu->SetInBackground( !self.window.keyWindow );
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
	NSRect rCurContent = [_pwWindow contentRectForFrameRect:_pwWindow.frame];
	NSRect rNewContent = [_pwWindow contentRectForFrameRect:NSMakeRect( 0, 0, _sFrameSize.width, _sFrameSize.height )];
	const NSSize sUnit = [self contentSizeForScale:1.0];
	// Dragging a horizontal edge sets the height, a vertical edge the width; for corners, whichever changed more.
	const double dChangeW = std::fabs( rNewContent.size.width - rCurContent.size.width ) / sUnit.width;
	const double dChangeH = std::fabs( rNewContent.size.height - rCurContent.size.height ) / sUnit.height;
	const double dScale = lsn::CPortableSettings::SnapScale( dChangeH >= dChangeW ?
		rNewContent.size.height / sUnit.height :
		rNewContent.size.width / sUnit.width );
	m_psSettings.dScale = dScale;
	NSSize sContent = [self contentSizeForScale:dScale];
	return [_pwWindow frameRectForContentRect:NSMakeRect( 0, 0, sContent.width, sContent.height )].size;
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
	if ( m_ppeEmu ) { m_ppeEmu->SetInBackground( true ); }
}

/**
 * Copies a new frame from the emulator, if there is one.
 *
 * \param _tTimer The timer.
 */
- ( void )												pollFrame:( NSTimer * )_tTimer {
	if ( !m_ppeEmu || !self.view ) { return; }
	if ( m_ppeEmu->CopyFrame( m_vFrame, m_ui64Frame ) && m_vFrame.size() ) {
		[self.view showPixels:m_vFrame.data() width:m_ppeEmu->Width() height:m_ppeEmu->Height()];
	}
#ifdef DEBUG
	const CFAbsoluteTime atNow = ::CFAbsoluteTimeGetCurrent();
	if ( atNow - m_atLastStatus >= 1.0 && m_ui64Frame != ~0ULL ) {
		::fprintf( stderr, "BeesNES: %.1f FPS, %llu long gaps, longest gap %.1f ms, audio %s.\n",
			double( m_ui64Frame - m_ui64StatusFrame ) / (atNow - m_atLastStatus),
			static_cast<unsigned long long>(m_ppeEmu->LongGaps()), m_ppeEmu->MaxGapMicros() / 1000.0,
			m_bAudioStarted ? "on" : "off" );
		m_atLastStatus = atNow;
		m_ui64StatusFrame = m_ui64Frame;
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
	[self.timer invalidate];
	if ( m_ppeEmu ) {
		m_ppeEmu->Stop();
		m_ppeEmu.reset();
	}
	lsn::CPortableEmulator::ShutdownAudio();
	m_psSettings.Save( [self settingsFile] );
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
