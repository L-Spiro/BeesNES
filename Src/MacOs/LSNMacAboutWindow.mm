/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The About dialog (the Windows CAboutWindow, in Cocoa):  the creator, the copyright, the link to the GitHub repository,
 *	and the credits and licenses of the third-party code, data, and icons.
 */

#ifdef __APPLE__

#import "LSNMacAboutWindow.h"

#include "../Portable/LSNPortableStrings.h"

#include <algorithm>

/**
 * Class LSNAboutFlippedView
 * \brief A content view with a top-left origin (the layout goes top-down, as on Windows).
 *
 * Description: A content view with a top-left origin (the layout goes top-down, as on Windows).
 */
@interface LSNAboutFlippedView : NSView
@end

@implementation LSNAboutFlippedView

/**
 * Puts the origin at the top left.
 *
 * \return Returns YES.
 */
- ( BOOL )												isFlipped { return YES; }

@end


/**
 * Class LSNAboutLink
 * \brief A link (a borderless button with link-colored, underlined text and the hand cursor).
 *
 * Description: A link (a borderless button with link-colored, underlined text and the hand cursor).
 */
@interface LSNAboutLink : NSButton
/** The URL to open. */
@property ( copy ) NSString *							url;
@end

@implementation LSNAboutLink

/**
 * Shows the hand cursor over the link.
 */
- ( void )												resetCursorRects {
	[self addCursorRect:self.bounds cursor:[NSCursor pointingHandCursor]];
}

@end


/**
 * Class LSNAboutPanel
 * \brief The dialog window (closes on Escape).
 *
 * Description: The dialog window (closes on Escape).
 */
@interface LSNAboutPanel : NSWindow
@end

@implementation LSNAboutPanel

/**
 * Closes the dialog (Escape).
 *
 * \param _pSender The sender.
 */
- ( void )												cancelOperation:( id )_pSender {
	[NSApp stopModal];
}

@end


@interface LSNMacAboutWindow ()
/** The dialog window. */
@property ( strong ) NSWindow *							window;
@end

@implementation LSNMacAboutWindow

/**
 * Shows the dialog and waits until it closes.
 *
 * \param _pwParent The window over which to center the dialog, or nil.
 */
+ ( void )												runModalForParent:( NSWindow * )_pwParent {
	LSNMacAboutWindow * pawThis = [[LSNMacAboutWindow alloc] init];
	[pawThis build];
	if ( _pwParent ) {
		const NSRect rParent = _pwParent.frame;
		const NSSize sSize = pawThis.window.frame.size;
		[pawThis.window setFrameOrigin:NSMakePoint( rParent.origin.x + (rParent.size.width - sSize.width) * 0.5,
			rParent.origin.y + (rParent.size.height - sSize.height) * 0.5 )];
	}
	else { [pawThis.window center]; }
	[NSApp runModalForWindow:pawThis.window];
	[pawThis.window orderOut:nil];
	pawThis.window.delegate = nil;
}

/**
 * Makes a label.
 *
 * \param _pcText The UTF-8 text.
 * \return Returns the label, sized to fit.
 */
- ( NSTextField * )										label:( const char * )_pcText {
	NSTextField * ptfRet = [NSTextField labelWithString:[NSString stringWithUTF8String:_pcText]];
	[ptfRet sizeToFit];
	return ptfRet;
}

/**
 * Makes a link.
 *
 * \param _psText The text.
 * \param _pcUrl The UTF-8 URL.
 * \return Returns the link, sized to fit.
 */
- ( LSNAboutLink * )									link:( NSString * )_psText url:( const char * )_pcUrl {
	LSNAboutLink * palRet = [[LSNAboutLink alloc] initWithFrame:NSZeroRect];
	palRet.bordered = NO;
	[palRet setButtonType:NSButtonTypeMomentaryChange];
	NSDictionary * pdAttr = @{
		NSForegroundColorAttributeName : [NSColor linkColor],
		NSUnderlineStyleAttributeName : @( NSUnderlineStyleSingle ),
		NSFontAttributeName : [NSFont systemFontOfSize:[NSFont systemFontSize]],
	};
	palRet.attributedTitle = [[NSAttributedString alloc] initWithString:_psText attributes:pdAttr];
	palRet.url = [NSString stringWithUTF8String:_pcUrl];
	palRet.target = self;
	palRet.action = @selector( openLink: );
	[palRet sizeToFit];
	return palRet;
}

/**
 * Makes a group box (the controls are placed over it).
 *
 * \param _pcTitle The UTF-8 title.
 * \param _rFrame The frame.
 * \return Returns the box.
 */
- ( NSBox * )											group:( const char * )_pcTitle frame:( NSRect )_rFrame {
	NSBox * pbRet = [[NSBox alloc] initWithFrame:_rFrame];
	pbRet.title = [NSString stringWithUTF8String:_pcTitle];
	pbRet.titlePosition = NSAtTop;
	pbRet.boxType = NSBoxPrimary;
	return pbRet;
}

/**
 * Creates the dialog (the layout of LSNAboutWindowLayout.cpp:  2 groups, the text box, and OK at the bottom right).
 */
- ( void )												build {
	constexpr CGFloat fMargin = 16.0;						// Around the groups.
	constexpr CGFloat fPad = 12.0;							// Inside the groups.
	constexpr CGFloat fTitle = 22.0;						// The group title.
	constexpr CGFloat fGap = 6.0;							// Between lines.
	constexpr CGFloat fTextH = 132.0;						// The credits text box.

	NSTextField * ptfDesc = [self label:lsn::CPortableStrings::m_pcAboutDesc];
	NSTextField * ptfCreator = [self label:lsn::CPortableStrings::m_pcAboutCreator];
	NSTextField * ptfCopyright = [self label:lsn::CPortableStrings::m_pcAboutCopyright];
	LSNAboutLink * palGitHub = [self link:[NSString stringWithUTF8String:lsn::CPortableStrings::m_pcGitHubUrl] url:lsn::CPortableStrings::m_pcGitHubUrl];
	NSString * psIcons8 = [NSString stringWithFormat:@"%s:  %s", lsn::CPortableStrings::m_pcAboutIcons8, lsn::CPortableStrings::m_pcIcons8Url];
	LSNAboutLink * palIcons8 = [self link:psIcons8 url:lsn::CPortableStrings::m_pcIcons8Url];

	const CGFloat fContentW = std::max<CGFloat>( { 440.0, ptfDesc.frame.size.width, ptfCreator.frame.size.width, ptfCopyright.frame.size.width,
		palGitHub.frame.size.width, palIcons8.frame.size.width } );
	const CGFloat fGroupW = fContentW + fPad * 2.0;
	const CGFloat fW = fGroupW + fMargin * 2.0;
	const CGFloat fX = fMargin + fPad;

	CGFloat fY = fMargin + fTitle;
	NSView * pvLines[] = { ptfDesc, ptfCreator, ptfCopyright, palGitHub };
	for ( NSView * pvThis : pvLines ) {
		[pvThis setFrameOrigin:NSMakePoint( fX, fY )];
		fY += pvThis.frame.size.height + fGap;
	}
	const NSRect rGroup0 = NSMakeRect( fMargin, fMargin, fGroupW, fY - fMargin + fPad - fGap );

	const CGFloat fGroup1Y = NSMaxY( rGroup0 ) + fMargin * 0.5;
	fY = fGroup1Y + fTitle;
	[palIcons8 setFrameOrigin:NSMakePoint( fX, fY )];
	fY += palIcons8.frame.size.height + fGap;
	NSScrollView * psvScroll = [[NSScrollView alloc] initWithFrame:NSMakeRect( fX, fY, fContentW, fTextH )];
	psvScroll.hasVerticalScroller = YES;
	psvScroll.borderType = NSBezelBorder;
	psvScroll.autohidesScrollers = NO;
	const NSSize sText = psvScroll.contentSize;
	NSTextView * ptvCredits = [[NSTextView alloc] initWithFrame:NSMakeRect( 0.0, 0.0, sText.width, sText.height )];
	ptvCredits.editable = NO;
	ptvCredits.selectable = YES;
	ptvCredits.richText = NO;
	ptvCredits.font = [NSFont systemFontOfSize:[NSFont smallSystemFontSize]];
	ptvCredits.textContainerInset = NSMakeSize( 2.0, 4.0 );
	ptvCredits.verticallyResizable = YES;
	ptvCredits.horizontallyResizable = NO;
	ptvCredits.autoresizingMask = NSViewWidthSizable;
	ptvCredits.textContainer.widthTracksTextView = YES;
	ptvCredits.string = [NSString stringWithUTF8String:lsn::CPortableStrings::m_pcAboutCreditsText];
	psvScroll.documentView = ptvCredits;
	fY += fTextH + fPad;
	const NSRect rGroup1 = NSMakeRect( fMargin, fGroup1Y, fGroupW, fY - fGroup1Y );

	NSButton * pbOk = [NSButton buttonWithTitle:[NSString stringWithUTF8String:lsn::CPortableStrings::m_pcOk] target:self action:@selector( ok: )];
	pbOk.keyEquivalent = @"\r";
	[pbOk sizeToFit];
	const CGFloat fOkW = std::max<CGFloat>( 90.0, pbOk.frame.size.width );
	const CGFloat fOkY = NSMaxY( rGroup1 ) + fMargin * 0.75;
	pbOk.frame = NSMakeRect( fW - fMargin - fOkW, fOkY, fOkW, pbOk.frame.size.height );
	const CGFloat fH = NSMaxY( pbOk.frame ) + fMargin;

	LSNAboutFlippedView * pfvContent = [[LSNAboutFlippedView alloc] initWithFrame:NSMakeRect( 0.0, 0.0, fW, fH )];
	[pfvContent addSubview:[self group:lsn::CPortableStrings::m_pcAboutTitle frame:rGroup0]];
	[pfvContent addSubview:[self group:lsn::CPortableStrings::m_pcAboutCredits frame:rGroup1]];
	for ( NSView * pvThis : pvLines ) { [pfvContent addSubview:pvThis]; }
	[pfvContent addSubview:palIcons8];
	[pfvContent addSubview:psvScroll];
	[pfvContent addSubview:pbOk];

	self.window = [[LSNAboutPanel alloc] initWithContentRect:NSMakeRect( 0.0, 0.0, fW, fH )
		styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable)
		backing:NSBackingStoreBuffered defer:NO];
	self.window.releasedWhenClosed = NO;
	self.window.title = [NSString stringWithUTF8String:lsn::CPortableStrings::m_pcAboutBeesNes];
	self.window.contentView = pfvContent;
	self.window.delegate = self;
	[self.window setDefaultButtonCell:pbOk.cell];
	[self.window makeFirstResponder:pbOk];
}

/**
 * Opens a link in the default browser.
 *
 * \param _palSender The link.
 */
- ( void )												openLink:( LSNAboutLink * )_palSender {
	NSURL * puUrl = [NSURL URLWithString:_palSender.url];
	if ( puUrl ) { [[NSWorkspace sharedWorkspace] openURL:puUrl]; }
}

/**
 * Closes the dialog (OK).
 *
 * \param _pSender The sender.
 */
- ( void )												ok:( id )_pSender {
	[NSApp stopModal];
}

/**
 * Ends the modal loop when the window's close button is used.
 *
 * \param _nNotification The notification.
 */
- ( void )												windowWillClose:( NSNotification * )_nNotification {
	[NSApp stopModal];
}

@end

#endif	// #ifdef __APPLE__
