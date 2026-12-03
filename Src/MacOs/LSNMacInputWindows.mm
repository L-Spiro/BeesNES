#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

#include "LSNMacInputWindows.h"
#include "LSNMacUi.h"
#include "../Portable/LSNPortableInputLayouts.h"
#include "../Portable/LSNPortableInputModels.h"
#include "../Portable/LSNPortableStrings.h"

#include <algorithm>
#include <array>
#include <format>
#include <string>
#include <vector>

using namespace lsn::macui;

namespace {

	/**
	 * Asks a question with a modal alert.
	 *
	 * \param _sText The UTF-8 question.
	 * \param _vButtons The UTF-8 titles of the buttons.
	 * \return Returns the response of the alert (NSAlertFirstButtonReturn for the first button, and so on).
	 */
	NSModalResponse											Ask( NSWindow *, const std::string &_sText, const std::vector<std::string> &_vButtons ) {
		NSAlert * paAlert = [[NSAlert alloc] init];
		paAlert.messageText = Ns( lsn::CPortableStrings::m_pcTcTitle );
		paAlert.informativeText = Ns( _sText );
		for ( const auto & sThis : _vButtons ) { [paAlert addButtonWithTitle:Ns( sThis )]; }
		return [paAlert runModal];
	}

}

/**
 * Class LSNInputFlippedView
 * \brief A view with a top-left origin, like the layouts.
 *
 * Description: A view with a top-left origin, like the layouts.
 */
@interface LSNInputFlippedView : NSView
@end

@implementation LSNInputFlippedView
/**
 * Makes the view use a top-left origin, like the layouts.
 *
 * \return Returns YES.
 */
- ( BOOL )												isFlipped { return YES; }
@end

/**
 * Class LSNTurboDialog
 * \brief The Turbo Configuration window.
 *
 * Description: The Turbo Configuration window.
 */
@interface LSNTurboDialog : NSObject <NSWindowDelegate, NSTextFieldDelegate, NSTableViewDataSource, NSTableViewDelegate> {
	lsn::CTurboConfigModel								m_tcmModel;		/**< The model of the window. */
	NSWindow *											m_pwWindow;		/**< The window. */
	NSTableView *										m_ptvList;		/**< The list of patterns. */
	NSButton *											m_pbDelete;		/**< The Delete button. */
	NSTextField *										m_ptfName;		/**< The Name field. */
	NSTextField *										m_ptfStates;	/**< The States field. */
	NSTextField *										m_ptfLength;	/**< The Length field. */
	NSTextField *										m_ptfFps;		/**< The FPS field. */
	NSTextField *										m_ptfInfo;		/**< The information text. */
	NSButton *											m_pbLoop;		/**< The Loop radio button. */
	NSButton *											m_pbOnce;		/**< The Once radio button. */
	NSButton *											m_pbRestart;	/**< The Restart radio button. */
	NSButton *											m_pbHold;		/**< The Hold radio button. */
	NSButton *											m_pbGlobal;		/**< The Global check box. */
	NSMutableArray<NSButton *> *						m_paChecks;		/**< The step check boxes. */
	NSMutableArray<NSTextField *> *						m_paIndices;	/**< The step numbers. */
	std::vector<std::string>							m_vItems;		/**< The items of the list of patterns. */
	BOOL												m_bUpdating;	/**< Set while the controls are updated from the model. */
}
/**
 * Shows the Turbo Patterns dialog (modal).
 *
 * \param _ptpPatterns The turbo patterns.
 * \param _u16Select The name of the pattern to show first.
 */
- ( void )												runWithPatterns:( lsn::CTurboPatterns * )_ptpPatterns select:( const std::u16string & )_u16Select;
@end

@implementation LSNTurboDialog

/**
 * Shows the Turbo Patterns dialog (modal).
 *
 * \param _ptpPatterns The turbo patterns.
 * \param _u16Select The name of the pattern to show first.
 */
- ( void )												runWithPatterns:( lsn::CTurboPatterns * )_ptpPatterns select:( const std::u16string & )_u16Select {
	using namespace lsn;
	m_tcmModel.fError = []( const std::string &_sText ) {
		NSAlert * paAlert = [[NSAlert alloc] init];
		paAlert.alertStyle = NSAlertStyleWarning;
		paAlert.messageText = Ns( CPortableStrings::m_pcError );
		paAlert.informativeText = Ns( _sText );
		[paAlert runModal];
	};
	m_tcmModel.fAskYesNo = []( const std::string &_sText ) {
		return Ask( nil, _sText, { CPortableStrings::m_pcYes, CPortableStrings::m_pcNo } ) == NSAlertFirstButtonReturn;
	};
	m_tcmModel.fAskYesNoCancel = []( const std::string &_sText ) {
		const NSModalResponse mrRet = Ask( nil, _sText, { CPortableStrings::m_pcYes, CPortableStrings::m_pcNo, CPortableStrings::m_pcCancel } );
		if ( mrRet == NSAlertFirstButtonReturn ) { return CTurboConfigModel::LSN_A_YES; }
		if ( mrRet == NSAlertSecondButtonReturn ) { return CTurboConfigModel::LSN_A_NO; }
		return CTurboConfigModel::LSN_A_CANCEL;
	};
	m_tcmModel.Init( _ptpPatterns, _u16Select );

	const auto twLayout = CPortableInputLayouts::TurboWindow();
	LSNInputFlippedView * pvContent = [[LSNInputFlippedView alloc] initWithFrame:NSMakeRect( 0, 0, twLayout.iW, twLayout.iH )];
	SEL sAction = @selector( control: );
	Group( pvContent, twLayout.rPresetsGroup, CPortableStrings::m_pcTcPresets );
	NSScrollView * psvScroll = [[NSScrollView alloc] initWithFrame:R( twLayout.rList )];
	psvScroll.hasVerticalScroller = YES;
	psvScroll.borderType = NSBezelBorder;
	m_ptvList = [[NSTableView alloc] initWithFrame:psvScroll.bounds];
	NSTableColumn * ptcColumn = [[NSTableColumn alloc] initWithIdentifier:@"0"];
	ptcColumn.width = twLayout.rList.iW - 20;
	ptcColumn.editable = NO;
	[m_ptvList addTableColumn:ptcColumn];
	m_ptvList.headerView = nil;
	m_ptvList.dataSource = self;
	m_ptvList.delegate = self;
	m_ptvList.toolTip = Ns( CPortableStrings::m_pcTtTcPresets );
	psvScroll.documentView = m_ptvList;
	[pvContent addSubview:psvScroll];
	Button( pvContent, twLayout.rNew, CPortableStrings::m_pcTcNew, self, sAction, 1 ).toolTip = Ns( CPortableStrings::m_pcTtTcNew );
	Button( pvContent, twLayout.rDuplicate, CPortableStrings::m_pcTcDuplicate, self, sAction, 2 ).toolTip = Ns( CPortableStrings::m_pcTtTcDuplicate );
	m_pbDelete = Button( pvContent, twLayout.rDelete, CPortableStrings::m_pcTcDelete, self, sAction, 3 );
	m_pbDelete.toolTip = Ns( CPortableStrings::m_pcTtTcDelete );

	Group( pvContent, twLayout.rPatternGroup, CPortableStrings::m_pcTcPattern );
	Label( pvContent, twLayout.rNameLabel, CPortableStrings::m_pcTcName );
	m_ptfName = Edit( pvContent, twLayout.rName, self, 10 );
	m_ptfName.toolTip = Ns( CPortableStrings::m_pcTtTcName );
	Label( pvContent, twLayout.rStatesLabel, CPortableStrings::m_pcTcStates );
	m_ptfStates = Edit( pvContent, twLayout.rStates, self, 11 );
	m_ptfStates.toolTip = Ns( CPortableStrings::m_pcTtTcStates );
	Label( pvContent, twLayout.rLengthLabel, CPortableStrings::m_pcTcLength );
	m_ptfLength = Edit( pvContent, twLayout.rLength, self, 12 );
	m_ptfLength.toolTip = Ns( CPortableStrings::m_pcTtTcLength );
	m_paChecks = [NSMutableArray array];
	m_paIndices = [NSMutableArray array];
	for ( int I = 0; I < 64; ++I ) {
		NSTextField * ptfIndex = Label( pvContent, twLayout.rIndex[I], std::to_string( I ) );
		ptfIndex.alignment = NSTextAlignmentCenter;
		ptfIndex.font = [NSFont systemFontOfSize:9.0];
		[m_paIndices addObject:ptfIndex];
		NSButton * pbCheck = Check( pvContent, twLayout.rCheck[I], "", self, sAction, 100 + I );
		pbCheck.toolTip = Ns( CPortableStrings::m_pcTtTcCheck );
		[m_paChecks addObject:pbCheck];
	}
	Button( pvContent, twLayout.rAllOff, CPortableStrings::m_pcTcAllOff, self, sAction, 4 ).toolTip = Ns( CPortableStrings::m_pcTtTcAllOff );
	Button( pvContent, twLayout.rAllOn, CPortableStrings::m_pcTcAllOn, self, sAction, 5 ).toolTip = Ns( CPortableStrings::m_pcTtTcAllOn );
	Button( pvContent, twLayout.rAlternate, CPortableStrings::m_pcTcAlternate, self, sAction, 6 ).toolTip = Ns( CPortableStrings::m_pcTtTcAlternate );

	Group( pvContent, twLayout.rPlaybackGroup, CPortableStrings::m_pcTcPlayback );
	m_pbLoop = Radio( pvContent, twLayout.rLoop, CPortableStrings::m_pcTcLoop, self, @selector( radio: ), 20 );
	m_pbLoop.toolTip = Ns( CPortableStrings::m_pcTtTcLoop );
	m_pbRestart = Check( pvContent, twLayout.rRestart, CPortableStrings::m_pcTcRestart, self, sAction, 21 );
	m_pbRestart.toolTip = Ns( CPortableStrings::m_pcTtTcRestart );
	m_pbOnce = Radio( pvContent, twLayout.rOnce, CPortableStrings::m_pcTcOnce, self, @selector( radio: ), 22 );
	m_pbOnce.toolTip = Ns( CPortableStrings::m_pcTtTcOnce );
	m_pbHold = Check( pvContent, twLayout.rHold, CPortableStrings::m_pcTcHold, self, sAction, 23 );
	m_pbHold.toolTip = Ns( CPortableStrings::m_pcTtTcHold );
	Label( pvContent, twLayout.rFpsLabel, CPortableStrings::m_pcTcFps );
	m_ptfFps = Edit( pvContent, twLayout.rFps, self, 13 );
	m_ptfFps.toolTip = Ns( CPortableStrings::m_pcTtTcFps );
	m_pbGlobal = Check( pvContent, twLayout.rGlobal, CPortableStrings::m_pcTcGlobal, self, sAction, 24 );
	m_pbGlobal.toolTip = Ns( CPortableStrings::m_pcTtTcGlobal );
	m_ptfInfo = Label( pvContent, twLayout.rInfo, "" );
	Button( pvContent, twLayout.rSave, CPortableStrings::m_pcTcSave, self, sAction, 7 ).toolTip = Ns( CPortableStrings::m_pcTtTcSave );
	NSButton * pbClose = Button( pvContent, twLayout.rClose, CPortableStrings::m_pcTcClose, self, sAction, 8 );
	pbClose.toolTip = Ns( CPortableStrings::m_pcTtTcClose );
	pbClose.keyEquivalent = @"\033";

	m_pwWindow = MakeWindow( CPortableStrings::m_pcTcTitle, NSMakeSize( twLayout.iW, twLayout.iH ), pvContent );
	m_pwWindow.delegate = self;
	[self sync];
	[NSApp runModalForWindow:m_pwWindow];
	[m_pwWindow orderOut:nil];
}

/**
 * Updates every control from the model.
 */
- ( void )												sync {
	m_bUpdating = YES;
	std::vector<std::string> vItems = m_tcmModel.ListItems();
	if ( vItems != m_vItems ) {
		m_vItems = vItems;
		[m_ptvList reloadData];
	}
	const int iSel = m_tcmModel.ListSelection();
	if ( iSel >= 0 ) {
		if ( m_ptvList.selectedRow != iSel ) { [m_ptvList selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger( iSel )] byExtendingSelection:NO]; }
	}
	else if ( m_ptvList.selectedRow >= 0 ) { [m_ptvList deselectAll:nil]; }
	SetText( m_ptfName, lsn::PortableUtf8( m_tcmModel.sName ) );
	SetText( m_ptfStates, lsn::PortableUtf8( m_tcmModel.sStates ) );
	SetText( m_ptfLength, lsn::PortableUtf8( m_tcmModel.sLength ) );
	SetText( m_ptfFps, lsn::PortableUtf8( m_tcmModel.sFps ) );
	for ( NSUInteger I = 0; I < m_paChecks.count; ++I ) {
		m_paChecks[I].state = m_tcmModel.CheckState( I ) ? NSControlStateValueOn : NSControlStateValueOff;
		m_paChecks[I].enabled = m_tcmModel.CheckEnabled( I );
		m_paIndices[I].textColor = m_tcmModel.CheckEnabled( I ) ? [NSColor labelColor] : [NSColor disabledControlTextColor];
	}
	m_pbLoop.state = m_tcmModel.bLoop ? NSControlStateValueOn : NSControlStateValueOff;
	m_pbOnce.state = m_tcmModel.bLoop ? NSControlStateValueOff : NSControlStateValueOn;
	m_pbRestart.state = m_tcmModel.bRestart ? NSControlStateValueOn : NSControlStateValueOff;
	m_pbHold.state = m_tcmModel.bHold ? NSControlStateValueOn : NSControlStateValueOff;
	m_pbGlobal.state = m_tcmModel.bGlobal ? NSControlStateValueOn : NSControlStateValueOff;
	m_pbRestart.enabled = m_tcmModel.RestartEnabled();
	m_pbHold.enabled = m_tcmModel.HoldEnabled();
	m_pbDelete.enabled = m_tcmModel.DeleteEnabled();
	SetText( m_ptfInfo, m_tcmModel.InfoText() );
	if ( m_tcmModel.iFocus != lsn::CTurboConfigModel::LSN_F_NONE ) {
		NSTextField * ptfFields[] = { m_ptfName, m_ptfStates, m_ptfLength, m_ptfFps };
		NSTextField * ptfFocus = ptfFields[m_tcmModel.iFocus&3];
		m_tcmModel.iFocus = lsn::CTurboConfigModel::LSN_F_NONE;
		[m_pwWindow makeFirstResponder:ptfFocus];
		[ptfFocus selectText:nil];
	}
	m_bUpdating = NO;
}

/**
 * Closes the dialog after resolving unsaved changes.
 */
- ( void )												closeDialog {
	if ( m_tcmModel.ResolveUnsaved() ) { [NSApp stopModalWithCode:NSModalResponseOK]; }
	else { [self sync]; }
}

/**
 * Closes the dialog through closeDialog instead.
 *
 * \param _pwSender The window.
 * \return Returns NO.
 */
- ( BOOL )												windowShouldClose:( NSWindow * )_pwSender {
	[self closeDialog];
	return NO;
}

/**
 * Handles the Loop and Once radio buttons.
 *
 * \param _pbSender The radio button.
 */
- ( void )												radio:( NSButton * )_pbSender {
	if ( m_bUpdating ) { return; }
	m_tcmModel.bLoop = _pbSender.tag == 20;
	[self sync];
}

/**
 * Handles the buttons and check boxes of the dialog.
 *
 * \param _pcSender The control.
 */
- ( void )												control:( NSControl * )_pcSender {
	if ( m_bUpdating ) { return; }
	const NSInteger iTag = _pcSender.tag;
	if ( iTag >= 100 && iTag < 164 ) {
		m_tcmModel.CheckClicked( size_t( iTag - 100 ), ((NSButton *)_pcSender).state == NSControlStateValueOn );
		[self sync];
		return;
	}
	switch ( iTag ) {
		case 1 : { m_tcmModel.New(); break; }
		case 2 : { m_tcmModel.Duplicate(); break; }
		case 3 : { m_tcmModel.Delete(); break; }
		case 4 : { m_tcmModel.SetAll( 0ULL ); break; }
		case 5 : { m_tcmModel.SetAll( ~0ULL ); break; }
		case 6 : { m_tcmModel.SetAll( 0x5555555555555555ULL ); break; }
		case 7 : { m_tcmModel.Save(); break; }
		case 8 : {
			[self closeDialog];
			return;
		}
		case 21 : { m_tcmModel.bRestart = ((NSButton *)_pcSender).state == NSControlStateValueOn; break; }
		case 23 : { m_tcmModel.bHold = ((NSButton *)_pcSender).state == NSControlStateValueOn; break; }
		case 24 : { m_tcmModel.bGlobal = ((NSButton *)_pcSender).state == NSControlStateValueOn; break; }
		default : {}
	}
	[self sync];
}

/**
 * Passes the text of an edited field to the model.
 *
 * \param _nNotification The notification.
 */
- ( void )												controlTextDidChange:( NSNotification * )_nNotification {
	if ( m_bUpdating ) { return; }
	NSTextField * ptfField = _nNotification.object;
	const std::u16string u16Text = lsn::PortableU16( Str( ptfField.stringValue ) );
	switch ( ptfField.tag ) {
		case 10 : { m_tcmModel.sName = u16Text; break; }
		case 11 : {
			m_tcmModel.sStates = u16Text;
			m_tcmModel.StatesEdited();
			break;
		}
		case 12 : {
			m_tcmModel.sLength = u16Text;
			m_tcmModel.LengthEdited();
			break;
		}
		case 13 : { m_tcmModel.sFps = u16Text; break; }
		default : {}
	}
	[self sync];
}

/**
 * Gets the number of patterns in the list.
 *
 * \param _ptvTable The table.
 * \return Returns the number of patterns.
 */
- ( NSInteger )											numberOfRowsInTableView:( NSTableView * )_ptvTable {
	return NSInteger( m_vItems.size() );
}

/**
 * Gets the name of a pattern in the list.
 *
 * \param _ptvTable The table.
 * \param _ptcColumn The column.
 * \param _iRow The row.
 * \return Returns the name.
 */
- ( id )												tableView:( NSTableView * )_ptvTable objectValueForTableColumn:( NSTableColumn * )_ptcColumn row:( NSInteger )_iRow {
	return ( _iRow >= 0 && size_t( _iRow ) < m_vItems.size() ) ? Ns( m_vItems[size_t( _iRow )] ) : @"";
}

/**
 * Shows the pattern selected in the list.
 *
 * \param _nNotification The notification.
 */
- ( void )												tableViewSelectionDidChange:( NSNotification * )_nNotification {
	if ( m_bUpdating ) { return; }
	const NSInteger iRow = m_ptvList.selectedRow;
	if ( iRow >= 0 ) { m_tcmModel.SelectPreset( int( iRow ) ); }
	[self sync];
}

@end

/**
 * Class LSNControllerSetupDialog
 * \brief The controller-setup dialog (the configuration pages of one player).
 *
 * Description: The controller-setup dialog (the configuration pages of one player).
 */
@interface LSNControllerSetupDialog : NSObject <NSWindowDelegate, NSTextFieldDelegate, NSTableViewDataSource, NSTabViewDelegate> {
	lsn::CControllerSetupModel							m_csmModel;			/**< The model of the dialog. */
	lsn::CControllerManager *							m_pcmManager;		/**< The controller manager. */
	lsn::CTurboPatterns *								m_ptpPatterns;		/**< The turbo patterns. */
	size_t												m_sPlayer;			/**< The player index (0-3). */
	NSWindow *											m_pwWindow;			/**< The window. */
	NSTabView *											m_ptvTabs;			/**< The tabs of the configuration pages. */
	NSMutableArray<NSButton *> *						m_paButtons;		/**< The buttons that listen for input (16 per page:  8 normal and 8 turbo). */
	NSMutableArray<NSPopUpButton *> *					m_paCombos;			/**< The turbo-pattern combo boxes. */
	NSMutableArray<NSPopUpButton *> *					m_paPresets;		/**< The preset combo boxes. */
	NSMutableArray<NSTextField *> *						m_paSpeeds;			/**< The turbo-speed fields. */
	NSMutableArray<NSTableView *> *						m_paDevices;		/**< The lists of connected devices. */
	std::vector<std::array<std::string, 3>>				m_vDevices;			/**< The rows of the lists of connected devices. */
	std::vector<lsn::LSN_UI_CHOICE>						m_vPresets;			/**< The presets. */
	NSTimer *											m_ptTimer;			/**< The timer that polls for captured input. */
	id													m_idMonitor;		/**< The event monitor that listens for keys. */
	uint64_t											m_ui64Generation;	/**< The generation of the controller list last shown. */
	BOOL												m_bOk;				/**< Set when the dialog is closed with OK. */
	BOOL												m_bUpdating;		/**< Set while the controls are updated from the model. */
}
/**
 * Shows the controller setup dialog of a player (modal).
 *
 * \param _pioOptions The input options to edit.
 * \param _sPlayer The player index (0-3).
 * \param _pcmManager The controller manager.
 * \param _ptpPatterns The turbo patterns.
 * \return Returns YES if OK was pressed.
 */
- ( BOOL )												runWithOptions:( lsn::LSN_INPUT_OPTIONS * )_pioOptions player:( size_t )_sPlayer manager:( lsn::CControllerManager * )_pcmManager patterns:( lsn::CTurboPatterns * )_ptpPatterns;
@end

@implementation LSNControllerSetupDialog

/**
 * Shows the controller setup dialog of a player (modal).
 *
 * \param _pioOptions The input options to edit.
 * \param _sPlayer The player index (0-3).
 * \param _pcmManager The controller manager.
 * \param _ptpPatterns The turbo patterns.
 * \return Returns YES if OK was pressed.
 */
- ( BOOL )												runWithOptions:( lsn::LSN_INPUT_OPTIONS * )_pioOptions player:( size_t )_sPlayer manager:( lsn::CControllerManager * )_pcmManager patterns:( lsn::CTurboPatterns * )_ptpPatterns {
	using namespace lsn;
	m_pcmManager = _pcmManager;
	m_ptpPatterns = _ptpPatterns;
	m_sPlayer = _sPlayer;
	m_csmModel.Init( _pioOptions, _sPlayer, [_pcmManager]() { return _pcmManager ? _pcmManager->Controllers() : std::vector<CUsbControllerBase *>(); } );
	m_vPresets = CStdControllerModel::PresetChoices();
	m_paButtons = [NSMutableArray array];
	m_paCombos = [NSMutableArray array];
	m_paPresets = [NSMutableArray array];
	m_paSpeeds = [NSMutableArray array];
	m_paDevices = [NSMutableArray array];

	const auto spLayout = CPortableInputLayouts::StdPage();
	const int iM = CPortableInputLayouts::LSN_M;
	std::vector<NSView *> vPages;
	std::vector<std::string> vLabels;
	SEL sAction = @selector( control: );
	for ( int P = 0; P < 8; ++P ) {
		const NSInteger iBase = 1000 * (P + 1);
		LSNInputFlippedView * pvPage = [[LSNInputFlippedView alloc] initWithFrame:NSMakeRect( 0, 0, spLayout.iW, spLayout.iH )];
		Group( pvPage, spLayout.rDpadGroup, CPortableStrings::m_pcDirectionalPad );
		Group( pvPage, spLayout.rSsGroup, CPortableStrings::m_pcSelectStart );
		Group( pvPage, spLayout.rButtonsGroup, CPortableStrings::m_pcButtons );
		NSButton * pbMain[8];
		NSButton * pbTurbo[8];
		for ( int B = 0; B < 8; ++B ) {
			const auto & bgThis = spLayout.bgButtons[B];
			Group( pvPage, bgThis.rGroup, CPortableStrings::m_pcButtonNames[B] );
			Label( pvPage, bgThis.rButtonLabel, CPortableStrings::m_pcButtonLabel );
			pbMain[B] = Button( pvPage, bgThis.rButton, "", self, sAction, iBase + B );
			Label( pvPage, bgThis.rTurboLabel, CPortableStrings::m_pcTurboLabel );
			pbTurbo[B] = Button( pvPage, bgThis.rTurbo, "", self, sAction, iBase + 8 + B );
			[m_paCombos addObject:Popup( pvPage, bgThis.rCombo, self, sAction, iBase + 16 + B )];
			Label( pvPage, bgThis.rDeadLabel, CPortableStrings::m_pcDeadLabel ).enabled = NO;
			NSSlider * psSlider = [NSSlider sliderWithValue:20.0 minValue:0.0 maxValue:100.0 target:nil action:nil];
			psSlider.frame = R( bgThis.rDead );
			psSlider.enabled = NO;
			[pvPage addSubview:psSlider];
		}
		for ( int B = 0; B < 8; ++B ) { [m_paButtons addObject:pbMain[B]]; }
		for ( int B = 0; B < 8; ++B ) { [m_paButtons addObject:pbTurbo[B]]; }

		Group( pvPage, spLayout.rDevicesGroup, CPortableStrings::m_pcInputDevices );
		NSScrollView * psvScroll = [[NSScrollView alloc] initWithFrame:R( spLayout.rDevicesList )];
		psvScroll.hasVerticalScroller = YES;
		psvScroll.borderType = NSBezelBorder;
		NSTableView * ptvDevices = [[NSTableView alloc] initWithFrame:psvScroll.bounds];
		const char * pcColumns[] = { CPortableStrings::m_pcDeviceName, CPortableStrings::m_pcDeviceType, CPortableStrings::m_pcStatus };
		const CGFloat fWidths[] = { CGFloat( spLayout.rDevicesList.iW - 190 ), 110.0, 50.0 };
		for ( int C = 0; C < 3; ++C ) {
			NSTableColumn * ptcColumn = [[NSTableColumn alloc] initWithIdentifier:[NSString stringWithFormat:@"%d", C]];
			ptcColumn.title = Ns( pcColumns[C] );
			ptcColumn.width = fWidths[C];
			ptcColumn.editable = NO;
			[ptvDevices addTableColumn:ptcColumn];
		}
		ptvDevices.dataSource = self;
		psvScroll.documentView = ptvDevices;
		[pvPage addSubview:psvScroll];
		[m_paDevices addObject:ptvDevices];

		Group( pvPage, spLayout.rQuickGroup, CPortableStrings::m_pcQuickSet );
		Button( pvPage, spLayout.rSetNormal, CPortableStrings::m_pcSetNormalButtons, self, sAction, iBase + 30 );
		Button( pvPage, spLayout.rSetTurbo, CPortableStrings::m_pcSetTurboButtons, self, sAction, iBase + 31 );
		Button( pvPage, spLayout.rClearAll, CPortableStrings::m_pcClearAll, self, sAction, iBase + 32 );
		Group( pvPage, spLayout.rPresetGroup, CPortableStrings::m_pcPresets );
		[m_paPresets addObject:Popup( pvPage, spLayout.rPresetCombo, self, sAction, iBase + 33 )];
		Group( pvPage, spLayout.rTurboGroup, CPortableStrings::m_pcTurboGroup );
		Button( pvPage, spLayout.rTurboConfigure, CPortableStrings::m_pcTurboConfigure, self, sAction, iBase + 34 ).toolTip = Ns( CPortableStrings::m_pcTtTurboConfigure );
		Label( pvPage, spLayout.rTurboSpeedLabel, CPortableStrings::m_pcTurboSpeed );
		NSTextField * ptfSpeed = Edit( pvPage, spLayout.rTurboSpeed, self, iBase + 35 );
		ptfSpeed.toolTip = Ns( CPortableStrings::m_pcTtTurboSpeed );
		[m_paSpeeds addObject:ptfSpeed];
		NSTextField * ptfHint = Label( pvPage, spLayout.rTurboHint, CPortableStrings::m_pcTurboSpeedHint );
		ptfHint.lineBreakMode = NSLineBreakByWordWrapping;
		ptfHint.usesSingleLineMode = NO;
		ptfHint.maximumNumberOfLines = 2;
		vPages.push_back( pvPage );
		vLabels.push_back( CPortableStrings::m_pcConfigTabs[P] );
	}

	LSNInputFlippedView * pvContent = [[LSNInputFlippedView alloc] initWithFrame:NSMakeRect( 0, 0, 100, 100 )];
	m_ptvTabs = Tabs( pvContent, NSMakePoint( iM, iM ), vPages, vLabels, spLayout.iW, spLayout.iH );
	m_ptvTabs.delegate = self;
	const NSRect rTabs = m_ptvTabs.frame;
	const int iW = int( rTabs.size.width ) + iM * 2;
	const int iButtonsY = int( NSMaxY( rTabs ) ) + iM;
	const int iBtnW = CPortableInputLayouts::LSN_BUTTON_W;
	NSButton * pbOk = Button( pvContent, { iW - iM - iBtnW * 2 - iM, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcOk, self, sAction, 1 );
	(void)pbOk;
	NSButton * pbCancel = Button( pvContent, { iW - iM - iBtnW, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcCancel, self, sAction, 2 );
	(void)pbCancel;
	const int iH = iButtonsY + CPortableInputLayouts::LSN_CTRL + iM;
	[pvContent setFrameSize:NSMakeSize( iW, iH )];

	m_pwWindow = MakeWindow( CPortableStrings::m_pcInputDialog, NSMakeSize( iW, iH ), pvContent );
	m_pwWindow.delegate = self;
	[self refresh];
	[self refreshDevices];
	m_ui64Generation = m_pcmManager ? m_pcmManager->Generation() : 0;

	__weak LSNControllerSetupDialog * wSelf = self;
	m_idMonitor = [NSEvent addLocalMonitorForEventsMatchingMask:(NSEventMaskKeyDown | NSEventMaskFlagsChanged | NSEventMaskLeftMouseDown) handler:^NSEvent * ( NSEvent * _peEvent ) {
		LSNControllerSetupDialog * sSelf = wSelf;
		if ( !sSelf ) { return _peEvent; }
		return [sSelf handleEvent:_peEvent];
	}];
	m_ptTimer = [NSTimer timerWithTimeInterval:(1.0 / 60.0) target:self selector:@selector( tick: ) userInfo:nil repeats:YES];
	[[NSRunLoop currentRunLoop] addTimer:m_ptTimer forMode:NSRunLoopCommonModes];
	[NSApp runModalForWindow:m_pwWindow];
	[m_ptTimer invalidate];
	m_ptTimer = nil;
	[NSEvent removeMonitor:m_idMonitor];
	m_idMonitor = nil;
	m_csmModel.StopControllers();
	[m_pwWindow orderOut:nil];
	return m_bOk;
}

/**
 * Gets the model of the selected configuration page.
 *
 * \return Returns the model of the page.
 */
- ( lsn::CStdControllerModel & )						page {
	const NSInteger iIdx = m_ptvTabs.selectedTabViewItem ? [m_ptvTabs indexOfTabViewItem:m_ptvTabs.selectedTabViewItem] : 0;
	return m_csmModel.Page( size_t( std::max<NSInteger>( iIdx, 0 ) ) );
}

/**
 * Gets the index of the selected configuration page.
 *
 * \return Returns the index of the page.
 */
- ( NSInteger )											pageIndex {
	const NSInteger iIdx = m_ptvTabs.selectedTabViewItem ? [m_ptvTabs indexOfTabViewItem:m_ptvTabs.selectedTabViewItem] : 0;
	return std::max<NSInteger>( iIdx, 0 );
}

/**
 * Sends key presses to the page while it is listening for input, and cancels listening on a mouse click.
 *
 * \param _peEvent The event.
 * \return Returns the event, or nil if it was consumed.
 */
- ( NSEvent * )											handleEvent:( NSEvent * )_peEvent {
	if ( _peEvent.window != m_pwWindow ) { return _peEvent; }
	lsn::CStdControllerModel & scmPage = [self page];
	if ( !scmPage.IsListening() ) { return _peEvent; }
	switch ( _peEvent.type ) {
		case NSEventTypeKeyDown : {
			if ( !_peEvent.isARepeat ) {
				scmPage.KeyPressed( _peEvent.keyCode );
				[self refresh];
			}
			return nil;
		}
		case NSEventTypeFlagsChanged : {
			const uint32_t ui32Mask = lsn::CMacInputDialogs::ModifierMask( _peEvent.keyCode );
			if ( ui32Mask && (uint32_t( _peEvent.modifierFlags ) & ui32Mask) ) {
				scmPage.KeyPressed( _peEvent.keyCode );
				[self refresh];
			}
			return nil;
		}
		case NSEventTypeLeftMouseDown : {
			NSView * pvContent = m_pwWindow.contentView;
			NSView * pvHit = [pvContent.superview hitTest:_peEvent.locationInWindow];
			const size_t sIdx = scmPage.ListeningIndex();
			NSButton * pbListening = m_paButtons[NSUInteger( [self pageIndex] * 16 + NSInteger( sIdx & 15 ) )];
			if ( pvHit != pbListening ) {
				scmPage.Cancel();
				[self refresh];
			}
			return _peEvent;
		}
		default : { return _peEvent; }
	}
}

/**
 * Checks for captured controller input and connected or disconnected controllers.
 *
 * \param _ptTimer The timer.
 */
- ( void )												tick:( NSTimer * )_ptTimer {
	if ( [self page].PollCapture() ) { [self refresh]; }
	if ( m_pcmManager && m_pcmManager->Generation() != m_ui64Generation ) {
		m_ui64Generation = m_pcmManager->Generation();
		[self refreshDevices];
	}
}

/**
 * Updates every control from the models.
 */
- ( void )												refresh {
	using namespace lsn;
	m_bUpdating = YES;
	for ( NSInteger P = 0; P < 8; ++P ) {
		CStdControllerModel & scmThis = m_csmModel.Page( size_t( P ) );
		for ( NSInteger I = 0; I < 16; ++I ) {
			NSButton * pbThis = m_paButtons[NSUInteger( P * 16 + I )];
			SetTitle( pbThis, scmThis.ButtonText( size_t( I ) ) );
			const BOOL bHot = scmThis.IsListening() && scmThis.ListeningIndex() == size_t( I );
			[pbThis highlight:bHot];
		}
		for ( NSInteger B = 0; B < 8; ++B ) {
			NSPopUpButton * ppbCombo = m_paCombos[NSUInteger( P * 8 + B )];
			int iSel = 0;
			std::vector<LSN_UI_CHOICE> vChoices = m_ptpPatterns ? scmThis.TurboChoices( size_t( B ), (*m_ptpPatterns), iSel ) : std::vector<LSN_UI_CHOICE>{ { CPortableStrings::m_pcTurboStandard, -1 } };
			SetItems( ppbCombo, Texts( vChoices ), iSel );
			ppbCombo.enabled = scmThis.TurboEnabled( size_t( B ) );
		}
		const int32_t i32Preset = scmThis.MatchingPreset();
		SetItems( m_paPresets[NSUInteger( P )], Texts( m_vPresets ), i32Preset >= 0 ? i32Preset : int( m_vPresets.size() - 1 ) );
		SetText( m_paSpeeds[NSUInteger( P )], m_csmModel.sSpeed );
	}
	m_bUpdating = NO;
}

/**
 * Rebuilds the list of input devices.
 */
- ( void )												refreshDevices {
	m_vDevices.clear();
	m_vDevices.push_back( { lsn::CPortableStrings::m_pcKeyboard, lsn::CPortableStrings::m_pcKeyboard, lsn::CPortableStrings::m_pcConnected } );
	if ( m_pcmManager ) {
		for ( const auto & aThis : m_pcmManager->Devices() ) {
			NSString * psName = [[NSString alloc] initWithBytes:aThis.first.data() length:aThis.first.size() * sizeof( wchar_t ) encoding:NSUTF32LittleEndianStringEncoding];
			m_vDevices.push_back( { Str( psName ), lsn::CPortableStrings::m_pcUsbController, aThis.second ? lsn::CPortableStrings::m_pcConnected : lsn::CPortableStrings::m_pcDisconnected } );
		}
	}
	for ( NSTableView * ptvThis in m_paDevices ) { [ptvThis reloadData]; }
}

/**
 * Gets the number of input devices.
 *
 * \param _ptvTable The table.
 * \return Returns the number of devices.
 */
- ( NSInteger )											numberOfRowsInTableView:( NSTableView * )_ptvTable {
	return NSInteger( m_vDevices.size() );
}

/**
 * Gets the text of a cell of the list of input devices.
 *
 * \param _ptvTable The table.
 * \param _ptcColumn The column.
 * \param _iRow The row.
 * \return Returns the text of the cell.
 */
- ( id )												tableView:( NSTableView * )_ptvTable objectValueForTableColumn:( NSTableColumn * )_ptcColumn row:( NSInteger )_iRow {
	const int iCol = _ptcColumn.identifier.intValue;
	if ( _iRow < 0 || size_t( _iRow ) >= m_vDevices.size() || iCol < 0 || iCol > 2 ) { return @""; }
	return Ns( m_vDevices[size_t( _iRow )][size_t( iCol )] );
}

/**
 * Stops listening for input before another configuration page is shown.
 *
 * \param _ptvTabView The tab view.
 * \param _ptviItem The page to be selected.
 */
- ( void )												tabView:( NSTabView * )_ptvTabView willSelectTabViewItem:( NSTabViewItem * )_ptviItem {
	m_csmModel.StopControllers();
	[self refresh];
}

/**
 * Cancels the dialog.
 *
 * \param _pwSender The window.
 * \return Returns NO (the modal loop closes the window).
 */
- ( BOOL )												windowShouldClose:( NSWindow * )_pwSender {
	m_csmModel.StopControllers();
	[NSApp stopModalWithCode:NSModalResponseCancel];
	return NO;
}

/**
 * Handles the buttons and pop-up buttons of the dialog.
 *
 * \param _pcSender The control.
 */
- ( void )												control:( NSControl * )_pcSender {
	using namespace lsn;
	if ( m_bUpdating ) { return; }
	const NSInteger iTag = _pcSender.tag;
	if ( iTag == 1 ) {
		m_csmModel.StopControllers();
		m_csmModel.Save();
		m_bOk = YES;
		[NSApp stopModalWithCode:NSModalResponseOK];
		return;
	}
	if ( iTag == 2 ) {
		m_csmModel.StopControllers();
		[NSApp stopModalWithCode:NSModalResponseCancel];
		return;
	}
	const NSInteger iPage = iTag / 1000 - 1;
	const NSInteger iCtrl = iTag % 1000;
	if ( iPage < 0 || iPage > 7 ) { return; }
	CStdControllerModel & scmThis = m_csmModel.Page( size_t( iPage ) );
	if ( iCtrl < 16 ) {
		scmThis.ButtonClicked( size_t( iCtrl ) );
	}
	else if ( iCtrl < 24 && m_ptpPatterns ) {
		int iSel = 0;
		auto vChoices = scmThis.TurboChoices( size_t( iCtrl - 16 ), (*m_ptpPatterns), iSel );
		const NSInteger iIdx = ((NSPopUpButton *)_pcSender).indexOfSelectedItem;
		if ( iIdx >= 0 && size_t( iIdx ) < vChoices.size() ) { scmThis.SetTurboChoice( size_t( iCtrl - 16 ), vChoices[size_t( iIdx )].i64Value, (*m_ptpPatterns) ); }
	}
	else if ( iCtrl == 30 ) { scmThis.QuickSet( false ); }
	else if ( iCtrl == 31 ) { scmThis.QuickSet( true ); }
	else if ( iCtrl == 32 ) { scmThis.ClearAll(); }
	else if ( iCtrl == 33 ) {
		const NSInteger iIdx = ((NSPopUpButton *)_pcSender).indexOfSelectedItem;
		if ( iIdx >= 0 && size_t( iIdx ) < m_vPresets.size() ) { scmThis.ApplyPreset( int32_t( m_vPresets[size_t( iIdx )].i64Value ) ); }
	}
	else if ( iCtrl == 34 ) {
		scmThis.Cancel();
		if ( m_ptpPatterns ) {
			LSNTurboDialog * ptdDialog = [[LSNTurboDialog alloc] init];
			[ptdDialog runWithPatterns:m_ptpPatterns select:scmThis.FirstTurboPattern()];
		}
	}
	[self refresh];
}

/**
 * Reads the turbo speed as it is typed.
 *
 * \param _nNotification The notification.
 */
- ( void )												controlTextDidChange:( NSNotification * )_nNotification {
	if ( m_bUpdating ) { return; }
	NSTextField * ptfField = _nNotification.object;
	if ( ptfField.tag % 1000 == 35 ) {
		std::string sText = Str( ptfField.stringValue );
		if ( sText.size() > 2 ) { sText.resize( 2 ); }
		m_csmModel.sSpeed = sText;
		[self refresh];
	}
}

@end

/** The controls of an Input page (indices into m_paControls). */
enum LSN_INPUT_CONTROLS : NSInteger {
	LSN_IC_CONSOLE,																			/**< The console combo box. */
	LSN_IC_PLAYER_LABEL,																	/**< The first player label. */
	LSN_IC_PLAYER											= LSN_IC_PLAYER_LABEL + 4,		/**< The first player combo box. */
	LSN_IC_PLAYER_BUTTON									= LSN_IC_PLAYER + 4,			/**< The first player Configure button. */
	LSN_IC_FOUR_SCORE										= LSN_IC_PLAYER_BUTTON + 4,		/**< The Four Score check box. */
	LSN_IC_EXP_LABEL,																		/**< The expansion-port label. */
	LSN_IC_EXP,																				/**< The expansion-port combo box. */
	LSN_IC_EXP_BUTTON,																		/**< The expansion-port Configure button. */
	LSN_IC_TOTAL,																			/**< The number of controls of a page. */
};

/**
 * Class LSNInputDialog
 * \brief The Input dialog.
 *
 * Description: The Input dialog.
 */
@interface LSNInputDialog : NSObject <NSWindowDelegate, NSTabViewDelegate> {
	lsn::CInputPageModel								m_ipmPages[2];	/**< The models of the pages (global and per-game). */
	lsn::CControllerManager *							m_pcmManager;	/**< The controller manager. */
	lsn::CTurboPatterns *								m_ptpPatterns;	/**< The turbo patterns. */
	NSWindow *											m_pwWindow;		/**< The window. */
	NSTabView *											m_ptvTabs;		/**< The tabs of the pages. */
	NSButton *											m_pbPerGame;	/**< The Per-Game check box. */
	NSMutableArray<NSView *> *							m_paControls;	/**< The controls of the pages (LSN_IC_TOTAL per page). */
	BOOL												m_bOk;			/**< Set when the dialog is closed with OK. */
	BOOL												m_bUpdating;	/**< Set while the controls are updated from the models. */
}
/**
 * Shows the Input dialog (modal).
 *
 * \param _pioGlobal The global input options.
 * \param _pioGame The input options of the loaded ROM.
 * \param _pcmManager The controller manager.
 * \param _ptpPatterns The turbo patterns.
 * \return Returns YES if OK was pressed.
 */
- ( BOOL )												runWithGlobal:( lsn::LSN_INPUT_OPTIONS * )_pioGlobal game:( lsn::LSN_INPUT_OPTIONS * )_pioGame manager:( lsn::CControllerManager * )_pcmManager patterns:( lsn::CTurboPatterns * )_ptpPatterns;
@end

@implementation LSNInputDialog

/**
 * Shows the Input dialog (modal).
 *
 * \param _pioGlobal The global input options.
 * \param _pioGame The input options of the loaded ROM.
 * \param _pcmManager The controller manager.
 * \param _ptpPatterns The turbo patterns.
 * \return Returns YES if OK was pressed.
 */
- ( BOOL )												runWithGlobal:( lsn::LSN_INPUT_OPTIONS * )_pioGlobal game:( lsn::LSN_INPUT_OPTIONS * )_pioGame manager:( lsn::CControllerManager * )_pcmManager patterns:( lsn::CTurboPatterns * )_ptpPatterns {
	using namespace lsn;
	m_pcmManager = _pcmManager;
	m_ptpPatterns = _ptpPatterns;
	m_ipmPages[0].Init( _pioGlobal );
	m_ipmPages[1].Init( _pioGame );
	m_paControls = [NSMutableArray array];
	const auto ipLayout = CPortableInputLayouts::InputPage();
	const int iM = CPortableInputLayouts::LSN_M;
	SEL sAction = @selector( control: );
	std::vector<NSView *> vPages;
	for ( int P = 0; P < 2; ++P ) {
		const NSInteger iBase = 100 * (P + 1);
		LSNInputFlippedView * pvPage = [[LSNInputFlippedView alloc] initWithFrame:NSMakeRect( 0, 0, ipLayout.iW, ipLayout.iH )];
		Group( pvPage, ipLayout.rGeneralGroup, CPortableStrings::m_pcGeneral );
		Group( pvPage, ipLayout.rSettingsGroup, CPortableStrings::m_pcSettings );
		NSView * pvCtrls[LSN_IC_TOTAL] = {};
		Label( pvPage, ipLayout.rConsoleLabel, CPortableStrings::m_pcConsoleType );
		pvCtrls[LSN_IC_CONSOLE] = Popup( pvPage, ipLayout.rConsoleCombo, self, sAction, iBase + LSN_IC_CONSOLE );
		for ( int I = 0; I < 4; ++I ) {
			pvCtrls[LSN_IC_PLAYER_LABEL+I] = Label( pvPage, ipLayout.rPlayerLabel[I], CPortableStrings::m_pcPlayers[I] );
			pvCtrls[LSN_IC_PLAYER+I] = Popup( pvPage, ipLayout.rPlayerCombo[I], self, sAction, iBase + LSN_IC_PLAYER + I );
			pvCtrls[LSN_IC_PLAYER_BUTTON+I] = Button( pvPage, ipLayout.rPlayerButton[I], CPortableStrings::m_pcConfigure, self, sAction, iBase + LSN_IC_PLAYER_BUTTON + I );
		}
		pvCtrls[LSN_IC_FOUR_SCORE] = Check( pvPage, ipLayout.rFourScore, CPortableStrings::m_pcUseFourScore, self, sAction, iBase + LSN_IC_FOUR_SCORE );
		pvCtrls[LSN_IC_EXP_LABEL] = Label( pvPage, ipLayout.rExpansionLabel, CPortableStrings::m_pcExpansionPort );
		pvCtrls[LSN_IC_EXP] = Popup( pvPage, ipLayout.rExpansionCombo, self, sAction, iBase + LSN_IC_EXP );
		pvCtrls[LSN_IC_EXP_BUTTON] = Button( pvPage, ipLayout.rExpansionButton, CPortableStrings::m_pcConfigure, self, sAction, iBase + LSN_IC_EXP_BUTTON );
		for ( NSInteger I = 0; I < LSN_IC_TOTAL; ++I ) { [m_paControls addObject:pvCtrls[I]]; }
		vPages.push_back( pvPage );
	}
	LSNInputFlippedView * pvContent = [[LSNInputFlippedView alloc] initWithFrame:NSMakeRect( 0, 0, 100, 100 )];
	const int iTabsY = iM + CPortableInputLayouts::LSN_LABEL + iM;
	m_ptvTabs = Tabs( pvContent, NSMakePoint( iM, iTabsY ), vPages, { CPortableStrings::m_pcGlobalSettings, CPortableStrings::m_pcPerGameSettings }, ipLayout.iW, ipLayout.iH );
	m_ptvTabs.delegate = self;
	const NSRect rTabs = m_ptvTabs.frame;
	const int iW = int( rTabs.size.width ) + iM * 2;
	m_pbPerGame = Check( pvContent, { iW - iM - 220, iM, 220, CPortableInputLayouts::LSN_LABEL }, CPortableStrings::m_pcPerGameSettings, self, @selector( perGame: ), 0 );
	m_pbPerGame.state = _pioGame->bUseGlobal ? NSControlStateValueOff : NSControlStateValueOn;
	if ( !_pioGame->bUseGlobal ) { [m_ptvTabs selectTabViewItemAtIndex:1]; }
	const int iButtonsY = int( NSMaxY( rTabs ) ) + iM;
	const int iBtnW = CPortableInputLayouts::LSN_BUTTON_W;
	NSButton * pbOk = Button( pvContent, { iW - iM - iBtnW * 2 - iM, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcOk, self, sAction, 1 );
	pbOk.keyEquivalent = @"\r";
	NSButton * pbCancel = Button( pvContent, { iW - iM - iBtnW, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcCancel, self, sAction, 2 );
	pbCancel.keyEquivalent = @"\033";
	const int iH = iButtonsY + CPortableInputLayouts::LSN_CTRL + iM;
	[pvContent setFrameSize:NSMakeSize( iW, iH )];

	m_pwWindow = MakeWindow( CPortableStrings::m_pcInputDialog, NSMakeSize( iW, iH ), pvContent );
	m_pwWindow.delegate = self;
	[self refresh];
	[NSApp runModalForWindow:m_pwWindow];
	[m_pwWindow orderOut:nil];
	if ( m_bOk ) {
		for ( auto & ipmThis : m_ipmPages ) { ipmThis.Save(); }
		_pioGame->bUseGlobal = m_pbPerGame.state != NSControlStateValueOn;
	}
	return m_bOk;
}

/**
 * Gets a control of a page.
 *
 * \param _iCtrl The control index.
 * \param _iPage The page (0 for global, 1 for per-game).
 * \return Returns the control.
 */
- ( NSView * )											ctrl:( NSInteger )_iCtrl page:( NSInteger )_iPage {
	return m_paControls[NSUInteger( _iPage * LSN_IC_TOTAL + _iCtrl )];
}

/**
 * Updates every control from the models.
 */
- ( void )												refresh {
	using namespace lsn;
	m_bUpdating = YES;
	for ( NSInteger P = 0; P < 2; ++P ) {
		CInputPageModel & ipmThis = m_ipmPages[P];
		auto vConsoles = ipmThis.ConsoleChoices();
		SetItems( ((NSPopUpButton *)[self ctrl:LSN_IC_CONSOLE page:P]), Texts( vConsoles ), CInputPageModel::IndexOf( vConsoles, ipmThis.Options().ui8ConsoleType ) );
		for ( NSInteger I = 0; I < 4; ++I ) {
			auto vChoices = ipmThis.PlayerChoices( size_t( I ) );
			SetItems( ((NSPopUpButton *)[self ctrl:LSN_IC_PLAYER + I page:P]), Texts( vChoices ), CInputPageModel::IndexOf( vChoices, ipmThis.Options().ui8Player[I] ) );
			((NSButton *)[self ctrl:LSN_IC_PLAYER_BUTTON + I page:P]).enabled = ipmThis.ConfigureEnabled( size_t( I ) );
			if ( I >= 2 ) {
				const BOOL bHide = !ipmThis.ShowPlayers34();
				[self ctrl:LSN_IC_PLAYER_LABEL + I page:P].hidden = bHide;
				[self ctrl:LSN_IC_PLAYER + I page:P].hidden = bHide;
				[self ctrl:LSN_IC_PLAYER_BUTTON + I page:P].hidden = bHide;
			}
		}
		NSButton * pbFour = ((NSButton *)[self ctrl:LSN_IC_FOUR_SCORE page:P]);
		pbFour.hidden = !ipmThis.ShowFourScore();
		pbFour.state = ipmThis.Options().bUseFourScore ? NSControlStateValueOn : NSControlStateValueOff;
		auto vExp = ipmThis.ExpansionChoices();
		SetItems( ((NSPopUpButton *)[self ctrl:LSN_IC_EXP page:P]), Texts( vExp ), CInputPageModel::IndexOf( vExp, ipmThis.Options().ui8Expansion ) );
		[self ctrl:LSN_IC_EXP_LABEL page:P].hidden = !ipmThis.ShowExpansion();
		[self ctrl:LSN_IC_EXP page:P].hidden = !ipmThis.ShowExpansion();
		[self ctrl:LSN_IC_EXP_BUTTON page:P].hidden = !ipmThis.ShowExpansion();
		((NSButton *)[self ctrl:LSN_IC_EXP_BUTTON page:P]).enabled = ipmThis.ExpansionConfigureEnabled();
	}
	m_bUpdating = NO;
}

/**
 * Shows the per-game page or the global page.
 *
 * \param _pbSender The Per-Game check box.
 */
- ( void )												perGame:( NSButton * )_pbSender {
	[m_ptvTabs selectTabViewItemAtIndex:(_pbSender.state == NSControlStateValueOn) ? 1 : 0];
}

/**
 * Cancels the dialog.
 *
 * \param _pwSender The window.
 * \return Returns NO (the modal loop closes the window).
 */
- ( BOOL )												windowShouldClose:( NSWindow * )_pwSender {
	[NSApp stopModalWithCode:NSModalResponseCancel];
	return NO;
}

/**
 * Handles the buttons and pop-up buttons of the dialog.
 *
 * \param _pcSender The control.
 */
- ( void )												control:( NSControl * )_pcSender {
	using namespace lsn;
	if ( m_bUpdating ) { return; }
	const NSInteger iTag = _pcSender.tag;
	if ( iTag == 1 ) {
		m_bOk = YES;
		[NSApp stopModalWithCode:NSModalResponseOK];
		return;
	}
	if ( iTag == 2 ) {
		[NSApp stopModalWithCode:NSModalResponseCancel];
		return;
	}
	const NSInteger iPage = iTag / 100 - 1;
	const NSInteger iCtrl = iTag % 100;
	if ( iPage < 0 || iPage > 1 ) { return; }
	CInputPageModel & ipmThis = m_ipmPages[iPage];
	const NSInteger iSel = [_pcSender isKindOfClass:[NSPopUpButton class]] ? ((NSPopUpButton *)_pcSender).indexOfSelectedItem : -1;
	if ( iCtrl == LSN_IC_CONSOLE && iSel >= 0 ) {
		auto vChoices = ipmThis.ConsoleChoices();
		if ( size_t( iSel ) < vChoices.size() ) { ipmThis.SetConsole( uint8_t( vChoices[size_t( iSel )].i64Value ) ); }
	}
	else if ( iCtrl >= LSN_IC_PLAYER && iCtrl < LSN_IC_PLAYER + 4 && iSel >= 0 ) {
		auto vChoices = ipmThis.PlayerChoices( size_t( iCtrl - LSN_IC_PLAYER ) );
		if ( size_t( iSel ) < vChoices.size() ) { ipmThis.SetPlayer( size_t( iCtrl - LSN_IC_PLAYER ), uint8_t( vChoices[size_t( iSel )].i64Value ) ); }
	}
	else if ( iCtrl >= LSN_IC_PLAYER_BUTTON && iCtrl < LSN_IC_PLAYER_BUTTON + 4 ) {
		LSNControllerSetupDialog * pcsdDialog = [[LSNControllerSetupDialog alloc] init];
		[pcsdDialog runWithOptions:&ipmThis.Options() player:size_t( iCtrl - LSN_IC_PLAYER_BUTTON ) manager:m_pcmManager patterns:m_ptpPatterns];
	}
	else if ( iCtrl == LSN_IC_FOUR_SCORE ) {
		ipmThis.SetFourScore( ((NSButton *)_pcSender).state == NSControlStateValueOn );
	}
	else if ( iCtrl == LSN_IC_EXP && iSel >= 0 ) {
		auto vExp = ipmThis.ExpansionChoices();
		if ( size_t( iSel ) < vExp.size() ) { ipmThis.SetExpansion( uint8_t( vExp[size_t( iSel )].i64Value ) ); }
	}
	[self refresh];
}

@end

namespace lsn {

	/**
	 * Shows the Input dialog (modal).
	 *
	 * \param _pcmManager The controller manager.
	 * \param _ptpPatterns The turbo patterns.
	 * \param _ioGlobal The global input options.
	 * \param _ioGame The input options of the loaded ROM.
	 * \return Returns true if OK was pressed.
	 */
	bool CMacInputDialogs::ShowInput( CControllerManager * _pcmManager, CTurboPatterns * _ptpPatterns, LSN_INPUT_OPTIONS &_ioGlobal, LSN_INPUT_OPTIONS &_ioGame ) {
		LSNInputDialog * pidDialog = [[LSNInputDialog alloc] init];
		return [pidDialog runWithGlobal:&_ioGlobal game:&_ioGame manager:_pcmManager patterns:_ptpPatterns];
	}

	/**
	 * Gets the name of a key from its macOS virtual key code.
	 *
	 * \param _ui32KeyCode The virtual key code.
	 * \return Returns the UTF-8 name of the key, or an empty string.
	 */
	std::string CMacInputDialogs::KeyName( uint32_t _ui32KeyCode ) {
		using KW = CPortableStrings::LSN_KEY_WORDS;
		static const struct {
			uint16_t										ui16Code;
			int32_t											i32Word;
			const char *									pcSymbol;
		} kNames[] = {
			{ 0x00, -1, "A" }, { 0x01, -1, "S" }, { 0x02, -1, "D" }, { 0x03, -1, "F" }, { 0x04, -1, "H" }, { 0x05, -1, "G" }, { 0x06, -1, "Z" }, { 0x07, -1, "X" },
			{ 0x08, -1, "C" }, { 0x09, -1, "V" }, { 0x0A, -1, "\u00A7" }, { 0x0B, -1, "B" }, { 0x0C, -1, "Q" }, { 0x0D, -1, "W" }, { 0x0E, -1, "E" }, { 0x0F, -1, "R" },
			{ 0x10, -1, "Y" }, { 0x11, -1, "T" }, { 0x12, -1, "1" }, { 0x13, -1, "2" }, { 0x14, -1, "3" }, { 0x15, -1, "4" }, { 0x16, -1, "6" }, { 0x17, -1, "5" },
			{ 0x18, -1, "=" }, { 0x19, -1, "9" }, { 0x1A, -1, "7" }, { 0x1B, -1, "-" }, { 0x1C, -1, "8" }, { 0x1D, -1, "0" }, { 0x1E, -1, "]" }, { 0x1F, -1, "O" },
			{ 0x20, -1, "U" }, { 0x21, -1, "[" }, { 0x22, -1, "I" }, { 0x23, -1, "P" }, { 0x24, KW::LSN_KW_RETURN, nullptr }, { 0x25, -1, "L" }, { 0x26, -1, "J" },
			{ 0x27, -1, "'" }, { 0x28, -1, "K" }, { 0x29, -1, ";" }, { 0x2A, -1, "\\" }, { 0x2B, -1, "," }, { 0x2C, -1, "/" }, { 0x2D, -1, "N" }, { 0x2E, -1, "M" },
			{ 0x2F, -1, "." }, { 0x30, KW::LSN_KW_TAB, nullptr }, { 0x31, KW::LSN_KW_SPACE, nullptr }, { 0x32, -1, "`" }, { 0x33, KW::LSN_KW_DELETE, nullptr },
			{ 0x35, KW::LSN_KW_ESC, nullptr }, { 0x36, KW::LSN_KW_RIGHT_COMMAND, nullptr }, { 0x37, KW::LSN_KW_LEFT_COMMAND, nullptr }, { 0x38, KW::LSN_KW_LEFT_SHIFT, nullptr },
			{ 0x39, KW::LSN_KW_CAPS_LOCK, nullptr }, { 0x3A, KW::LSN_KW_LEFT_OPTION, nullptr }, { 0x3B, KW::LSN_KW_LEFT_CONTROL, nullptr }, { 0x3C, KW::LSN_KW_RIGHT_SHIFT, nullptr },
			{ 0x3D, KW::LSN_KW_RIGHT_OPTION, nullptr }, { 0x3E, KW::LSN_KW_RIGHT_CONTROL, nullptr }, { 0x3F, KW::LSN_KW_FN, nullptr }, { 0x40, -1, "F17" },
			{ 0x41, KW::LSN_KW_KEYPAD, "." }, { 0x43, KW::LSN_KW_KEYPAD, "*" }, { 0x45, KW::LSN_KW_KEYPAD, "+" }, { 0x47, KW::LSN_KW_CLEAR, nullptr },
			{ 0x4B, KW::LSN_KW_KEYPAD, "/" }, { 0x4C, KW::LSN_KW_KEYPAD, "" }, { 0x4E, KW::LSN_KW_KEYPAD, "-" }, { 0x4F, -1, "F18" }, { 0x50, -1, "F19" },
			{ 0x51, KW::LSN_KW_KEYPAD, "=" }, { 0x52, KW::LSN_KW_KEYPAD, "0" }, { 0x53, KW::LSN_KW_KEYPAD, "1" }, { 0x54, KW::LSN_KW_KEYPAD, "2" }, { 0x55, KW::LSN_KW_KEYPAD, "3" },
			{ 0x56, KW::LSN_KW_KEYPAD, "4" }, { 0x57, KW::LSN_KW_KEYPAD, "5" }, { 0x58, KW::LSN_KW_KEYPAD, "6" }, { 0x59, KW::LSN_KW_KEYPAD, "7" }, { 0x5A, -1, "F20" },
			{ 0x5B, KW::LSN_KW_KEYPAD, "8" }, { 0x5C, KW::LSN_KW_KEYPAD, "9" }, { 0x60, -1, "F5" }, { 0x61, -1, "F6" }, { 0x62, -1, "F7" }, { 0x63, -1, "F3" },
			{ 0x64, -1, "F8" }, { 0x65, -1, "F9" }, { 0x67, -1, "F11" }, { 0x69, -1, "F13" }, { 0x6A, -1, "F16" }, { 0x6B, -1, "F14" }, { 0x6D, -1, "F10" },
			{ 0x6F, -1, "F12" }, { 0x71, -1, "F15" }, { 0x72, KW::LSN_KW_HELP, nullptr }, { 0x73, KW::LSN_KW_HOME, nullptr }, { 0x74, KW::LSN_KW_PAGE_UP, nullptr },
			{ 0x75, KW::LSN_KW_FORWARD_DELETE, nullptr }, { 0x76, -1, "F4" }, { 0x77, KW::LSN_KW_END, nullptr }, { 0x78, -1, "F2" }, { 0x79, KW::LSN_KW_PAGE_DOWN, nullptr },
			{ 0x7A, -1, "F1" }, { 0x7B, KW::LSN_KW_LEFT_ARROW, nullptr }, { 0x7C, KW::LSN_KW_RIGHT_ARROW, nullptr }, { 0x7D, KW::LSN_KW_DOWN_ARROW, nullptr },
			{ 0x7E, KW::LSN_KW_UP_ARROW, nullptr },
		};
		for ( const auto & kThis : kNames ) {
			if ( kThis.ui16Code != _ui32KeyCode ) { continue; }
			if ( kThis.i32Word < 0 ) { return kThis.pcSymbol; }
			if ( kThis.i32Word == KW::LSN_KW_KEYPAD ) {
				try {
					std::string sSuffix = (kThis.pcSymbol && kThis.pcSymbol[0]) ? std::string( kThis.pcSymbol ) : std::string( CPortableStrings::m_pcKeyWords[KW::LSN_KW_ENTER] );
					return std::vformat( std::string_view( CPortableStrings::m_pcKeyWords[KW::LSN_KW_KEYPAD] ), std::make_format_args( sSuffix ) );
				}
				catch ( ... ) { return std::string(); }
			}
			return CPortableStrings::m_pcKeyWords[kThis.i32Word];
		}
		return std::string();
	}

	/**
	 * Gets the modifier flag of a modifier key.
	 *
	 * \param _ui16KeyCode The virtual key code.
	 * \return Returns the NSEventModifierFlags bit of the key, or 0 if it is not a modifier key.
	 */
	uint32_t CMacInputDialogs::ModifierMask( uint16_t _ui16KeyCode ) {
		switch ( _ui16KeyCode ) {
			case 0x36 : { return 0x00000010; }
			case 0x37 : { return 0x00000008; }
			case 0x38 : { return 0x00000002; }
			case 0x39 : { return uint32_t( NSEventModifierFlagCapsLock ); }
			case 0x3A : { return 0x00000020; }
			case 0x3B : { return 0x00000001; }
			case 0x3C : { return 0x00000004; }
			case 0x3D : { return 0x00000040; }
			case 0x3E : { return 0x00002000; }
			case 0x3F : { return uint32_t( NSEventModifierFlagFunction ); }
			default : { return 0; }
		}
	}

}

#endif
