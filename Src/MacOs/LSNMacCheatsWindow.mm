#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

#include "LSNMacCheatsWindow.h"
#include "LSNMacUi.h"
#include "../Portable/LSNPortableCheatsModel.h"
#include "../Portable/LSNPortableStrings.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <vector>

using namespace lsn::macui;

namespace {

	/** The tags of the controls and menu items of the Cheats dialogs. */
	enum LSN_CHEAT_TAGS : NSInteger {
		LSN_CT_IMPORT											= 1,				/**< The Import button. */
		LSN_CT_EXPORT,																/**< The Export Selected button. */
		LSN_CT_ADD,																	/**< The Add button. */
		LSN_CT_DELETE,																/**< The Delete button. */
		LSN_CT_EDIT,																/**< The Edit button. */
		LSN_CT_DUPLICATE,															/**< The Duplicate button. */
		LSN_CT_ACTIVATE,															/**< The Activate/Deactivate button. */
		LSN_CT_ACTIVATE_WITH_HOTKEY,												/**< The Activate With Hotkey button. */
		LSN_CT_OK,																	/**< The OK button. */
		LSN_CT_CANCEL,																/**< The Cancel button. */
		LSN_CT_CLEAR_HOTKEYS,														/**< Clear Hotkeys (context menu). */
		LSN_CT_DISABLE_ALL,															/**< Disable All Cheats (context menu). */
		LSN_CT_REVEAL_ENABLED,														/**< Reveal Enabled Cheats (context menu). */
		LSN_CT_SELECT_ENABLED,														/**< Select Enabled Cheats (context menu). */
		LSN_CT_EXPAND_SELECTED,														/**< Expand Selected (context menu). */
		LSN_CT_EXPAND_ALL,															/**< Expand All (context menu). */
		LSN_CT_COLLAPSE_SELECTED,													/**< Collapse Selected (context menu). */
		LSN_CT_COLLAPSE_ALL,														/**< Collapse All (context menu). */

		LSN_CE_TOGGLE											= 100,				/**< The Toggle radio button of the edit dialog. */
		LSN_CE_ENABLE_DISABLE,														/**< The Enable/Disable radio button of the edit dialog. */
		LSN_CE_KEY1,																/**< The Toggle/Enable key button of the edit dialog. */
		LSN_CE_KEY2,																/**< The Disable key button of the edit dialog. */
		LSN_CE_CLEAR,																/**< The Clear Hotkeys button of the edit dialog. */
		LSN_CE_OK,																	/**< The OK button of the edit dialog. */
		LSN_CE_CANCEL,																/**< The Cancel button of the edit dialog. */
	};

	/** The margin between controls and the edges of the windows. */
	constexpr CGFloat											LSN_M = 12.0;

	/** The height of a button row. */
	constexpr CGFloat											LSN_BUTTON_H = 24.0;

	/** The space above the controls inside a group box (for its title). */
	constexpr CGFloat											LSN_GROUP_TITLE = 22.0;

	/**
	 * Adds a multi-line text box (a text view in a scroll view) to a view.
	 *
	 * \param _pvParent The view.
	 * \param _rRect The frame of the box.
	 * \param _bEditable Whether the text can be edited.
	 * \param _bFixedFont Whether the box uses a fixed-width font.
	 * \param _pScroll Receives the scroll view.
	 * \return Returns the text view.
	 */
	NSTextView *												TextBox( NSView * _pvParent, NSRect _rRect, bool _bEditable, bool _bFixedFont, NSScrollView * __strong * _pScroll ) {
		NSScrollView * psvScroll = [[NSScrollView alloc] initWithFrame:_rRect];
		psvScroll.hasVerticalScroller = YES;
		psvScroll.borderType = NSBezelBorder;
		const NSSize sContent = [NSScrollView contentSizeForFrameSize:_rRect.size horizontalScrollerClass:nil verticalScrollerClass:[NSScroller class]
			borderType:NSBezelBorder controlSize:NSControlSizeRegular scrollerStyle:NSScrollerStyleLegacy];
		NSTextView * ptvRet = [[NSTextView alloc] initWithFrame:NSMakeRect( 0.0, 0.0, sContent.width, sContent.height )];
		ptvRet.minSize = NSMakeSize( 0.0, sContent.height );
		ptvRet.maxSize = NSMakeSize( CGFLOAT_MAX, CGFLOAT_MAX );
		ptvRet.verticallyResizable = YES;
		ptvRet.horizontallyResizable = NO;
		ptvRet.autoresizingMask = NSViewWidthSizable;
		ptvRet.textContainer.widthTracksTextView = YES;
		ptvRet.editable = _bEditable;
		ptvRet.selectable = YES;
		ptvRet.richText = NO;
		ptvRet.allowsUndo = YES;
		ptvRet.automaticQuoteSubstitutionEnabled = NO;
		ptvRet.automaticDashSubstitutionEnabled = NO;
		ptvRet.automaticTextReplacementEnabled = NO;
		ptvRet.automaticSpellingCorrectionEnabled = NO;
		ptvRet.font = _bFixedFont ? [NSFont userFixedPitchFontOfSize:0.0] : [NSFont systemFontOfSize:0.0];
		psvScroll.documentView = ptvRet;
		[_pvParent addSubview:psvScroll];
		if ( _pScroll ) { (*_pScroll) = psvScroll; }
		return ptvRet;
	}

	/**
	 * Adds a push button with a frame in points to a view.
	 *
	 * \param _pvParent The view.
	 * \param _rRect The frame of the button.
	 * \param _pcText The UTF-8 title.
	 * \param _idTarget The target of the action.
	 * \param _iTag The tag of the button.
	 * \param _armMask The autoresizing mask.
	 * \return Returns the button.
	 */
	NSButton *													PushButton( NSView * _pvParent, NSRect _rRect, const char * _pcText, id _idTarget, NSInteger _iTag, NSAutoresizingMaskOptions _armMask ) {
		NSButton * pbRet = [NSButton buttonWithTitle:Ns( _pcText ) target:_idTarget action:@selector( control: )];
		pbRet.frame = _rRect;
		pbRet.tag = _iTag;
		pbRet.lineBreakMode = NSLineBreakByTruncatingTail;
		pbRet.autoresizingMask = _armMask;
		[_pvParent addSubview:pbRet];
		return pbRet;
	}

	/**
	 * Adds a label with a frame in points to a view.
	 *
	 * \param _pvParent The view.
	 * \param _rRect The frame of the label.
	 * \param _sText The UTF-8 text.
	 * \param _armMask The autoresizing mask.
	 * \return Returns the label.
	 */
	NSTextField *												TextLabel( NSView * _pvParent, NSRect _rRect, const std::string &_sText, NSAutoresizingMaskOptions _armMask ) {
		NSTextField * ptfRet = [NSTextField labelWithString:Ns( _sText )];
		ptfRet.frame = _rRect;
		ptfRet.lineBreakMode = NSLineBreakByTruncatingTail;
		ptfRet.autoresizingMask = _armMask;
		[_pvParent addSubview:ptfRet];
		return ptfRet;
	}

	/**
	 * Shows a message.
	 *
	 * \param _sTitle The UTF-8 title.
	 * \param _sText The UTF-8 message.
	 * \param _bWarning Whether to show a warning (otherwise information).
	 */
	void														ShowMessage( const std::string &_sTitle, const std::string &_sText, bool _bWarning ) {
		NSAlert * paAlert = [[NSAlert alloc] init];
		paAlert.alertStyle = _bWarning ? NSAlertStyleWarning : NSAlertStyleInformational;
		paAlert.messageText = Ns( _sTitle );
		paAlert.informativeText = Ns( _sText );
		[paAlert runModal];
	}

	/**
	 * Asks a Yes/No question.
	 *
	 * \param _sTitle The UTF-8 title.
	 * \param _sText The UTF-8 question.
	 * \return Returns true if Yes was pressed.
	 */
	bool														AskYesNo( const std::string &_sTitle, const std::string &_sText ) {
		NSAlert * paAlert = [[NSAlert alloc] init];
		paAlert.alertStyle = NSAlertStyleWarning;
		paAlert.messageText = Ns( _sTitle );
		paAlert.informativeText = Ns( _sText );
		[paAlert addButtonWithTitle:Ns( lsn::CPortableStrings::m_pcYes )];
		[paAlert addButtonWithTitle:Ns( lsn::CPortableStrings::m_pcNo )];
		return [paAlert runModal] == NSAlertFirstButtonReturn;
	}

	/**
	 * Converts a localized string that uses Windows line breaks for display.
	 *
	 * \param _pcText The UTF-8 string.
	 * \return Returns the string with "\n" line breaks.
	 */
	std::string													Localized( const char * _pcText ) {
		return lsn::CCheatsModel::Lines( _pcText ? _pcText : "" );
	}

}


// == LSNCheatsFlippedView.
/**
 * Class LSNCheatsFlippedView
 * \brief A view with a top-left origin, like the layouts.
 *
 * Description: A view with a top-left origin, like the layouts.
 */
@interface LSNCheatsFlippedView : NSView
@end

@implementation LSNCheatsFlippedView
/**
 * Makes the view use a top-left origin, like the layouts.
 *
 * \return Returns YES.
 */
- ( BOOL )												isFlipped { return YES; }
@end


// == LSNCheatEditDialog.
/**
 * Class LSNCheatEditDialog
 * \brief The Add/Edit/Duplicate Cheat and Activate With Hotkey dialog.
 *
 * Description: The Add/Edit/Duplicate Cheat and Activate With Hotkey dialog.
 */
@interface LSNCheatEditDialog : NSObject <NSWindowDelegate, NSTextViewDelegate> {
	lsn::CCheatEditModel *								m_pcemModel;				/**< The model of the dialog (owned by the caller). */
	NSWindow *											m_pwWindow;					/**< The window. */
	NSTextField *										m_ptfTitle;					/**< The Title field. */
	NSTextView *										m_ptvNotes;					/**< The Description field. */
	NSTextView *										m_ptvGameGenie;				/**< The Game Genie codes. */
	NSTextView *										m_ptvRaw;					/**< The AAAA:VV:CC codes. */
	NSButton *											m_pbEnabled;				/**< The Enabled check box. */
	NSButton *											m_pbToggle;					/**< The Toggle radio button. */
	NSButton *											m_pbEnableDisable;			/**< The Enable/Disable radio button. */
	NSTextField *										m_ptfKey1Label;				/**< The label of the first key. */
	NSButton *											m_pbKey1;					/**< The button of the first key. */
	NSTextField *										m_ptfKey2Label;				/**< The label of the Disable key. */
	NSButton *											m_pbKey2;					/**< The button of the Disable key. */
	NSButton *											m_pbClear;					/**< The Clear Hotkeys button. */
	id													m_idMonitor;				/**< The event monitor that listens for hotkeys. */
	int													m_iListening;				/**< The key being listened for (1 or 2), or 0. */
	BOOL												m_bSyncing;					/**< Set while one code field is updated from the other. */
	BOOL												m_bOk;						/**< Set when the dialog is closed with OK. */
}
/**
 * Shows the dialog (modal).
 *
 * \param _pcemModel The model of the dialog.  Holds the result if YES is returned.
 * \return Returns YES if the dialog was closed with OK.
 */
- ( BOOL )												runWithModel:( lsn::CCheatEditModel * )_pcemModel;
@end

@implementation LSNCheatEditDialog

/**
 * Shows the dialog (modal).
 *
 * \param _pcemModel The model of the dialog.  Holds the result if YES is returned.
 * \return Returns YES if the dialog was closed with OK.
 */
- ( BOOL )												runWithModel:( lsn::CCheatEditModel * )_pcemModel {
	using namespace lsn;
	m_pcemModel = _pcemModel;
	m_pcemModel->Begin();
	m_iListening = 0;
	m_bOk = NO;

	const CGFloat fW = 620.0;
	const CGFloat fInX = LSN_M * 2.0;
	const CGFloat fInW = fW - LSN_M * 4.0;
	const CGFloat fLabelW = 90.0;
	CGFloat fY = LSN_M + LSN_GROUP_TITLE;
	LSNCheatsFlippedView * pvContent = [[LSNCheatsFlippedView alloc] initWithFrame:NSMakeRect( 0.0, 0.0, fW, 600.0 )];
	const NSAutoresizingMaskOptions armTopWide = NSViewWidthSizable | NSViewMaxYMargin;
	const NSAutoresizingMaskOptions armTopLeft = NSViewMaxXMargin | NSViewMaxYMargin;

	// == The cheat.
	NSBox * pbCheat = [[NSBox alloc] init];
	pbCheat.title = Ns( CPortableStrings::m_pcCheatsTitle );
	pbCheat.titlePosition = NSAtTop;
	[pvContent addSubview:pbCheat];
	TextLabel( pvContent, NSMakeRect( fInX, fY + 3.0, fLabelW, 18.0 ), CPortableStrings::m_pcCheatTitleLabel, armTopLeft );
	m_ptfTitle = [NSTextField textFieldWithString:Ns( m_pcemModel->TitleText() )];
	m_ptfTitle.frame = NSMakeRect( fInX + fLabelW, fY, fInW - fLabelW, 22.0 );
	m_ptfTitle.autoresizingMask = armTopWide;
	[pvContent addSubview:m_ptfTitle];
	fY += 22.0 + LSN_M;

	TextLabel( pvContent, NSMakeRect( fInX, fY, fInW, 18.0 ), CPortableStrings::m_pcCheatDescriptionLabel, armTopWide );
	fY += 18.0 + 4.0;
	NSScrollView * psvNotes = nil;
	m_ptvNotes = TextBox( pvContent, NSMakeRect( fInX, fY, fInW, 90.0 ), true, false, &psvNotes );
	m_ptvNotes.string = Ns( m_pcemModel->NotesText() );
	psvNotes.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
	fY += 90.0 + LSN_M;

	// The codes, side by side.  Both sides grow with the window; the right side moves.
	const CGFloat fCodeW = (fInW - LSN_M) / 2.0;
	TextLabel( pvContent, NSMakeRect( fInX, fY, fCodeW, 18.0 ), CPortableStrings::m_pcCheatGameGenie, NSViewWidthSizable | NSViewMaxXMargin | NSViewMinYMargin );
	TextLabel( pvContent, NSMakeRect( fInX + fCodeW + LSN_M, fY, fCodeW, 18.0 ), CPortableStrings::m_pcCheatRawFormat, NSViewWidthSizable | NSViewMinXMargin | NSViewMinYMargin );
	fY += 18.0 + 4.0;
	NSScrollView * psvGameGenie = nil;
	NSScrollView * psvRaw = nil;
	m_ptvGameGenie = TextBox( pvContent, NSMakeRect( fInX, fY, fCodeW, 120.0 ), true, true, &psvGameGenie );
	m_ptvRaw = TextBox( pvContent, NSMakeRect( fInX + fCodeW + LSN_M, fY, fCodeW, 120.0 ), true, true, &psvRaw );
	psvGameGenie.autoresizingMask = NSViewWidthSizable | NSViewMaxXMargin | NSViewMinYMargin;
	psvRaw.autoresizingMask = NSViewWidthSizable | NSViewMinXMargin | NSViewMinYMargin;
	m_bSyncing = YES;
	m_ptvGameGenie.string = Ns( m_pcemModel->GameGenieText() );
	m_ptvRaw.string = Ns( m_pcemModel->RawText() );
	m_bSyncing = NO;
	m_ptvGameGenie.delegate = self;
	m_ptvRaw.delegate = self;
	fY += 120.0 + 4.0;
	NSTextField * ptfHint = [NSTextField wrappingLabelWithString:Ns( CPortableStrings::m_pcCheatEditHint )];
	ptfHint.frame = NSMakeRect( fInX, fY, fInW, 34.0 );
	ptfHint.font = [NSFont systemFontOfSize:[NSFont smallSystemFontSize]];
	ptfHint.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
	[pvContent addSubview:ptfHint];
	fY += 34.0 + 6.0;
	m_pbEnabled = [NSButton checkboxWithTitle:Ns( CPortableStrings::m_pcCheatEnabled ) target:nil action:nil];
	m_pbEnabled.frame = NSMakeRect( fInX, fY, fInW, 20.0 );
	m_pbEnabled.state = m_pcemModel->acActive.bEnabled ? NSControlStateValueOn : NSControlStateValueOff;
	m_pbEnabled.autoresizingMask = NSViewMaxXMargin | NSViewMinYMargin;
	[pvContent addSubview:m_pbEnabled];
	fY += 20.0 + LSN_M;
	pbCheat.frame = NSMakeRect( LSN_M, LSN_M, fW - LSN_M * 2.0, fY - LSN_M );
	pbCheat.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;

	// == The hotkeys (fixed height, at the bottom).
	const CGFloat fHotkeyY = fY + 4.0;
	fY = fHotkeyY + LSN_GROUP_TITLE;
	const NSAutoresizingMaskOptions armBottomLeft = NSViewMaxXMargin | NSViewMinYMargin;
	const NSAutoresizingMaskOptions armBottomRight = NSViewMinXMargin | NSViewMinYMargin;
	m_pbToggle = [NSButton radioButtonWithTitle:Ns( CPortableStrings::m_pcCheatToggle ) target:self action:@selector( control: )];
	m_pbToggle.frame = NSMakeRect( fInX, fY, 110.0, 20.0 );
	m_pbToggle.tag = LSN_CE_TOGGLE;
	m_pbToggle.autoresizingMask = armBottomLeft;
	[pvContent addSubview:m_pbToggle];
	m_pbEnableDisable = [NSButton radioButtonWithTitle:Ns( CPortableStrings::m_pcCheatEnableDisable ) target:self action:@selector( control: )];
	m_pbEnableDisable.frame = NSMakeRect( fInX + 120.0, fY, 160.0, 20.0 );
	m_pbEnableDisable.tag = LSN_CE_ENABLE_DISABLE;
	m_pbEnableDisable.autoresizingMask = armBottomLeft;
	[pvContent addSubview:m_pbEnableDisable];
	m_pbClear = PushButton( pvContent, NSMakeRect( fInX + fInW - 140.0, fY - 2.0, 140.0, LSN_BUTTON_H ), CPortableStrings::m_pcCheatClearHotkeys, self, LSN_CE_CLEAR, armBottomRight );
	fY += 20.0 + LSN_M;
	const CGFloat fKeyLabelW = 100.0;
	const CGFloat fKeyW = (fInW - LSN_M * 2.0) / 2.0 - fKeyLabelW;
	m_ptfKey1Label = TextLabel( pvContent, NSMakeRect( fInX, fY + 3.0, fKeyLabelW, 18.0 ), m_pcemModel->Key1Label(), armBottomLeft );
	m_pbKey1 = PushButton( pvContent, NSMakeRect( fInX + fKeyLabelW, fY, fKeyW, LSN_BUTTON_H ), "", self, LSN_CE_KEY1, NSViewWidthSizable | NSViewMaxXMargin | NSViewMinYMargin );
	const CGFloat fKey2X = fInX + fKeyLabelW + fKeyW + LSN_M * 2.0;
	m_ptfKey2Label = TextLabel( pvContent, NSMakeRect( fKey2X, fY + 3.0, fKeyLabelW, 18.0 ), CPortableStrings::m_pcCheatDisableKey, NSViewMinXMargin | NSViewMinYMargin );
	m_pbKey2 = PushButton( pvContent, NSMakeRect( fKey2X + fKeyLabelW, fY, fKeyW, LSN_BUTTON_H ), "", self, LSN_CE_KEY2, NSViewWidthSizable | NSViewMinXMargin | NSViewMinYMargin );
	fY += LSN_BUTTON_H + LSN_M;
	NSBox * pbHotkeys = [[NSBox alloc] initWithFrame:NSMakeRect( LSN_M, fHotkeyY, fW - LSN_M * 2.0, fY - fHotkeyY )];
	pbHotkeys.title = Ns( CPortableStrings::m_pcCheatHotkeysGroup );
	pbHotkeys.titlePosition = NSAtTop;
	pbHotkeys.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
	[pvContent addSubview:pbHotkeys positioned:NSWindowBelow relativeTo:nil];
	[pvContent addSubview:pbCheat positioned:NSWindowBelow relativeTo:nil];

	// == OK and Cancel.
	fY += 4.0;
	NSButton * pbOk = PushButton( pvContent, NSMakeRect( fW - LSN_M - 100.0 * 2.0 - LSN_M, fY, 100.0, LSN_BUTTON_H ), CPortableStrings::m_pcOk, self, LSN_CE_OK, armBottomRight );
	pbOk.keyEquivalent = @"\r";
	NSButton * pbCancel = PushButton( pvContent, NSMakeRect( fW - LSN_M - 100.0, fY, 100.0, LSN_BUTTON_H ), CPortableStrings::m_pcCancel, self, LSN_CE_CANCEL, armBottomRight );
	pbCancel.keyEquivalent = @"\033";
	fY += LSN_BUTTON_H + LSN_M;
	pvContent.autoresizesSubviews = NO;
	[pvContent setFrameSize:NSMakeSize( fW, fY )];
	pvContent.autoresizesSubviews = YES;

	if ( m_pcemModel->bReadOnlyContent ) {
		// Built-in cheats:  only the enabled state and hotkeys can change.
		m_ptfTitle.editable = NO;
		m_ptvNotes.editable = NO;
		m_ptvGameGenie.editable = NO;
		m_ptvRaw.editable = NO;
	}
	[self updateHotkeyControls];

	m_pwWindow = MakeWindow( m_pcemModel->sTitle, NSMakeSize( fW, fY ), pvContent, true );
	m_pwWindow.contentMinSize = NSMakeSize( 480.0, fY );
	m_pwWindow.delegate = self;
	[m_pwWindow makeFirstResponder:m_ptfTitle];
	__weak LSNCheatEditDialog * pcedWeak = self;
	m_idMonitor = [NSEvent addLocalMonitorForEventsMatchingMask:(NSEventMaskKeyDown | NSEventMaskLeftMouseDown) handler:^NSEvent * ( NSEvent * _peEvent ) {
		LSNCheatEditDialog * pcedThis = pcedWeak;
		return pcedThis ? [pcedThis handleEvent:_peEvent] : _peEvent;
	}];
	[NSApp runModalForWindow:m_pwWindow];
	[NSEvent removeMonitor:m_idMonitor];
	m_idMonitor = nil;
	[m_pwWindow orderOut:nil];
	return m_bOk;
}

/**
 * Takes a key press as the hotkey being listened for, and stops listening on a mouse click elsewhere.
 *
 * \param _peEvent The event.
 * \return Returns the event, or nil if it was consumed.
 */
- ( NSEvent * )											handleEvent:( NSEvent * )_peEvent {
	using namespace lsn;
	if ( _peEvent.window != m_pwWindow || !m_iListening ) { return _peEvent; }
	switch ( _peEvent.type ) {
		case NSEventTypeKeyDown : {
			if ( _peEvent.isARepeat ) { return nil; }
			const int iListening = m_iListening;
			m_iListening = 0;
			// Escape stops listening and keeps the previous key.
			if ( _peEvent.keyCode != 53 ) {
				CCheatManager::LSN_CHEAT_KEY kKey;
				kKey.ui32Code = uint32_t( _peEvent.keyCode ) + 1;
				kKey.ui8Modifiers = CMacCheatsDialog::Modifiers( uint64_t( _peEvent.modifierFlags ) );
				const std::string sError = m_pcemModel->SetKey( iListening, kKey );
				if ( sError.size() ) {
					[self updateHotkeyControls];
					ShowMessage( CPortableStrings::m_pcError, sError, true );
					return nil;
				}
			}
			[self updateHotkeyControls];
			return nil;
		}
		case NSEventTypeLeftMouseDown : {
			NSView * pvHit = [m_pwWindow.contentView hitTest:[m_pwWindow.contentView convertPoint:_peEvent.locationInWindow fromView:nil]];
			NSButton * pbListening = (m_iListening == 2) ? m_pbKey2 : m_pbKey1;
			if ( pvHit != pbListening ) {
				// Clicking elsewhere keeps the previous key.
				m_iListening = 0;
				[self updateHotkeyControls];
			}
			return _peEvent;
		}
		default : { return _peEvent; }
	}
}

/**
 * Updates the hotkey labels and buttons for the current mode and keys.
 */
- ( void )												updateHotkeyControls {
	using namespace lsn;
	const bool bToggle = m_pcemModel->ToggleMode();
	m_pbToggle.state = bToggle ? NSControlStateValueOn : NSControlStateValueOff;
	m_pbEnableDisable.state = bToggle ? NSControlStateValueOff : NSControlStateValueOn;
	SetText( m_ptfKey1Label, m_pcemModel->Key1Label() );
	SetTitle( m_pbKey1, (m_iListening == 1) ? std::string( CPortableStrings::m_pcCheatPressAKey ) : m_pcemModel->KeyButtonText( 1 ) );
	SetTitle( m_pbKey2, (m_iListening == 2) ? std::string( CPortableStrings::m_pcCheatPressAKey ) : m_pcemModel->KeyButtonText( 2 ) );
	m_pbKey2.hidden = bToggle;
	m_ptfKey2Label.hidden = bToggle;
	m_pbClear.enabled = m_pcemModel->HasKeys();
}

/**
 * Keeps the two code fields in step.
 *
 * \param _nNotification The notification.
 */
- ( void )												textDidChange:( NSNotification * )_nNotification {
	if ( m_bSyncing ) { return; }
	const bool bFromGameGenie = _nNotification.object == m_ptvGameGenie;
	if ( !bFromGameGenie && _nNotification.object != m_ptvRaw ) { return; }
	NSTextView * ptvSrc = bFromGameGenie ? m_ptvGameGenie : m_ptvRaw;
	NSTextView * ptvDst = bFromGameGenie ? m_ptvRaw : m_ptvGameGenie;
	const std::string sDst = Str( ptvDst.string );
	const std::string sNew = lsn::CCheatEditModel::SyncCodes( Str( ptvSrc.string ), sDst, bFromGameGenie );
	if ( sNew != sDst ) {
		m_bSyncing = YES;
		ptvDst.string = Ns( sNew );
		m_bSyncing = NO;
	}
}

/**
 * Handles the buttons of the dialog.
 *
 * \param _pcSender The button.
 */
- ( void )												control:( NSControl * )_pcSender {
	using namespace lsn;
	switch ( _pcSender.tag ) {
		case LSN_CE_TOGGLE : {
			m_pcemModel->SetToggleMode( true );
			[self updateHotkeyControls];
			break;
		}
		case LSN_CE_ENABLE_DISABLE : {
			m_pcemModel->SetToggleMode( false );
			[self updateHotkeyControls];
			break;
		}
		case LSN_CE_KEY1 : {}									LSN_FALLTHROUGH
		case LSN_CE_KEY2 : {
			if ( m_iListening == 0 ) {
				m_iListening = (_pcSender.tag == LSN_CE_KEY1) ? 1 : 2;
				[self updateHotkeyControls];
			}
			break;
		}
		case LSN_CE_CLEAR : {
			m_iListening = 0;
			m_pcemModel->ClearKeys();
			[self updateHotkeyControls];
			break;
		}
		case LSN_CE_OK : {
			m_iListening = 0;
			CCheatEditModel::LSN_FIELDS fFocus = CCheatEditModel::LSN_F_NONE;
			const std::string sError = m_pcemModel->Apply( Str( m_ptfTitle.stringValue ), Str( m_ptvNotes.string ), Str( m_ptvGameGenie.string ),
				Str( m_ptvRaw.string ), m_pbEnabled.state == NSControlStateValueOn, fFocus );
			if ( sError.size() ) {
				[self updateHotkeyControls];
				ShowMessage( CPortableStrings::m_pcError, sError, true );
				switch ( fFocus ) {
					case CCheatEditModel::LSN_F_TITLE : { [m_pwWindow makeFirstResponder:m_ptfTitle]; break; }
					case CCheatEditModel::LSN_F_RAW : { [m_pwWindow makeFirstResponder:m_ptvRaw]; break; }
					case CCheatEditModel::LSN_F_KEY2 : { [m_pwWindow makeFirstResponder:m_pbKey2]; break; }
					default : {}
				}
				break;
			}
			m_bOk = YES;
			[NSApp stopModalWithCode:NSModalResponseOK];
			break;
		}
		case LSN_CE_CANCEL : {
			[NSApp stopModalWithCode:NSModalResponseCancel];
			break;
		}
		default : {}
	}
}

/**
 * Closes the dialog (as Cancel).
 *
 * \param _pwSender The window.
 * \return Returns NO (the modal loop closes the window).
 */
- ( BOOL )												windowShouldClose:( NSWindow * )_pwSender {
	[NSApp stopModalWithCode:NSModalResponseCancel];
	return NO;
}

@end


// == LSNCheatsDialog.
/**
 * Class LSNCheatsDialog
 * \brief The Cheats dialog.
 *
 * Description: The Cheats dialog.
 */
@interface LSNCheatsDialog : NSObject <NSWindowDelegate, NSSearchFieldDelegate, NSOutlineViewDataSource, NSOutlineViewDelegate, NSMenuDelegate> {
	lsn::CCheatsModel									m_cmModel;					/**< The model of the dialog. */
	NSWindow *											m_pwWindow;					/**< The window. */
	NSOutlineView *										m_povTree;					/**< The tree of games and cheats. */
	NSSearchField *										m_psfFilter;				/**< The Filter field. */
	NSSearchField *										m_psfSearch;				/**< The Search field. */
	NSTextView *										m_ptvCodes;					/**< The codes of the selection. */
	NSTextView *										m_ptvNotes;					/**< The notes of the selection. */
	NSButton *											m_pbExport;					/**< The Export Selected button. */
	NSButton *											m_pbDelete;					/**< The Delete button. */
	NSButton *											m_pbEdit;					/**< The Edit button. */
	NSButton *											m_pbDuplicate;				/**< The Duplicate button. */
	NSButton *											m_pbActivate;				/**< The Activate/Deactivate button. */
	NSButton *											m_pbActivateWithHotkey;		/**< The Activate With Hotkey button. */
	NSMutableArray<NSNumber *> *						m_paItems;					/**< The item objects of the rows (the index of each row). */
	BOOL												m_bSyncing;					/**< Set while the tree is updated from the model. */
}
/**
 * Shows the Cheats dialog (modal).
 *
 * \param _pcmManager The cheat manager.
 */
- ( void )												runWithManager:( lsn::CCheatManager * )_pcmManager;
@end

@implementation LSNCheatsDialog

/**
 * Shows the Cheats dialog (modal).
 *
 * \param _pcmManager The cheat manager.
 */
- ( void )												runWithManager:( lsn::CCheatManager * )_pcmManager {
	using namespace lsn;
	m_paItems = [NSMutableArray array];
	const CGFloat fW = 960.0;
	const CGFloat fH = 600.0;
	const CGFloat fRightW = 330.0;
	LSNCheatsFlippedView * pvContent = [[LSNCheatsFlippedView alloc] initWithFrame:NSMakeRect( 0.0, 0.0, fW, fH )];
	const NSAutoresizingMaskOptions armTopLeft = NSViewMaxXMargin | NSViewMaxYMargin;
	const NSAutoresizingMaskOptions armBottomRight = NSViewMinXMargin | NSViewMinYMargin;

	// == The toolbar.
	CGFloat fX = LSN_M;
	const CGFloat fToolY = LSN_M;
	const struct {
		const char *									pcText;
		NSInteger										iTag;
		CGFloat											fW;
		CGFloat											fGapAfter;
	} sTools[] = {
		{ CPortableStrings::m_pcCheatImport, LSN_CT_IMPORT, 80.0, 4.0 },
		{ CPortableStrings::m_pcCheatExportSelected, LSN_CT_EXPORT, 130.0, 16.0 },
		{ CPortableStrings::m_pcCheatAdd, LSN_CT_ADD, 70.0, 4.0 },
		{ CPortableStrings::m_pcCheatDelete, LSN_CT_DELETE, 76.0, 16.0 },
		{ CPortableStrings::m_pcCheatEdit, LSN_CT_EDIT, 70.0, 4.0 },
		{ CPortableStrings::m_pcCheatDuplicate, LSN_CT_DUPLICATE, 92.0, 16.0 },
	};
	for ( const auto & tThis : sTools ) {
		NSButton * pbButton = PushButton( pvContent, NSMakeRect( fX, fToolY, tThis.fW, LSN_BUTTON_H ), tThis.pcText, self, tThis.iTag, armTopLeft );
		switch ( tThis.iTag ) {
			case LSN_CT_EXPORT : { m_pbExport = pbButton; break; }
			case LSN_CT_DELETE : { m_pbDelete = pbButton; break; }
			case LSN_CT_EDIT : { m_pbEdit = pbButton; break; }
			case LSN_CT_DUPLICATE : { m_pbDuplicate = pbButton; break; }
			default : {}
		}
		fX += tThis.fW + tThis.fGapAfter;
	}
	const CGFloat fFieldW = std::floor( (fW - LSN_M - fX - 8.0) / 2.0 );
	m_psfFilter = [[NSSearchField alloc] initWithFrame:NSMakeRect( fX, fToolY + 1.0, fFieldW, 22.0 )];
	m_psfFilter.placeholderString = Ns( CPortableStrings::m_pcCheatFilter );
	m_psfFilter.sendsSearchStringImmediately = YES;
	m_psfFilter.delegate = self;
	m_psfFilter.autoresizingMask = NSViewWidthSizable | NSViewMaxYMargin;
	[pvContent addSubview:m_psfFilter];
	m_psfSearch = [[NSSearchField alloc] initWithFrame:NSMakeRect( fX + fFieldW + 8.0, fToolY + 1.0, fFieldW, 22.0 )];
	m_psfSearch.placeholderString = Ns( CPortableStrings::m_pcCheatSearch );
	m_psfSearch.sendsSearchStringImmediately = YES;
	m_psfSearch.delegate = self;
	m_psfSearch.autoresizingMask = NSViewWidthSizable | NSViewMinXMargin | NSViewMaxYMargin;
	[pvContent addSubview:m_psfSearch];

	// == The group.
	const CGFloat fGroupY = fToolY + LSN_BUTTON_H + LSN_M;
	const CGFloat fButtonsY = fH - LSN_M - LSN_BUTTON_H;
	const CGFloat fGroupBottom = fButtonsY - LSN_M;
	NSBox * pbGroup = [[NSBox alloc] initWithFrame:NSMakeRect( LSN_M, fGroupY, fW - LSN_M * 2.0, fGroupBottom - fGroupY )];
	pbGroup.title = Ns( CPortableStrings::m_pcCheatsManage );
	pbGroup.titlePosition = NSAtTop;
	pbGroup.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
	[pvContent addSubview:pbGroup];
	const CGFloat fInY = fGroupY + LSN_GROUP_TITLE;
	const CGFloat fInBottom = fGroupBottom - LSN_M;
	const CGFloat fInX = LSN_M * 2.0;
	const CGFloat fRightX = fW - LSN_M * 2.0 - fRightW;

	// The tree.
	NSScrollView * psvTree = [[NSScrollView alloc] initWithFrame:NSMakeRect( fInX, fInY, fRightX - LSN_M - fInX, fInBottom - fInY )];
	psvTree.hasVerticalScroller = YES;
	psvTree.hasHorizontalScroller = YES;
	psvTree.borderType = NSBezelBorder;
	psvTree.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
	m_povTree = [[NSOutlineView alloc] initWithFrame:psvTree.bounds];
	NSTableColumn * ptcCodes = [[NSTableColumn alloc] initWithIdentifier:@"0"];
	ptcCodes.title = Ns( CPortableStrings::m_pcCheatCodes );
	ptcCodes.width = (fRightX - LSN_M - fInX) * 0.72;
	ptcCodes.editable = NO;
	ptcCodes.resizingMask = NSTableColumnAutoresizingMask | NSTableColumnUserResizingMask;
	NSTableColumn * ptcHotkeys = [[NSTableColumn alloc] initWithIdentifier:@"1"];
	ptcHotkeys.title = Ns( CPortableStrings::m_pcCheatHotkeys );
	ptcHotkeys.width = (fRightX - LSN_M - fInX) * 0.24;
	ptcHotkeys.editable = NO;
	ptcHotkeys.resizingMask = NSTableColumnAutoresizingMask | NSTableColumnUserResizingMask;
	[m_povTree addTableColumn:ptcCodes];
	[m_povTree addTableColumn:ptcHotkeys];
	m_povTree.outlineTableColumn = ptcCodes;
	m_povTree.columnAutoresizingStyle = NSTableViewFirstColumnOnlyAutoresizingStyle;
	m_povTree.allowsMultipleSelection = YES;
	m_povTree.dataSource = self;
	m_povTree.delegate = self;
	m_povTree.target = self;
	m_povTree.doubleAction = @selector( doubleClick: );
	NSMenu * pmContext = [[NSMenu alloc] initWithTitle:@""];
	pmContext.autoenablesItems = NO;
	pmContext.delegate = self;
	const struct {
		const char *									pcText;
		NSInteger										iTag;
	} sItems[] = {
		{ CPortableStrings::m_pcCheatMenuAdd, LSN_CT_ADD },
		{ CPortableStrings::m_pcCheatMenuDelete, LSN_CT_DELETE },
		{ CPortableStrings::m_pcCheatMenuDuplicate, LSN_CT_DUPLICATE },
		{ CPortableStrings::m_pcCheatMenuEdit, LSN_CT_EDIT },
		{ nullptr, 0 },
		{ CPortableStrings::m_pcCheatMenuEnable, LSN_CT_ACTIVATE },
		{ CPortableStrings::m_pcCheatMenuEnableWithHotkey, LSN_CT_ACTIVATE_WITH_HOTKEY },
		{ CPortableStrings::m_pcCheatMenuClearHotkeys, LSN_CT_CLEAR_HOTKEYS },
		{ CPortableStrings::m_pcCheatMenuDisableAll, LSN_CT_DISABLE_ALL },
		{ nullptr, 0 },
		{ CPortableStrings::m_pcCheatMenuReveal, LSN_CT_REVEAL_ENABLED },
		{ CPortableStrings::m_pcCheatMenuSelect, LSN_CT_SELECT_ENABLED },
		{ nullptr, 0 },
		{ CPortableStrings::m_pcPatchExpandSelected, LSN_CT_EXPAND_SELECTED },
		{ CPortableStrings::m_pcPatchExpandAll, LSN_CT_EXPAND_ALL },
		{ CPortableStrings::m_pcPatchCollapseSelected, LSN_CT_COLLAPSE_SELECTED },
		{ CPortableStrings::m_pcPatchCollapseAll, LSN_CT_COLLAPSE_ALL },
	};
	for ( const auto & sThis : sItems ) {
		if ( !sThis.pcText ) {
			[pmContext addItem:[NSMenuItem separatorItem]];
			continue;
		}
		NSMenuItem * pmiItem = [pmContext addItemWithTitle:Ns( sThis.pcText ) action:@selector( control: ) keyEquivalent:@""];
		pmiItem.target = self;
		pmiItem.tag = sThis.iTag;
	}
	m_povTree.menu = pmContext;
	psvTree.documentView = m_povTree;
	[pvContent addSubview:psvTree];

	// The right side:  the codes and notes of the selection, and the Activate buttons.
	const CGFloat fCodesH = 96.0;
	NSScrollView * psvCodes = nil;
	m_ptvCodes = TextBox( pvContent, NSMakeRect( fRightX, fInY, fRightW, fCodesH ), false, true, &psvCodes );
	psvCodes.autoresizingMask = NSViewMinXMargin | NSViewMaxYMargin;
	const CGFloat fActivateY = fInBottom - LSN_BUTTON_H;
	const CGFloat fNotesY = fInY + fCodesH + 8.0;
	NSScrollView * psvNotes = nil;
	m_ptvNotes = TextBox( pvContent, NSMakeRect( fRightX, fNotesY, fRightW, fActivateY - 8.0 - fNotesY ), false, false, &psvNotes );
	psvNotes.autoresizingMask = NSViewMinXMargin | NSViewHeightSizable;
	const CGFloat fActivateW = (fRightW - 8.0) / 2.0;
	m_pbActivate = PushButton( pvContent, NSMakeRect( fRightX, fActivateY, fActivateW, LSN_BUTTON_H ), CPortableStrings::m_pcCheatActivate, self, LSN_CT_ACTIVATE, armBottomRight );
	m_pbActivateWithHotkey = PushButton( pvContent, NSMakeRect( fRightX + fActivateW + 8.0, fActivateY, fActivateW, LSN_BUTTON_H ),
		CPortableStrings::m_pcCheatActivateWithHotkey, self, LSN_CT_ACTIVATE_WITH_HOTKEY, armBottomRight );

	// == OK and Cancel.
	NSButton * pbOk = PushButton( pvContent, NSMakeRect( fW - LSN_M - 100.0 * 2.0 - LSN_M, fButtonsY, 100.0, LSN_BUTTON_H ), CPortableStrings::m_pcOk, self, LSN_CT_OK, armBottomRight );
	pbOk.keyEquivalent = @"\r";
	NSButton * pbCancel = PushButton( pvContent, NSMakeRect( fW - LSN_M - 100.0, fButtonsY, 100.0, LSN_BUTTON_H ), CPortableStrings::m_pcCancel, self, LSN_CT_CANCEL, armBottomRight );
	pbCancel.keyEquivalent = @"\033";

	m_cmModel.Init( _pcmManager );
	m_psfFilter.stringValue = Ns( m_cmModel.Filter() );
	m_psfSearch.stringValue = Ns( m_cmModel.Search() );

	m_pwWindow = MakeWindow( CPortableStrings::m_pcCheatsTitle, NSMakeSize( fW, fH ), pvContent, true );
	m_pwWindow.contentMinSize = NSMakeSize( 760.0, 420.0 );
	m_pwWindow.delegate = self;
	[self reload];
	[m_pwWindow makeFirstResponder:m_povTree];
	[NSApp runModalForWindow:m_pwWindow];
	[m_pwWindow orderOut:nil];
}

/**
 * Rebuilds the tree from the model, restoring the expanded and selected rows, and scrolls to the first selected row if requested.
 *
 * \param _bScroll If YES, the first selected row is scrolled into view.
 */
- ( void )												reloadAndScroll:( BOOL )_bScroll {
	m_bSyncing = YES;
	const auto & vRows = m_cmModel.Rows();
	[m_paItems removeAllObjects];
	for ( size_t I = 0; I < vRows.size(); ++I ) { [m_paItems addObject:[NSNumber numberWithInteger:NSInteger( I )]]; }
	[m_povTree reloadData];
	for ( size_t I = 0; I < vRows.size(); ++I ) {
		if ( !vRows[I].bGame ) { continue; }
		if ( vRows[I].bExpanded ) { [m_povTree expandItem:m_paItems[I]]; }
		else { [m_povTree collapseItem:m_paItems[I]]; }
	}
	NSMutableIndexSet * pisRows = [NSMutableIndexSet indexSet];
	for ( size_t I = 0; I < vRows.size(); ++I ) {
		if ( !vRows[I].bSelected ) { continue; }
		const NSInteger iRow = [m_povTree rowForItem:m_paItems[I]];
		if ( iRow >= 0 ) { [pisRows addIndex:NSUInteger( iRow )]; }
	}
	[m_povTree selectRowIndexes:pisRows byExtendingSelection:NO];
	if ( _bScroll && pisRows.count ) { [m_povTree scrollRowToVisible:NSInteger( pisRows.firstIndex )]; }
	m_bSyncing = NO;
	[self syncSelection];
}

/**
 * Rebuilds the tree from the model, restoring the expanded and selected rows.
 */
- ( void )												reload {
	[self reloadAndScroll:NO];
}

/**
 * Passes the selection of the tree to the model and updates the rest of the dialog.
 */
- ( void )												syncSelection {
	std::vector<int> vSelected;
	NSIndexSet * pisRows = m_povTree.selectedRowIndexes;
	for ( NSUInteger I = pisRows.firstIndex; I != NSNotFound; I = [pisRows indexGreaterThanIndex:I] ) {
		id iItem = [m_povTree itemAtRow:NSInteger( I )];
		if ( iItem ) { vSelected.push_back( int( ((NSNumber *)iItem).integerValue ) ); }
	}
	m_cmModel.SetSelectedRows( vSelected );
	[self refresh];
}

/**
 * Updates the codes, notes, and buttons from the model, and redraws the tree (whose texts may have changed).
 */
- ( void )												refresh {
	using namespace lsn;
	m_ptvCodes.string = Ns( m_cmModel.CodesText() );
	m_ptvNotes.string = Ns( m_cmModel.NotesText() );
	const auto vSelected = m_cmModel.SelectedCheats();
	m_pbExport.enabled = m_cmModel.CanExport();
	m_pbDelete.enabled = m_cmModel.CanDelete();
	m_pbDuplicate.enabled = m_cmModel.CanDuplicate();
	m_pbEdit.enabled = m_cmModel.CanEdit();
	m_pbActivate.enabled = !vSelected.empty();
	SetTitle( m_pbActivate, m_cmModel.AllSelectedEnabled() ? CPortableStrings::m_pcCheatDeactivate : CPortableStrings::m_pcCheatActivate );
	m_pbActivateWithHotkey.enabled = vSelected.size() == 1;
	[m_povTree setNeedsDisplay:YES];
}

/**
 * Gets the number of children of a row.
 *
 * \param _povView The outline view.
 * \param _iItem The row, or nil for the root.
 * \return Returns the number of children.
 */
- ( NSInteger )											outlineView:( NSOutlineView * )_povView numberOfChildrenOfItem:( id )_iItem {
	if ( !_iItem ) { return NSInteger( m_cmModel.Roots().size() ); }
	return NSInteger( m_cmModel.Rows()[size_t( ((NSNumber *)_iItem).integerValue )].vChildren.size() );
}

/**
 * Gets a child of a row.
 *
 * \param _povView The outline view.
 * \param _iIndex The index of the child.
 * \param _iItem The row, or nil for the root.
 * \return Returns the child.
 */
- ( id )												outlineView:( NSOutlineView * )_povView child:( NSInteger )_iIndex ofItem:( id )_iItem {
	if ( !_iItem ) { return m_paItems[NSUInteger( m_cmModel.Roots()[size_t( _iIndex )] )]; }
	const auto & rThis = m_cmModel.Rows()[size_t( ((NSNumber *)_iItem).integerValue )];
	return m_paItems[NSUInteger( rThis.vChildren[size_t( _iIndex )] )];
}

/**
 * Determines whether a row has children.
 *
 * \param _povView The outline view.
 * \param _iItem The row.
 * \return Returns YES if the row can be expanded.
 */
- ( BOOL )												outlineView:( NSOutlineView * )_povView isItemExpandable:( id )_iItem {
	return m_cmModel.Rows()[size_t( ((NSNumber *)_iItem).integerValue )].vChildren.size() != 0;
}

/**
 * Gets the text of a cell.
 *
 * \param _povView The outline view.
 * \param _ptcColumn The column.
 * \param _iItem The row.
 * \return Returns the text of the cheat or game, or the hotkeys of the cheat.
 */
- ( id )												outlineView:( NSOutlineView * )_povView objectValueForTableColumn:( NSTableColumn * )_ptcColumn byItem:( id )_iItem {
	const auto & rThis = m_cmModel.Rows()[size_t( ((NSNumber *)_iItem).integerValue )];
	return Ns( [_ptcColumn.identifier isEqualToString:@"0"] ? rThis.sText : rThis.sHotkeys );
}

/**
 * Colors the cells of custom cheats (as on Windows).
 *
 * \param _povView The outline view.
 * \param _iCell The cell.
 * \param _ptcColumn The column.
 * \param _iItem The row.
 */
- ( void )												outlineView:( NSOutlineView * )_povView willDisplayCell:( id )_iCell forTableColumn:( NSTableColumn * )_ptcColumn item:( id )_iItem {
	const auto & rThis = m_cmModel.Rows()[size_t( ((NSNumber *)_iItem).integerValue )];
	if ( [_iCell isKindOfClass:[NSTextFieldCell class]] ) {
		NSTextFieldCell * ptfcCell = (NSTextFieldCell *)_iCell;
		ptfcCell.drawsBackground = rThis.bCustom;
		ptfcCell.backgroundColor = [NSColor colorWithSRGBRed:0xB4 / 255.0 green:0xC8 / 255.0 blue:0xFF / 255.0 alpha:0x5F / 255.0];
	}
}

/**
 * Passes the selection to the model.
 *
 * \param _nNotification The notification.
 */
- ( void )												outlineViewSelectionDidChange:( NSNotification * )_nNotification {
	if ( m_bSyncing ) { return; }
	[self syncSelection];
}

/**
 * Passes the expanded row to the model.
 *
 * \param _nNotification The notification.
 */
- ( void )												outlineViewItemDidExpand:( NSNotification * )_nNotification {
	if ( m_bSyncing ) { return; }
	id iItem = _nNotification.userInfo[@"NSObject"];
	if ( iItem ) { m_cmModel.SetExpanded( int( ((NSNumber *)iItem).integerValue ), true ); }
}

/**
 * Passes the collapsed row to the model.
 *
 * \param _nNotification The notification.
 */
- ( void )												outlineViewItemDidCollapse:( NSNotification * )_nNotification {
	if ( m_bSyncing ) { return; }
	id iItem = _nNotification.userInfo[@"NSObject"];
	if ( iItem ) { m_cmModel.SetExpanded( int( ((NSNumber *)iItem).integerValue ), false ); }
}

/**
 * Applies the Filter and Search fields as they are typed.
 *
 * \param _nNotification The notification.
 */
- ( void )												controlTextDidChange:( NSNotification * )_nNotification {
	if ( _nNotification.object == m_psfFilter ) {
		m_cmModel.SetFilter( Str( m_psfFilter.stringValue ) );
		[self reload];
		if ( m_povTree.numberOfRows ) { [m_povTree scrollRowToVisible:0]; }
	}
	else if ( _nNotification.object == m_psfSearch ) {
		m_cmModel.SetSearch( Str( m_psfSearch.stringValue ) );
		[self reload];
		if ( m_povTree.numberOfRows ) { [m_povTree scrollRowToVisible:0]; }
	}
}

/**
 * Determines whether any selected (or any, if _bSelectedOnly is NO) game row is expanded or collapsed.
 *
 * \param _bSelectedOnly If YES, only selected game rows are checked.
 * \param _bExpanded If YES, looks for an expanded game row, otherwise for a collapsed one.
 * \return Returns YES if such a game row exists.
 */
- ( BOOL )												anyGame:( BOOL )_bSelectedOnly expanded:( BOOL )_bExpanded {
	const auto & vRows = m_cmModel.Rows();
	for ( size_t I = 0; I < vRows.size(); ++I ) {
		if ( !vRows[I].bGame || vRows[I].vChildren.empty() ) { continue; }
		if ( _bSelectedOnly && !vRows[I].bSelected ) { continue; }
		if ( bool( [m_povTree isItemExpanded:m_paItems[I]] ) == bool( _bExpanded ) ) { return YES; }
	}
	return NO;
}

/**
 * Enables the items of the context menu that apply.
 *
 * \param _pmMenu The context menu.
 */
- ( void )												menuNeedsUpdate:( NSMenu * )_pmMenu {
	using namespace lsn;
	// A right-click on a row that is not selected selects it (as on Windows).
	const NSInteger iClicked = m_povTree.clickedRow;
	if ( iClicked >= 0 && ![m_povTree isRowSelected:iClicked] ) {
		[m_povTree selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger( iClicked )] byExtendingSelection:NO];
	}
	const auto vSelected = m_cmModel.SelectedCheats();
	const bool bSelected = !vSelected.empty();
	const bool bHasItems = !m_cmModel.Rows().empty();
	for ( NSMenuItem * pmiItem in _pmMenu.itemArray ) {
		switch ( pmiItem.tag ) {
			case LSN_CT_ADD : { pmiItem.enabled = YES; break; }
			case LSN_CT_DELETE : { pmiItem.enabled = bSelected && m_cmModel.AllSelectedCustom(); break; }
			case LSN_CT_DUPLICATE : { pmiItem.enabled = m_cmModel.CanDuplicate(); break; }
			case LSN_CT_EDIT : { pmiItem.enabled = m_cmModel.CanEdit(); break; }
			case LSN_CT_ACTIVATE : {
				pmiItem.enabled = bSelected;
				pmiItem.title = Ns( m_cmModel.AllSelectedEnabled() ? CPortableStrings::m_pcCheatMenuDisable : CPortableStrings::m_pcCheatMenuEnable );
				break;
			}
			case LSN_CT_ACTIVATE_WITH_HOTKEY : { pmiItem.enabled = vSelected.size() == 1; break; }
			case LSN_CT_CLEAR_HOTKEYS : { pmiItem.enabled = bSelected && m_cmModel.AnySelectedHasHotkey(); break; }
			case LSN_CT_DISABLE_ALL : { pmiItem.enabled = m_cmModel.AnyEnabled(); break; }
			case LSN_CT_REVEAL_ENABLED : {}						LSN_FALLTHROUGH
			case LSN_CT_SELECT_ENABLED : { pmiItem.enabled = bHasItems; break; }
			case LSN_CT_EXPAND_SELECTED : { pmiItem.enabled = [self anyGame:YES expanded:NO]; break; }
			case LSN_CT_EXPAND_ALL : { pmiItem.enabled = [self anyGame:NO expanded:NO]; break; }
			case LSN_CT_COLLAPSE_SELECTED : { pmiItem.enabled = [self anyGame:YES expanded:YES]; break; }
			case LSN_CT_COLLAPSE_ALL : { pmiItem.enabled = [self anyGame:NO expanded:YES]; break; }
			default : {}
		}
	}
}

/**
 * Activates (or deactivates) a cheat when its row is double-clicked, and expands or collapses a game.
 *
 * \param _pSender The outline view.
 */
- ( void )												doubleClick:( id )_pSender {
	const NSInteger iRow = m_povTree.clickedRow;
	if ( iRow < 0 ) { return; }
	id iItem = [m_povTree itemAtRow:iRow];
	if ( !iItem ) { return; }
	if ( [m_povTree isExpandable:iItem] ) {
		if ( [m_povTree isItemExpanded:iItem] ) { [m_povTree collapseItem:iItem]; }
		else { [m_povTree expandItem:iItem]; }
		return;
	}
	[self activate];
}

/**
 * Enables the selected cheats, or disables them if they are all enabled, and reports the cheats that could not be enabled.
 */
- ( void )												activate {
	const std::string sConflicts = m_cmModel.Activate();
	[self refresh];
	if ( sConflicts.size() ) { ShowMessage( lsn::CPortableStrings::m_pcError, sConflicts, true ); }
}

/**
 * Shows the Add/Edit/Duplicate Cheat or Activate With Hotkey dialog for the selection and stores the result.
 *
 * \param _iTag LSN_CT_ADD, LSN_CT_EDIT, LSN_CT_DUPLICATE, or LSN_CT_ACTIVATE_WITH_HOTKEY.
 */
- ( void )												editCheat:( NSInteger )_iTag {
	using namespace lsn;
	CCheatManager * pcmManager = m_cmModel.Manager();
	if ( !pcmManager ) { return; }
	try {
		CCheatEditModel cemModel;
		uint32_t ui32Idx = LSN_CHEAT_MAN_INVALID_IDX;
		if ( _iTag == LSN_CT_ADD ) {
			cemModel.ceEntry.u16sFile = m_cmModel.GameForNewCheat();
			cemModel.sTitle = CPortableStrings::m_pcCheatAddCheat;
		}
		else {
			const auto vSelected = m_cmModel.SelectedCheats();
			if ( vSelected.size() != 1 ) { return; }
			ui32Idx = vSelected[0];
			const bool bCustom = CCheatManager::IsCustom( ui32Idx );
			// Built-in cheats can only be duplicated (or given hotkeys).
			if ( _iTag == LSN_CT_EDIT && !bCustom ) { return; }
			// Editing and duplicating keep the cheat's game (ceEntry.u16sFile).
			cemModel.ceEntry = pcmManager->CheatByIdx( ui32Idx );
			pcmManager->GetActiveCheat( ui32Idx, cemModel.acActive );
			switch ( _iTag ) {
				case LSN_CT_EDIT : { cemModel.sTitle = CPortableStrings::m_pcCheatEditCheat; break; }
				case LSN_CT_DUPLICATE : { cemModel.sTitle = CPortableStrings::m_pcCheatDuplicateCheat; break; }
				default : {
					cemModel.sTitle = CPortableStrings::m_pcCheatActivateWithHotkey;
					cemModel.acActive.bEnabled = true;
					cemModel.bReadOnlyContent = !bCustom;
				}
			}
		}

		LSNCheatEditDialog * pcedDialog = [[LSNCheatEditDialog alloc] init];
		if ( ![pcedDialog runWithModel:&cemModel] ) { return; }

		bool bNew = false;
		switch ( _iTag ) {
			case LSN_CT_ADD : {}								LSN_FALLTHROUGH
			case LSN_CT_DUPLICATE : {
				ui32Idx = pcmManager->AddCustomCheat( cemModel.ceEntry, &cemModel.acActive );
				if ( ui32Idx == LSN_CHEAT_MAN_INVALID_IDX ) {
					ShowMessage( CPortableStrings::m_pcError, CPortableStrings::m_pcOutOfMemory, true );
					return;
				}
				bNew = true;
				break;
			}
			case LSN_CT_EDIT : {
				if ( !pcmManager->UpdateCustomCheat( ui32Idx, cemModel.ceEntry, &cemModel.acActive ) ) {
					ShowMessage( CPortableStrings::m_pcError, CPortableStrings::m_pcOutOfMemory, true );
					return;
				}
				break;
			}
			default : {
				cemModel.acActive.ui32Idx = ui32Idx;
				if ( CCheatManager::IsCustom( ui32Idx ) ) {
					if ( !pcmManager->UpdateCustomCheat( ui32Idx, cemModel.ceEntry, &cemModel.acActive ) ) {
						ShowMessage( CPortableStrings::m_pcError, CPortableStrings::m_pcOutOfMemory, true );
						return;
					}
				}
				else {
					pcmManager->SetActiveCheat( cemModel.acActive );
				}
			}
		}
		pcmManager->CheatsChanged();
		if ( bNew ) {
			// A new item:  rebuild (keeping the view) and select it.
			m_cmModel.Rebuild();
			m_cmModel.SelectCheat( ui32Idx );
			[self reloadAndScroll:YES];
		}
		else {
			// The same item with new texts:  the view does not change.
			m_cmModel.Refresh();
			[self refresh];
		}
		if ( cemModel.acActive.bEnabled && !pcmManager->IsEnabled( ui32Idx ) ) {
			const std::string sConflicts = m_cmModel.ConflictText( { ui32Idx } );
			if ( sConflicts.size() ) { ShowMessage( CPortableStrings::m_pcError, sConflicts, true ); }
		}
	}
	catch ( ... ) {
		ShowMessage( CPortableStrings::m_pcError, CPortableStrings::m_pcOutOfMemory, true );
	}
}

/**
 * Imports Mesen .JSON cheat files chosen by the user.
 */
- ( void )												importCheats {
	using namespace lsn;
	NSOpenPanel * popPanel = [NSOpenPanel openPanel];
	popPanel.title = Ns( CPortableStrings::m_pcCheatImportTitle );
	popPanel.allowedFileTypes = @[ @"json", @"JSON" ];
	popPanel.allowsMultipleSelection = YES;
	const std::string sFolder = m_cmModel.ImportFolder();
	if ( sFolder.size() ) { popPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder )]; }
	if ( [popPanel runModal] != NSModalResponseOK || !popPanel.URLs.count ) { return; }
	std::vector<std::string> vFiles;
	for ( NSURL * puUrl in popPanel.URLs ) {
		if ( puUrl.path ) { vFiles.push_back( Str( puUrl.path ) ); }
	}
	bool bWarning = false;
	const std::string sReport = m_cmModel.Import( vFiles, bWarning );
	[self reload];
	if ( sReport.size() ) { ShowMessage( CPortableStrings::m_pcCheatImportTitle, sReport, bWarning ); }
}

/**
 * Exports the selected cheats to Mesen .JSON files (one per game) in a folder chosen by the user.
 */
- ( void )												exportCheats {
	using namespace lsn;
	const auto vFiles = m_cmModel.ExportFiles();
	if ( vFiles.empty() ) { return; }
	NSOpenPanel * popPanel = [NSOpenPanel openPanel];
	popPanel.title = Ns( CPortableStrings::m_pcCheatExportSelected );
	popPanel.message = Ns( CPortableStrings::m_pcCheatExportFolder );
	popPanel.canChooseDirectories = YES;
	popPanel.canChooseFiles = NO;
	popPanel.canCreateDirectories = YES;
	popPanel.prompt = Ns( CPortableStrings::m_pcOk );
	const std::string sStart = m_cmModel.ExportFolder();
	if ( sStart.size() ) { popPanel.directoryURL = [NSURL fileURLWithPath:Ns( sStart )]; }
	if ( [popPanel runModal] != NSModalResponseOK || !popPanel.URL.path ) { return; }
	const std::string sFolder = Str( popPanel.URL.path );
	m_cmModel.SetExportFolder( sFolder );

	// Ask before replacing files.
	const std::string sExisting = CCheatsModel::ExistingFiles( vFiles, sFolder );
	if ( sExisting.size() ) {
		std::string sQuestion;
		try {
			const std::string sFormat = Localized( CPortableStrings::m_pcCheatExportOverwrite );
			sQuestion = std::vformat( std::string_view( sFormat ), std::make_format_args( sExisting ) );
		}
		catch ( ... ) { sQuestion = sExisting; }
		if ( !AskYesNo( CPortableStrings::m_pcCheatExportSelected, sQuestion ) ) { return; }
	}
	bool bWarning = false;
	const std::string sReport = m_cmModel.Export( vFiles, sFolder, bWarning );
	ShowMessage( CPortableStrings::m_pcCheatExportSelected, sReport, bWarning );
}

/**
 * Handles the buttons of the dialog and the items of the context menu.
 *
 * \param _pSender The button or menu item.
 */
- ( void )												control:( id )_pSender {
	using namespace lsn;
	const NSInteger iTag = [_pSender tag];
	switch ( iTag ) {
		case LSN_CT_IMPORT : { [self importCheats]; break; }
		case LSN_CT_EXPORT : { [self exportCheats]; break; }
		case LSN_CT_ADD : {}									LSN_FALLTHROUGH
		case LSN_CT_EDIT : {}									LSN_FALLTHROUGH
		case LSN_CT_DUPLICATE : {}								LSN_FALLTHROUGH
		case LSN_CT_ACTIVATE_WITH_HOTKEY : { [self editCheat:iTag]; break; }
		case LSN_CT_DELETE : {
			if ( !m_cmModel.CanDelete() ) { break; }
			if ( !AskYesNo( CPortableStrings::m_pcCheatDeleteCheat, Localized( CPortableStrings::m_pcCheatDeleteConfirm ) ) ) { break; }
			m_cmModel.DeleteSelected();
			[self reload];
			break;
		}
		case LSN_CT_ACTIVATE : { [self activate]; break; }
		case LSN_CT_CLEAR_HOTKEYS : {
			if ( m_cmModel.ClearHotkeys() ) { [self refresh]; }
			break;
		}
		case LSN_CT_DISABLE_ALL : {
			if ( m_cmModel.DisableAll() ) { [self refresh]; }
			break;
		}
		case LSN_CT_REVEAL_ENABLED : {
			m_cmModel.RevealEnabled( false );
			[self reload];
			break;
		}
		case LSN_CT_SELECT_ENABLED : {
			m_cmModel.RevealEnabled( true );
			[self reloadAndScroll:YES];
			break;
		}
		case LSN_CT_EXPAND_SELECTED : {}						LSN_FALLTHROUGH
		case LSN_CT_EXPAND_ALL : {}								LSN_FALLTHROUGH
		case LSN_CT_COLLAPSE_SELECTED : {}						LSN_FALLTHROUGH
		case LSN_CT_COLLAPSE_ALL : {
			const bool bExpand = iTag == LSN_CT_EXPAND_SELECTED || iTag == LSN_CT_EXPAND_ALL;
			const bool bSelectedOnly = iTag == LSN_CT_EXPAND_SELECTED || iTag == LSN_CT_COLLAPSE_SELECTED;
			const auto & vRows = m_cmModel.Rows();
			for ( size_t I = 0; I < vRows.size(); ++I ) {
				if ( !vRows[I].bGame || (bSelectedOnly && !vRows[I].bSelected) ) { continue; }
				// The notifications update the model.
				if ( bExpand ) { [m_povTree expandItem:m_paItems[I]]; }
				else { [m_povTree collapseItem:m_paItems[I]]; }
			}
			break;
		}
		case LSN_CT_OK : {}										LSN_FALLTHROUGH
		case LSN_CT_CANCEL : {
			[NSApp stopModalWithCode:(iTag == LSN_CT_OK) ? NSModalResponseOK : NSModalResponseCancel];
			break;
		}
		default : {}
	}
}

/**
 * Closes the dialog.
 *
 * \param _pwSender The window.
 * \return Returns NO (the modal loop closes the window).
 */
- ( BOOL )												windowShouldClose:( NSWindow * )_pwSender {
	[NSApp stopModalWithCode:NSModalResponseCancel];
	return NO;
}

@end

namespace lsn {

	/**
	 * Shows the Cheats dialog (modal).
	 *
	 * \param _cmManager The cheat manager.
	 */
	void CMacCheatsDialog::Show( CCheatManager &_cmManager ) {
		LSNCheatsDialog * pcdDialog = [[LSNCheatsDialog alloc] init];
		[pcdDialog runWithManager:&_cmManager];
	}

	/**
	 * After a ROM is loaded, asks whether to keep the cheats that are still enabled for the previous ROM (as on Windows).
	 *
	 * \param _cmManager The cheat manager.
	 */
	void CMacCheatsDialog::ResolveCheatsFromOtherRom( CCheatManager &_cmManager ) {
		size_t sOthers = _cmManager.CountEnabledForOtherRoms();
		if ( !sOthers ) { return; }
		try {
			const std::string sFormat = Localized( CPortableStrings::m_pcCheatOtherRom );
			const std::string sQuestion = std::vformat( std::string_view( sFormat ), std::make_format_args( sOthers ) );
			const bool bKeep = AskYesNo( CPortableStrings::m_pcCheatOtherRomTitle, sQuestion );
			std::vector<uint32_t> vConflicts;
			_cmManager.ResolveOtherRomCheats( bKeep, vConflicts );
			_cmManager.CheatsChanged();
			if ( vConflicts.size() ) {
				size_t sConflicts = vConflicts.size();
				const std::string sConflictFormat = Localized( CPortableStrings::m_pcCheatOtherRomConflicts );
				ShowMessage( CPortableStrings::m_pcCheatOtherRomTitle, std::vformat( std::string_view( sConflictFormat ), std::make_format_args( sConflicts ) ), true );
			}
		}
		catch ( ... ) {
			// Without memory for the question, the safe choice is to not apply cheats meant for another game.
			std::vector<uint32_t> vConflicts;
			_cmManager.ResolveOtherRomCheats( false, vConflicts );
			_cmManager.CheatsChanged();
		}
	}

	/**
	 * Converts macOS modifier flags (NSEventModifierFlags) to the modifiers of a cheat hotkey.
	 *
	 * \param _ui64Flags The modifier flags of the event.
	 * \return Returns the CCheatManager::LSN_KEY_MODIFIERS held.
	 */
	uint8_t CMacCheatsDialog::Modifiers( uint64_t _ui64Flags ) {
		uint8_t ui8Ret = 0;
		if ( _ui64Flags & NSEventModifierFlagShift ) { ui8Ret |= CCheatManager::LSN_KM_SHIFT; }
		if ( _ui64Flags & NSEventModifierFlagControl ) { ui8Ret |= CCheatManager::LSN_KM_CONTROL; }
		if ( _ui64Flags & NSEventModifierFlagOption ) { ui8Ret |= CCheatManager::LSN_KM_ALT; }
		if ( _ui64Flags & NSEventModifierFlagCommand ) { ui8Ret |= CCheatManager::LSN_KM_SUPER; }
		return ui8Ret;
	}

}

#endif
