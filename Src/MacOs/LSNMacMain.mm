/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The macOS (Cocoa) front end.  Software rendering only; no audio or input yet.
 *
 * Usage: open BeesNES.app (File > Open... or a ROM passed as the first argument).
 */

#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

#include "../Portable/LSNPortableEmulator.h"
#include "../Utilities/LSNUtilities.h"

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
 * \brief Owns the emulator, the window, and the frame timer.
 *
 * Description: Owns the emulator, the window, and the frame timer.
 */
@interface LSNAppDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate> {
	/** The emulator. */
	std::unique_ptr<lsn::CPortableEmulator>				m_ppeEmu;
	/** The last frame copied from the emulator. */
	std::vector<uint32_t>								m_vFrame;
	/** The number of the last frame copied from the emulator. */
	uint64_t											m_ui64Frame;
	/** A ROM Finder asked to open before launching finished. */
	NSString *											m_psPending;
	/** Set once the ROM database has been loaded. */
	BOOL												m_bDatabaseLoaded;
}
/** The window. */
@property ( strong ) NSWindow *							window;
/** The view that shows the frames. */
@property ( strong ) LSNFrameView *						view;
/** The frame timer. */
@property ( strong ) NSTimer *							timer;
/**
 * Loads and starts a ROM.
 *
 * \param _pPath The ROM path.
 * \return Returns YES if the ROM was loaded.
 */
- ( BOOL )												loadRom:( NSString * )_pPath;
@end

@implementation LSNAppDelegate

/**
 * Creates the menu and window, then opens a ROM from the command line or asks for one.
 *
 * \param _nNotification The notification.
 */
- ( void )												applicationDidFinishLaunching:( NSNotification * )_nNotification {
	m_ppeEmu = std::make_unique<lsn::CPortableEmulator>();
	m_ui64Frame = ~0ULL;

	// Menu: BeesNES > Quit, File > Open.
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
	[pmiFile setSubmenu:pmFile];
	[NSApp setMainMenu:pmBar];

	NSRect rFrame = NSMakeRect( 0, 0, 586, 480 );
	self.window = [[NSWindow alloc] initWithContentRect:rFrame
		styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable)
		backing:NSBackingStoreBuffered defer:NO];
	self.window.title = @"BeesNES";
	self.window.delegate = self;
	self.view = [[LSNFrameView alloc] initWithFrame:rFrame];
	self.window.contentView = self.view;
	[self.window center];
	[self.window makeKeyAndOrderFront:nil];
	[NSApp activateIgnoringOtherApps:YES];

	self.timer = [NSTimer scheduledTimerWithTimeInterval:(1.0 / 120.0) target:self selector:@selector( pollFrame: ) userInfo:nil repeats:YES];
	[[NSRunLoop currentRunLoop] addTimer:self.timer forMode:NSRunLoopCommonModes];

	if ( m_psPending ) {
		NSString * psPath = m_psPending;
		m_psPending = nil;
		if ( [self loadRom:psPath] ) { return; }
	}
	{
		NSArray<NSString *> * paArgs = [[NSProcessInfo processInfo] arguments];
		for ( NSUInteger I = 1; I < paArgs.count; ++I ) {
			if ( ![paArgs[I] hasPrefix:@"-"] ) {		// Skip -NSDocumentRevisionsDebugMode etc.
				if ( [self loadRom:paArgs[I]] ) { return; }
			}
		}
		[self openDocument:nil];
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
	[self loadRom:_paUrls[0].path];
}

/**
 * Shows an open panel and loads the selected ROM.
 *
 * \param _pSender The sender.
 */
- ( void )												openDocument:( id )_pSender {
	NSOpenPanel * popPanel = [NSOpenPanel openPanel];
	popPanel.title = @"Open ROM";
	popPanel.allowedFileTypes = @[ @"nes", @"NES" ];
	popPanel.allowsMultipleSelection = NO;
	if ( [popPanel runModal] == NSModalResponseOK && popPanel.URLs.count ) {
		[self loadRom:popPanel.URLs[0].path];
	}
}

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
 * Loads and starts a ROM.
 *
 * \param _pPath The ROM path.
 * \return Returns YES if the ROM was loaded.
 */
- ( BOOL )												loadRom:( NSString * )_pPath {
	std::string sError;
	std::filesystem::path pRes( [[[NSBundle mainBundle] resourcePath] fileSystemRepresentation] );
	if ( !m_bDatabaseLoaded ) {
		lsn::CPortableEmulator::LoadDatabase( pRes, [self dataFolder] );
		m_bDatabaseLoaded = YES;
	}
	if ( !m_ppeEmu->LoadRomFile( std::filesystem::path( [_pPath fileSystemRepresentation] ), pRes, [self dataFolder] / "Saves", sError ) ) {
		NSAlert * paAlert = [[NSAlert alloc] init];
		paAlert.messageText = @"Unable to load the ROM.";
		paAlert.informativeText = [NSString stringWithUTF8String:sError.c_str()];
		[paAlert runModal];
		return NO;
	}
	std::u8string u8Name = lsn::CUtilities::Utf16ToUtf8( lsn::CUtilities::NoExtension( m_ppeEmu->RomName() ).c_str() );
	NSString * psName = [NSString stringWithUTF8String:reinterpret_cast<const char *>(u8Name.c_str())];
	if ( self.window ) {
		self.window.title = [NSString stringWithFormat:@"BeesNES: %@", psName ? psName : @""];
		self.view.ratio = m_ppeEmu->Ratio();
		self.window.contentAspectRatio = NSMakeSize( CGFloat( m_ppeEmu->Ratio() * 1000.0 ), 1000.0 );
		[self.window setContentSize:NSMakeSize( CGFloat( m_ppeEmu->Height() * 2 * m_ppeEmu->Ratio() ), CGFloat( m_ppeEmu->Height() * 2 ) )];
	}
	m_ui64Frame = ~0ULL;
	m_ppeEmu->Start();
	return YES;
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
}

/**
 * Quits when the window closes.
 *
 * \param _paApp The application.
 * \return Returns YES.
 */
- ( BOOL )												applicationShouldTerminateAfterLastWindowClosed:( NSApplication * )_paApp { return YES; }

/**
 * Stops the emulator before quitting.
 *
 * \param _nNotification The notification.
 */
- ( void )												applicationWillTerminate:( NSNotification * )_nNotification {
	[self.timer invalidate];
	if ( m_ppeEmu ) {
		m_ppeEmu->Stop();
		m_ppeEmu.reset();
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
