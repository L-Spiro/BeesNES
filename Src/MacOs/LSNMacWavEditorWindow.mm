#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

#include "LSNMacWavEditorWindow.h"
#include "LSNMacUi.h"
#include "../Portable/LSNPortableCheatsModel.h"
#include "../Portable/LSNPortableStrings.h"
#include "../Portable/LSNPortableWavEditorModel.h"

#include <algorithm>
#include <functional>
#include <set>
#include <string>
#include <vector>

using namespace lsn::macui;

namespace {

	/** The tags of the buttons and menu items of the WAV Editor dialogs. */
	enum LSN_WAV_EDITOR_TAGS : NSInteger {
		LSN_WT_LOAD_PROJECT										= 1,				/**< Load (project). */
		LSN_WT_SAVE_PROJECT,														/**< Save (project). */
		LSN_WT_ADD_WAV,																/**< Add .WAV Files. */
		LSN_WT_ADD_METADATA,														/**< Add Metadata. */
		LSN_WT_REMOVE,																/**< Remove. */
		LSN_WT_MOVE_UP,																/**< Move Up. */
		LSN_WT_MOVE_DOWN,															/**< Move Down. */
		LSN_WT_SELECT_ALL,															/**< Select All (context menu). */
		LSN_WT_EXPAND_SELECTED,														/**< Expand Selected (context menu). */
		LSN_WT_EXPAND_ALL,															/**< Expand All (context menu). */
		LSN_WT_COLLAPSE_SELECTED,													/**< Collapse Selected (context menu). */
		LSN_WT_COLLAPSE_ALL,														/**< Collapse All (context menu). */
		LSN_WT_FIND_LOOPS,															/**< Find Loop Points. */
		LSN_WT_SAVE_CHAR,															/**< Save (characteristics). */
		LSN_WT_LOAD_CHAR,															/**< Load (characteristics). */
		LSN_WT_APPLY_TO_ALL,														/**< Apply to All. */
		LSN_WT_BROWSE,																/**< Browse (output folder). */
		LSN_WT_EXPORT,																/**< Export All. */
		LSN_WT_CLOSE,																/**< Close. */

		LSN_FL_FIND												= 5000,				/**< Find (Find Loop Points). */
		LSN_FL_APPLY,																/**< Apply (Find Loop Points). */
		LSN_FL_CLOSE,																/**< Close (Find Loop Points). */
	};

	/** The tags of the Sequencing texts (+ LSN_SEQ_TEXTS). */
	constexpr NSInteger											LSN_WT_SEQ_TEXT = 1000;

	/** The tags of the metadata combo boxes (+ LSN_SEQ_COMBOS). */
	constexpr NSInteger											LSN_WT_SEQ_COMBO = 1100;

	/** The tags of the File Settings texts (+ LSN_SET_TEXTS). */
	constexpr NSInteger											LSN_WT_SET_TEXT = 2000;

	/** The tags of the File Settings pop-up buttons (+ LSN_SET_COMBOS). */
	constexpr NSInteger											LSN_WT_SET_COMBO = 2100;

	/** The tags of the File Settings check boxes (+ LSN_SET_CHECKS). */
	constexpr NSInteger											LSN_WT_SET_CHECK = 2200;

	/** The tags of the Output texts (+ LSN_OUT_TEXTS). */
	constexpr NSInteger											LSN_WT_OUT_TEXT = 3000;

	/** The tags of the Output pop-up buttons (+ LSN_OUT_COMBOS). */
	constexpr NSInteger											LSN_WT_OUT_COMBO = 3100;

	/** The tags of the Output check boxes (+ LSN_OUT_CHECKS). */
	constexpr NSInteger											LSN_WT_OUT_CHECK = 3200;

	/** The tags of the texts of Find Loop Points (+ 0..4). */
	constexpr NSInteger											LSN_FL_TEXT = 5100;

	/** The margin between controls and the edges of the windows. */
	constexpr CGFloat											LSN_M = 12.0;

	/** The height of a button. */
	constexpr CGFloat											LSN_BUTTON_H = 24.0;

	/** The height of a row of controls in a group box. */
	constexpr CGFloat											LSN_ROW_H = 28.0;

	/** The height of an edit field. */
	constexpr CGFloat											LSN_EDIT_H = 22.0;

	/** The space above the controls inside a group box (for its title). */
	constexpr CGFloat											LSN_GROUP_TITLE = 24.0;

	/** The width of the content of the tab pages. */
	constexpr CGFloat											LSN_PAGE_W = 700.0;

	/** The height of the content of the tab pages. */
	constexpr CGFloat											LSN_PAGE_H = 486.0;

	/** The width of the Files group. */
	constexpr CGFloat											LSN_FILES_W = 430.0;

	/**
	 * Converts a localized string that uses Windows line breaks for display.
	 *
	 * \param _pcText The UTF-8 string.
	 * \return Returns the string with "\n" line breaks.
	 */
	NSString *													Loc( const char * _pcText ) {
		return Ns( lsn::CCheatsModel::Lines( _pcText ? _pcText : "" ) );
	}

	/**
	 * Adds a label to a view.
	 *
	 * \param _pvParent The view.
	 * \param _rRect The frame of the label (its height is that of a row; the text is centered vertically).
	 * \param _pcText The UTF-8 text.
	 * \param _pcTip The UTF-8 tooltip, or nullptr.
	 * \return Returns the label.
	 */
	NSTextField *												AddLabel( NSView * _pvParent, NSRect _rRect, const char * _pcText, const char * _pcTip = nullptr ) {
		NSTextField * ptfRet = [NSTextField labelWithString:Loc( _pcText )];
		ptfRet.frame = NSMakeRect( _rRect.origin.x, _rRect.origin.y + 3.0, _rRect.size.width, 17.0 );
		ptfRet.lineBreakMode = NSLineBreakByTruncatingTail;
		if ( _pcTip ) { ptfRet.toolTip = Loc( _pcTip ); }
		[_pvParent addSubview:ptfRet];
		return ptfRet;
	}

	/**
	 * Adds an edit field to a view.
	 *
	 * \param _pvParent The view.
	 * \param _rRect The frame of the field.
	 * \param _idDelegate The delegate of the field.
	 * \param _iTag The tag of the field.
	 * \param _pcTip The UTF-8 tooltip, or nullptr.
	 * \return Returns the field.
	 */
	NSTextField *												AddEdit( NSView * _pvParent, NSRect _rRect, id<NSTextFieldDelegate> _idDelegate, NSInteger _iTag, const char * _pcTip = nullptr ) {
		NSTextField * ptfRet = [NSTextField textFieldWithString:@""];
		ptfRet.frame = _rRect;
		ptfRet.tag = _iTag;
		ptfRet.delegate = _idDelegate;
		ptfRet.lineBreakMode = NSLineBreakByClipping;
		ptfRet.cell.scrollable = YES;
		if ( _pcTip ) { ptfRet.toolTip = Loc( _pcTip ); }
		[_pvParent addSubview:ptfRet];
		return ptfRet;
	}

	/**
	 * Adds a push button to a view.
	 *
	 * \param _pvParent The view.
	 * \param _rRect The frame of the button.
	 * \param _pcText The UTF-8 title.
	 * \param _idTarget The target of the action (control:).
	 * \param _iTag The tag of the button.
	 * \param _pcTip The UTF-8 tooltip, or nullptr.
	 * \return Returns the button.
	 */
	NSButton *													AddButton( NSView * _pvParent, NSRect _rRect, const char * _pcText, id _idTarget, NSInteger _iTag, const char * _pcTip = nullptr ) {
		NSButton * pbRet = [NSButton buttonWithTitle:Loc( _pcText ) target:_idTarget action:@selector( control: )];
		pbRet.frame = _rRect;
		pbRet.tag = _iTag;
		pbRet.lineBreakMode = NSLineBreakByTruncatingTail;
		if ( _pcTip ) { pbRet.toolTip = Loc( _pcTip ); }
		[_pvParent addSubview:pbRet];
		return pbRet;
	}

	/**
	 * Adds a check box to a view.
	 *
	 * \param _pvParent The view.
	 * \param _rRect The frame of the check box.
	 * \param _pcText The UTF-8 title.
	 * \param _idTarget The target of the action.
	 * \param _sAction The action.
	 * \param _iTag The tag of the check box.
	 * \param _pcTip The UTF-8 tooltip, or nullptr.
	 * \return Returns the check box.
	 */
	NSButton *													AddCheck( NSView * _pvParent, NSRect _rRect, const char * _pcText, id _idTarget, SEL _sAction, NSInteger _iTag, const char * _pcTip = nullptr ) {
		NSButton * pbRet = [NSButton checkboxWithTitle:Loc( _pcText ) target:_idTarget action:_sAction];
		pbRet.frame = NSMakeRect( _rRect.origin.x, _rRect.origin.y + 1.0, _rRect.size.width, 20.0 );
		pbRet.tag = _iTag;
		pbRet.lineBreakMode = NSLineBreakByTruncatingTail;
		if ( _pcTip ) { pbRet.toolTip = Loc( _pcTip ); }
		[_pvParent addSubview:pbRet];
		return pbRet;
	}

	/**
	 * Adds a radio button to a view.  Radio buttons with the same superview and action form a group.
	 *
	 * \param _pvParent The view.
	 * \param _rRect The frame of the radio button.
	 * \param _pcText The UTF-8 title.
	 * \param _idTarget The target of the action.
	 * \param _sAction The action (one per group).
	 * \param _iTag The tag of the radio button.
	 * \param _pcTip The UTF-8 tooltip, or nullptr.
	 * \return Returns the radio button.
	 */
	NSButton *													AddRadio( NSView * _pvParent, NSRect _rRect, const char * _pcText, id _idTarget, SEL _sAction, NSInteger _iTag, const char * _pcTip = nullptr ) {
		NSButton * pbRet = [NSButton radioButtonWithTitle:Loc( _pcText ) target:_idTarget action:_sAction];
		pbRet.frame = NSMakeRect( _rRect.origin.x, _rRect.origin.y + 1.0, _rRect.size.width, 20.0 );
		pbRet.tag = _iTag;
		pbRet.lineBreakMode = NSLineBreakByTruncatingTail;
		if ( _pcTip ) { pbRet.toolTip = Loc( _pcTip ); }
		[_pvParent addSubview:pbRet];
		return pbRet;
	}

	/**
	 * Adds a pop-up button to a view.
	 *
	 * \param _pvParent The view.
	 * \param _rRect The frame of the pop-up button.
	 * \param _vItems The UTF-8 items.
	 * \param _idTarget The target of the action.
	 * \param _sAction The action.
	 * \param _iTag The tag of the pop-up button.
	 * \param _pcTip The UTF-8 tooltip, or nullptr.
	 * \return Returns the pop-up button.
	 */
	NSPopUpButton *												AddPopup( NSView * _pvParent, NSRect _rRect, const std::vector<std::string> &_vItems, id _idTarget, SEL _sAction, NSInteger _iTag,
		const char * _pcTip = nullptr ) {
		NSPopUpButton * ppbRet = [[NSPopUpButton alloc] initWithFrame:NSMakeRect( _rRect.origin.x, _rRect.origin.y - 1.0, _rRect.size.width, 26.0 ) pullsDown:NO];
		for ( const auto & sThis : _vItems ) {
			[ppbRet.menu addItemWithTitle:Ns( sThis ) action:nil keyEquivalent:@""];
		}
		ppbRet.target = _idTarget;
		ppbRet.action = _sAction;
		ppbRet.tag = _iTag;
		if ( _pcTip ) { ppbRet.toolTip = Loc( _pcTip ); }
		[_pvParent addSubview:ppbRet];
		return ppbRet;
	}

	/**
	 * Adds a group box to a view.
	 *
	 * \param _pvParent The view.
	 * \param _rRect The frame of the box.
	 * \param _pcText The UTF-8 title.
	 * \return Returns the box.
	 */
	NSBox *														AddGroup( NSView * _pvParent, NSRect _rRect, const char * _pcText ) {
		NSBox * pbRet = [[NSBox alloc] initWithFrame:_rRect];
		pbRet.title = Loc( _pcText );
		pbRet.titlePosition = NSAtTop;
		[_pvParent addSubview:pbRet];
		return pbRet;
	}

	/**
	 * Selects an item of a pop-up button, or nothing for -1.
	 *
	 * \param _ppbPopup The pop-up button.
	 * \param _i32Idx The index of the item, or -1.
	 */
	void														SelectPopup( NSPopUpButton * _ppbPopup, int32_t _i32Idx ) {
		const NSInteger iIdx = (_i32Idx >= 0 && _i32Idx < _ppbPopup.numberOfItems) ? NSInteger( _i32Idx ) : -1;
		if ( _ppbPopup.indexOfSelectedItem != iIdx ) { [_ppbPopup selectItemAtIndex:iIdx]; }
	}

	/**
	 * Sets the state of a check box, allowing the mixed state only while it is shown.
	 *
	 * \param _pbCheck The check box.
	 * \param _i8State The LSN_CHECK_STATE value.
	 */
	void														SetCheck( NSButton * _pbCheck, int8_t _i8State ) {
		const bool bMixed = _i8State == lsn::CWavEditorModel::LSN_CS_MIXED;
		_pbCheck.allowsMixedState = bMixed;
		const NSControlStateValue csvState = bMixed ? NSControlStateValueMixed : (_i8State == lsn::CWavEditorModel::LSN_CS_ON ? NSControlStateValueOn : NSControlStateValueOff);
		if ( _pbCheck.state != csvState ) { _pbCheck.state = csvState; }
	}

	/**
	 * Shows a message.
	 *
	 * \param _pcTitle The UTF-8 title.
	 * \param _sText The UTF-8 message.
	 * \param _bWarning Whether to show a warning (otherwise information).
	 */
	void														ShowMessage( const char * _pcTitle, const std::string &_sText, bool _bWarning ) {
		NSAlert * paAlert = [[NSAlert alloc] init];
		paAlert.alertStyle = _bWarning ? NSAlertStyleWarning : NSAlertStyleInformational;
		paAlert.messageText = Loc( _pcTitle );
		paAlert.informativeText = Loc( _sText.c_str() );
		[paAlert runModal];
	}

	/**
	 * Asks a Yes/No question.
	 *
	 * \param _pcTitle The UTF-8 title.
	 * \param _pcText The UTF-8 question.
	 * \return Returns true if Yes was pressed.
	 */
	bool														AskYesNo( const char * _pcTitle, const char * _pcText ) {
		NSAlert * paAlert = [[NSAlert alloc] init];
		paAlert.alertStyle = NSAlertStyleWarning;
		paAlert.messageText = Loc( _pcTitle );
		paAlert.informativeText = Loc( _pcText );
		[paAlert addButtonWithTitle:Ns( lsn::CPortableStrings::m_pcYes )];
		[paAlert addButtonWithTitle:Ns( lsn::CPortableStrings::m_pcNo )];
		return [paAlert runModal] == NSAlertFirstButtonReturn;
	}

}


// == LSNWavEditorFlippedView.
/**
 * Class LSNWavEditorFlippedView
 * \brief A view with a top-left origin, like the layouts.
 *
 * Description: A view with a top-left origin, like the layouts.
 */
@interface LSNWavEditorFlippedView : NSView
@end

@implementation LSNWavEditorFlippedView
/**
 * Makes the view use a top-left origin, like the layouts.
 *
 * \return Returns YES.
 */
- ( BOOL )												isFlipped { return YES; }
@end


// == LSNWavEditorItem.
/**
 * Class LSNWavEditorItem
 * \brief An item of the Files list:  a track, or a file appended to a track.
 *
 * Description: An item of the Files list:  a track (iExtension is -1), or a file appended to a track.
 */
@interface LSNWavEditorItem : NSObject {
@public
	NSInteger											m_iRow;						/**< The index of the row (track) in the list. */
	NSInteger											m_iExtension;				/**< The index of the appended file, or -1 for the track. */
	NSMutableArray<LSNWavEditorItem *> *				m_paChildren;				/**< The appended files of a track. */
}
@end

@implementation LSNWavEditorItem
@end


// == LSNWavFindLoopsDialog.
/**
 * Class LSNWavFindLoopsDialog
 * \brief The Find Loop Points dialog.
 *
 * Description: The Find Loop Points dialog:  searches the metadata of the shown track for loops and applies the end of one to the Stop Time.
 */
@interface LSNWavFindLoopsDialog : NSObject <NSWindowDelegate, NSTextFieldDelegate, NSTableViewDataSource, NSTableViewDelegate> {
	lsn::CWavEditorModel *								m_pwemModel;				/**< The model of the WAV Editor (owned by the caller). */
	NSWindow *											m_pwWindow;					/**< The window. */
	NSTextField *										m_ptfTexts[5];				/**< The texts (start, loop, loops, range, mismatches). */
	NSTextField *										m_ptfStartResult;			/**< The value of the start in seconds. */
	NSTextField *										m_ptfLoopResult;			/**< The value of the first loop point in seconds. */
	NSTableView *										m_ptvResults;				/**< The loop ranges found. */
	NSTextView *										m_ptvDetails;				/**< The details of the search or of the selected loop range. */
	NSButton *											m_pbApply;					/**< The Apply button. */
	BOOL												m_bApplied;					/**< Set when a loop range was applied. */
}
/**
 * Shows the dialog as a sheet on the WAV Editor (only the WAV Editor waits for it; the emulator stays usable).
 *
 * \param _pwemModel The model of the WAV Editor.
 * \param _pwParent The window of the WAV Editor.
 * \param _bDone Called when the sheet closes, with YES if a loop range was applied.
 */
- ( void )												beginWithModel:( lsn::CWavEditorModel * )_pwemModel parent:( NSWindow * )_pwParent completion:( void (^)( BOOL ) )_bDone;

/**
 * Closes the sheet.
 *
 * \param _mrCode The response code.
 */
- ( void )												endSheet:( NSModalResponse )_mrCode;
@end

@implementation LSNWavFindLoopsDialog

/**
 * Shows the dialog as a sheet on the WAV Editor (only the WAV Editor waits for it; the emulator stays usable).
 *
 * \param _pwemModel The model of the WAV Editor.
 * \param _pwParent The window of the WAV Editor.
 * \param _bDone Called when the sheet closes, with YES if a loop range was applied.
 */
- ( void )												beginWithModel:( lsn::CWavEditorModel * )_pwemModel parent:( NSWindow * )_pwParent completion:( void (^)( BOOL ) )_bDone {
	using namespace lsn;
	m_pwemModel = _pwemModel;
	m_bApplied = NO;
	const CGFloat fW = 640.0;
	const CGFloat fH = 520.0;
	LSNWavEditorFlippedView * pvContent = [[LSNWavEditorFlippedView alloc] initWithFrame:NSMakeRect( 0.0, 0.0, fW, fH )];

	// == The search.
	const CGFloat fInX = LSN_M * 2.0;
	const CGFloat fLabelW = 210.0;
	const CGFloat fEditW = 150.0;
	CGFloat fY = LSN_M + LSN_GROUP_TITLE;
	const char * pcLabels[] = { CPortableStrings::m_pcWeFlStart, CPortableStrings::m_pcWeFlLoop, CPortableStrings::m_pcWeFlLoops,
		CPortableStrings::m_pcWeFlRange, CPortableStrings::m_pcWeFlMismatch };
	auto & flLoops = m_pwemModel->FindLoops();
	const std::string * psTexts[] = { &flLoops.sStart, &flLoops.sLoop, &flLoops.sLoops, &flLoops.sRange, &flLoops.sMismatch };
	NSBox * pbSearch = AddGroup( pvContent, NSZeroRect, CPortableStrings::m_pcWeFlSearch );
	for ( size_t I = 0; I < std::size( m_ptfTexts ); ++I ) {
		AddLabel( pvContent, NSMakeRect( fInX, fY, fLabelW, LSN_EDIT_H ), pcLabels[I] );
		m_ptfTexts[I] = AddEdit( pvContent, NSMakeRect( fInX + fLabelW, fY, fEditW, LSN_EDIT_H ), self, LSN_FL_TEXT + NSInteger( I ) );
		m_ptfTexts[I].stringValue = Ns( (*psTexts[I]) );
		fY += LSN_ROW_H;
	}
	const CGFloat fResultX = fInX + fLabelW + fEditW + 8.0;
	m_ptfStartResult = AddLabel( pvContent, NSMakeRect( fResultX, LSN_M + LSN_GROUP_TITLE, fW - LSN_M * 2.0 - fResultX, LSN_EDIT_H ), "" );
	m_ptfLoopResult = AddLabel( pvContent, NSMakeRect( fResultX, LSN_M + LSN_GROUP_TITLE + LSN_ROW_H, fW - LSN_M * 2.0 - fResultX, LSN_EDIT_H ), "" );
	NSButton * pbFind = AddButton( pvContent, NSMakeRect( fW - LSN_M * 2.0 - 100.0, fY - LSN_ROW_H - 1.0, 100.0, LSN_BUTTON_H ), CPortableStrings::m_pcWeFlFind, self, LSN_FL_FIND );
	pbFind.keyEquivalent = @"\r";
	pbFind.autoresizingMask = NSViewMinXMargin | NSViewMaxYMargin;
	pbSearch.frame = NSMakeRect( LSN_M, LSN_M, fW - LSN_M * 2.0, fY + 4.0 - LSN_M );
	pbSearch.autoresizingMask = NSViewWidthSizable | NSViewMaxYMargin;
	fY += 4.0 + 8.0;

	// == The results.
	const CGFloat fButtonsY = fH - LSN_M - LSN_BUTTON_H;
	const CGFloat fResultsTop = fY;
	const CGFloat fResultsBottom = fButtonsY - LSN_M;
	NSBox * pbResults = AddGroup( pvContent, NSMakeRect( LSN_M, fResultsTop, fW - LSN_M * 2.0, fResultsBottom - fResultsTop ), CPortableStrings::m_pcWeFlResults );
	pbResults.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
	const CGFloat fDetailsH = 84.0;
	const CGFloat fListY = fResultsTop + LSN_GROUP_TITLE;
	const CGFloat fListH = fResultsBottom - LSN_M - fDetailsH - 8.0 - fListY;
	NSScrollView * psvList = [[NSScrollView alloc] initWithFrame:NSMakeRect( fInX, fListY, fW - fInX * 2.0, fListH )];
	psvList.hasVerticalScroller = YES;
	psvList.hasHorizontalScroller = YES;
	psvList.borderType = NSBezelBorder;
	psvList.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
	m_ptvResults = [[NSTableView alloc] initWithFrame:psvList.bounds];
	NSTableColumn * ptcColumn = [[NSTableColumn alloc] initWithIdentifier:@"0"];
	ptcColumn.width = 1200.0;
	ptcColumn.editable = NO;
	[m_ptvResults addTableColumn:ptcColumn];
	m_ptvResults.headerView = nil;
	m_ptvResults.columnAutoresizingStyle = NSTableViewNoColumnAutoresizing;
	m_ptvResults.dataSource = self;
	m_ptvResults.delegate = self;
	m_ptvResults.target = self;
	m_ptvResults.doubleAction = @selector( doubleClick: );
	psvList.documentView = m_ptvResults;
	[pvContent addSubview:psvList];

	NSScrollView * psvDetails = [[NSScrollView alloc] initWithFrame:NSMakeRect( fInX, fListY + fListH + 8.0, fW - fInX * 2.0, fDetailsH )];
	psvDetails.hasVerticalScroller = YES;
	psvDetails.borderType = NSBezelBorder;
	psvDetails.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
	const NSSize sContent = [NSScrollView contentSizeForFrameSize:psvDetails.frame.size horizontalScrollerClass:nil verticalScrollerClass:[NSScroller class]
		borderType:NSBezelBorder controlSize:NSControlSizeRegular scrollerStyle:NSScrollerStyleLegacy];
	m_ptvDetails = [[NSTextView alloc] initWithFrame:NSMakeRect( 0.0, 0.0, sContent.width, sContent.height )];
	m_ptvDetails.minSize = NSMakeSize( 0.0, sContent.height );
	m_ptvDetails.maxSize = NSMakeSize( CGFLOAT_MAX, CGFLOAT_MAX );
	m_ptvDetails.verticallyResizable = YES;
	m_ptvDetails.horizontallyResizable = NO;
	m_ptvDetails.autoresizingMask = NSViewWidthSizable;
	m_ptvDetails.textContainer.widthTracksTextView = YES;
	m_ptvDetails.editable = NO;
	m_ptvDetails.selectable = YES;
	m_ptvDetails.richText = NO;
	psvDetails.documentView = m_ptvDetails;
	[pvContent addSubview:psvDetails];

	// == Apply and Close.
	m_pbApply = AddButton( pvContent, NSMakeRect( fW - LSN_M - 100.0 * 2.0 - LSN_M, fButtonsY, 100.0, LSN_BUTTON_H ), CPortableStrings::m_pcWeFlApply, self, LSN_FL_APPLY );
	m_pbApply.autoresizingMask = NSViewMinXMargin | NSViewMinYMargin;
	m_pbApply.enabled = NO;
	NSButton * pbClose = AddButton( pvContent, NSMakeRect( fW - LSN_M - 100.0, fButtonsY, 100.0, LSN_BUTTON_H ), CPortableStrings::m_pcWeGenClose, self, LSN_FL_CLOSE );
	pbClose.keyEquivalent = @"\033";
	pbClose.autoresizingMask = NSViewMinXMargin | NSViewMinYMargin;

	[self updateResults];
	m_pwWindow = MakeWindow( CPortableStrings::m_pcWeFindLoops, NSMakeSize( fW, fH ), pvContent, true );
	m_pwWindow.contentMinSize = NSMakeSize( fW, 420.0 );
	m_pwWindow.delegate = self;
	[m_pwWindow makeFirstResponder:m_ptfTexts[0]];
	[_pwParent beginSheet:m_pwWindow completionHandler:^( NSModalResponse ) {
		[self->m_pwWindow orderOut:nil];
		if ( _bDone ) { _bDone( self->m_bApplied ); }
	}];
}

/**
 * Closes the sheet.
 *
 * \param _mrCode The response code.
 */
- ( void )												endSheet:( NSModalResponse )_mrCode {
	NSWindow * pwParent = m_pwWindow.sheetParent;
	if ( pwParent ) { [pwParent endSheet:m_pwWindow returnCode:_mrCode]; }
	else { [m_pwWindow orderOut:nil]; }
}

/**
 * Updates the values in seconds shown beside the start and first loop point.
 */
- ( void )												updateResults {
	using namespace lsn;
	SetText( m_ptfStartResult, CWavEditorModel::FindLoopsSeconds( Str( m_ptfTexts[0].stringValue ) ) );
	SetText( m_ptfLoopResult, CWavEditorModel::FindLoopsSeconds( Str( m_ptfTexts[1].stringValue ) ) );
}

/**
 * Stores the texts in the model (so they are kept for the next search) and updates the values in seconds.
 *
 * \param _nNotification The notification.
 */
- ( void )												controlTextDidChange:( NSNotification * )_nNotification {
	auto & flLoops = m_pwemModel->FindLoops();
	std::string * psTexts[] = { &flLoops.sStart, &flLoops.sLoop, &flLoops.sLoops, &flLoops.sRange, &flLoops.sMismatch };
	for ( size_t I = 0; I < std::size( m_ptfTexts ); ++I ) {
		if ( _nNotification.object == m_ptfTexts[I] ) {
			try {
				(*psTexts[I]) = Str( m_ptfTexts[I].stringValue );
			}
			catch ( ... ) {}
		}
	}
	[self updateResults];
}

/**
 * Searches for loops and lists them.
 */
- ( void )												find {
	using namespace lsn;
	std::string sError;
	int32_t i32Field = -1;
	const std::string sSummary = m_pwemModel->FindLoopsSearch( sError, i32Field );
	[m_ptvResults reloadData];
	m_pbApply.enabled = NO;
	if ( sError.size() ) {
		m_ptvDetails.string = @"";
		ShowMessage( CPortableStrings::m_pcError, sError, true );
		if ( i32Field >= 0 && size_t( i32Field ) < std::size( m_ptfTexts ) ) {
			[m_pwWindow makeFirstResponder:m_ptfTexts[i32Field]];
			[m_ptfTexts[i32Field] selectText:nil];
		}
		return;
	}
	m_ptvDetails.string = Loc( sSummary.c_str() );
}

/**
 * Applies the selected loop range and closes the dialog.
 */
- ( void )												apply {
	const NSInteger iRow = m_ptvResults.selectedRow;
	if ( iRow < 0 || size_t( iRow ) >= m_pwemModel->FindLoops().vResults.size() ) { return; }
	m_pwemModel->FindLoopsApply( size_t( iRow ) );
	m_bApplied = YES;
	[self endSheet:NSModalResponseOK];
}

/**
 * Gets the number of loop ranges found.
 *
 * \param _ptvView The table view.
 * \return Returns the number of loop ranges.
 */
- ( NSInteger )											numberOfRowsInTableView:( NSTableView * )_ptvView {
	return NSInteger( m_pwemModel->FindLoops().vResults.size() );
}

/**
 * Gets the text of a loop range.
 *
 * \param _ptvView The table view.
 * \param _ptcColumn The column.
 * \param _iRow The row.
 * \return Returns the text of the loop range.
 */
- ( id )												tableView:( NSTableView * )_ptvView objectValueForTableColumn:( NSTableColumn * )_ptcColumn row:( NSInteger )_iRow {
	return Ns( m_pwemModel->FindLoopsResult( size_t( _iRow ) ) );
}

/**
 * Shows the details of the selected loop range.
 *
 * \param _nNotification The notification.
 */
- ( void )												tableViewSelectionDidChange:( NSNotification * )_nNotification {
	const NSInteger iRow = m_ptvResults.selectedRow;
	m_pbApply.enabled = iRow >= 0;
	if ( iRow >= 0 ) { m_ptvDetails.string = Ns( m_pwemModel->FindLoopsDetails( size_t( iRow ) ) ); }
}

/**
 * Applies a loop range when it is double-clicked.
 *
 * \param _pSender The table view.
 */
- ( void )												doubleClick:( id )_pSender {
	if ( m_ptvResults.clickedRow >= 0 ) { [self apply]; }
}

/**
 * Handles the buttons.
 *
 * \param _pSender The button.
 */
- ( void )												control:( id )_pSender {
	switch ( [_pSender tag] ) {
		case LSN_FL_FIND : { [self find]; break; }
		case LSN_FL_APPLY : { [self apply]; break; }
		case LSN_FL_CLOSE : { [self endSheet:NSModalResponseCancel]; break; }
		default : {}
	}
}

/**
 * Closes the dialog.
 *
 * \param _pwSender The window.
 * \return Returns NO (the sheet is ended instead).
 */
- ( BOOL )												windowShouldClose:( NSWindow * )_pwSender {
	[self endSheet:NSModalResponseCancel];
	return NO;
}

@end


// == LSNWavEditorDialog.
/**
 * Class LSNWavEditorDialog
 * \brief The WAV Editor dialog.
 *
 * Description: The WAV Editor dialog:  the Files list beside the Sequencing, File Settings, and Output pages.
 */
@interface LSNWavEditorDialog : NSObject <NSWindowDelegate, NSTextFieldDelegate, NSOutlineViewDataSource, NSOutlineViewDelegate, NSMenuDelegate,
	NSComboBoxDataSource, NSComboBoxDelegate> {
	lsn::CWavEditorModel								m_wemModel;					/**< The model of the dialog. */
	NSWindow *											m_pwWindow;					/**< The window. */
	NSTabView *											m_ptvPages;					/**< The Sequencing, File Settings, and Output pages. */
	NSOutlineView *										m_povFiles;					/**< The Files list. */
	NSMutableArray<LSNWavEditorItem *> *				m_paItems;					/**< The items of the tracks in the Files list. */
	std::vector<lsn::CWavEditorModel::LSN_FILE_ROW>		m_vRows;					/**< The rows of the Files list. */
	std::set<uint32_t>									m_sExpanded;				/**< The IDs of the expanded tracks. */
	NSMutableArray<NSButton *> *						m_paSelectionButtons;		/**< The buttons that need a selection. */

	NSTextField *										m_ptfSeqTitle;				/**< The title of the Sequencing page. */
	NSTextField *										m_ptfSeqText[lsn::CWavEditorModel::LSN_SQT_TOTAL];	/**< The Sequencing texts. */
	NSComboBox *										m_pcbSeqCombo[lsn::CWavEditorModel::LSN_SQC_TOTAL];	/**< The metadata combo boxes. */
	NSButton *											m_pbStartMod[3];			/**< The start-modifier radio buttons. */
	NSButton *											m_pbStopMod[3];				/**< The stop-modifier radio buttons. */
	NSButton *											m_pbLoop;					/**< The Loop radio button. */
	NSButton *											m_pbOneShot;				/**< The One-Shot radio button. */
	NSButton *											m_pbFindLoops;				/**< The Find Loop Points button. */
	NSMutableArray<NSView *> *							m_paLoopViews;				/**< The views shown only for looping tracks. */
	NSTextField *										m_ptfDescription;			/**< The description of the track. */

	NSTextField *										m_ptfSetTitle;				/**< The title of the File Settings page. */
	NSTextField *										m_ptfSetText[lsn::CWavEditorModel::LSN_STT_TOTAL];	/**< The File Settings texts. */
	NSPopUpButton *										m_ppbSetCombo[lsn::CWavEditorModel::LSN_STC_TOTAL];	/**< The File Settings pop-up buttons. */
	NSButton *											m_pbSetCheck[lsn::CWavEditorModel::LSN_STK_TOTAL];	/**< The File Settings check boxes. */

	NSTextField *										m_ptfOutText[lsn::CWavEditorModel::LSN_OT_TOTAL];	/**< The Output texts. */
	NSPopUpButton *										m_ppbOutCombo[lsn::CWavEditorModel::LSN_OC_TOTAL];	/**< The Output pop-up buttons. */
	NSButton *											m_pbOutCheck[lsn::CWavEditorModel::LSN_OK_TOTAL];	/**< The Output check boxes. */
	NSButton *											m_pbVolMode[3];				/**< The master-volume radio buttons. */

	BOOL												m_bSyncing;					/**< Set while the controls are updated from the model. */
	lsn::LSN_WAV_EDITOR_WINDOW_OPTIONS *				m_pwewoTarget;				/**< Receives the window options when the window closes. */
	std::function<void ()>								m_fClosed;					/**< Called after the window closes. */
}
/**
 * Shows the dialog (modeless:  the emulator stays usable while it is open).
 *
 * \param _wewoOptions The window options, read now and updated when the window closes (must outlive the window).
 * \param _pCharFolder The folder of the saved characteristics.
 * \param _fClosed Called after the window closes and _wewoOptions has been updated.
 */
- ( void )												showWithOptions:( lsn::LSN_WAV_EDITOR_WINDOW_OPTIONS & )_wewoOptions charFolder:( const std::filesystem::path & )_pCharFolder
	closed:( const std::function<void ()> & )_fClosed;

/**
 * Stores the window options and closes the window.
 */
- ( void )												close;

/**
 * Brings the window to the front.
 */
- ( void )												bringToFront;
@end

/** The open WAV Editor (only 1 is open at a time); keeps it alive while its window is open. */
static LSNWavEditorDialog * g_pwedOpen = nil;

@implementation LSNWavEditorDialog

/**
 * Shows the dialog (modeless:  the emulator stays usable while it is open).
 *
 * \param _wewoOptions The window options, read now and updated when the window closes (must outlive the window).
 * \param _pCharFolder The folder of the saved characteristics.
 * \param _fClosed Called after the window closes and _wewoOptions has been updated.
 */
- ( void )												showWithOptions:( lsn::LSN_WAV_EDITOR_WINDOW_OPTIONS & )_wewoOptions charFolder:( const std::filesystem::path & )_pCharFolder
	closed:( const std::function<void ()> & )_fClosed {
	using namespace lsn;
	m_pwewoTarget = &_wewoOptions;
	m_fClosed = _fClosed;
	m_wemModel.Init( _wewoOptions, _pCharFolder );
	m_paItems = [NSMutableArray array];
	m_paSelectionButtons = [NSMutableArray array];
	m_paLoopViews = [NSMutableArray array];

	// == The pages (built first; their size sets the size of the window).
	NSView * pvSeq = [self buildSequencingPage];
	NSView * pvSet = [self buildSettingsPage];
	NSView * pvOut = [self buildOutputPage];
	const CGFloat fTabsX = LSN_M + LSN_FILES_W + LSN_M;
	const CGFloat fTabsY = LSN_M + LSN_BUTTON_H + LSN_M;
	LSNWavEditorFlippedView * pvContent = [[LSNWavEditorFlippedView alloc] initWithFrame:NSMakeRect( 0.0, 0.0, 2000.0, 2000.0 )];
	m_ptvPages = Tabs( pvContent, NSMakePoint( fTabsX, fTabsY ), { pvSeq, pvSet, pvOut },
		{ CPortableStrings::m_pcWeSequencing, CPortableStrings::m_pcWeFileSettings, CPortableStrings::m_pcWeOutput }, int( LSN_PAGE_W ), int( LSN_PAGE_H ) );
	const CGFloat fW = fTabsX + m_ptvPages.frame.size.width + LSN_M;
	const CGFloat fButtonsY = fTabsY + m_ptvPages.frame.size.height + LSN_M;
	const CGFloat fH = fButtonsY + LSN_BUTTON_H + LSN_M;
	[pvContent setFrameSize:NSMakeSize( fW, fH )];

	// == The toolbar.
	{
		CGFloat fX = LSN_M;
		const struct {
			const char *								pcText;
			NSInteger									iTag;
			CGFloat										fW;
			CGFloat										fGapAfter;
			const char *								pcTip;
			bool										bNeedsSelection;
		} sTools[] = {
			{ CPortableStrings::m_pcWeLoad, LSN_WT_LOAD_PROJECT, 70.0, 4.0, nullptr, false },
			{ CPortableStrings::m_pcWeSave, LSN_WT_SAVE_PROJECT, 70.0, 16.0, nullptr, false },
			{ CPortableStrings::m_pcWeAddWav, LSN_WT_ADD_WAV, 120.0, 4.0, CPortableStrings::m_pcWeTtLoadWav, false },
			{ CPortableStrings::m_pcWeRemove, LSN_WT_REMOVE, 84.0, 4.0, CPortableStrings::m_pcWeTtRemove, true },
			{ CPortableStrings::m_pcWeMoveUp, LSN_WT_MOVE_UP, 84.0, 4.0, CPortableStrings::m_pcWeTtMoveUp, true },
			{ CPortableStrings::m_pcWeMoveDown, LSN_WT_MOVE_DOWN, 96.0, 4.0, CPortableStrings::m_pcWeTtMoveDown, true },
		};
		for ( const auto & tThis : sTools ) {
			NSButton * pbButton = AddButton( pvContent, NSMakeRect( fX, LSN_M, tThis.fW, LSN_BUTTON_H ), tThis.pcText, self, tThis.iTag, tThis.pcTip );
			if ( tThis.bNeedsSelection ) { [m_paSelectionButtons addObject:pbButton]; }
			fX += tThis.fW + tThis.fGapAfter;
		}
	}

	// == The Files group.
	{
		const CGFloat fBoxH = m_ptvPages.frame.size.height;
		NSBox * pbFiles = AddGroup( pvContent, NSMakeRect( LSN_M, fTabsY, LSN_FILES_W, fBoxH ), CPortableStrings::m_pcWeFiles );
		const CGFloat fInX = LSN_M * 2.0;
		const CGFloat fInW = LSN_FILES_W - LSN_M * 2.0;
		const CGFloat fButtonsBottom = fTabsY + fBoxH - LSN_M;
		const CGFloat fRow2Y = fButtonsBottom - LSN_BUTTON_H;
		const CGFloat fRow1Y = fRow2Y - 4.0 - LSN_BUTTON_H;
		const CGFloat fListY = fTabsY + LSN_GROUP_TITLE;
		NSScrollView * psvFiles = [[NSScrollView alloc] initWithFrame:NSMakeRect( fInX, fListY, fInW, fRow1Y - 8.0 - fListY )];
		psvFiles.hasVerticalScroller = YES;
		psvFiles.hasHorizontalScroller = YES;
		psvFiles.borderType = NSBezelBorder;
		psvFiles.toolTip = Loc( CPortableStrings::m_pcWeTtTreeview );
		m_povFiles = [[NSOutlineView alloc] initWithFrame:psvFiles.bounds];
		NSTableColumn * ptcFiles = [[NSTableColumn alloc] initWithIdentifier:@"0"];
		ptcFiles.title = Loc( CPortableStrings::m_pcWeFiles );
		ptcFiles.width = 160.0;
		ptcFiles.editable = NO;
		ptcFiles.resizingMask = NSTableColumnUserResizingMask;
		NSTableColumn * ptcDetails = [[NSTableColumn alloc] initWithIdentifier:@"1"];
		ptcDetails.title = Loc( CPortableStrings::m_pcPatchDetails );
		ptcDetails.width = 400.0;
		ptcDetails.editable = NO;
		ptcDetails.resizingMask = NSTableColumnUserResizingMask;
		[m_povFiles addTableColumn:ptcFiles];
		[m_povFiles addTableColumn:ptcDetails];
		m_povFiles.outlineTableColumn = ptcFiles;
		m_povFiles.columnAutoresizingStyle = NSTableViewNoColumnAutoresizing;
		m_povFiles.allowsMultipleSelection = YES;
		m_povFiles.dataSource = self;
		m_povFiles.delegate = self;

		NSMenu * pmContext = [[NSMenu alloc] initWithTitle:@""];
		pmContext.autoenablesItems = NO;
		pmContext.delegate = self;
		const struct {
			const char *								pcText;
			NSInteger									iTag;
		} sItems[] = {
			{ CPortableStrings::m_pcWeAddWav, LSN_WT_ADD_WAV },
			{ CPortableStrings::m_pcWeAddMetadata, LSN_WT_ADD_METADATA },
			{ CPortableStrings::m_pcWeRemove, LSN_WT_REMOVE },
			{ CPortableStrings::m_pcWeMoveUp, LSN_WT_MOVE_UP },
			{ CPortableStrings::m_pcWeMoveDown, LSN_WT_MOVE_DOWN },
			{ nullptr, 0 },
			{ CPortableStrings::m_pcWeSelectAll, LSN_WT_SELECT_ALL },
			{ nullptr, 0 },
			{ CPortableStrings::m_pcPatchExpandSelected, LSN_WT_EXPAND_SELECTED },
			{ CPortableStrings::m_pcPatchExpandAll, LSN_WT_EXPAND_ALL },
			{ CPortableStrings::m_pcPatchCollapseSelected, LSN_WT_COLLAPSE_SELECTED },
			{ CPortableStrings::m_pcPatchCollapseAll, LSN_WT_COLLAPSE_ALL },
		};
		for ( const auto & sThis : sItems ) {
			if ( !sThis.pcText ) {
				[pmContext addItem:[NSMenuItem separatorItem]];
				continue;
			}
			NSMenuItem * pmiItem = [pmContext addItemWithTitle:Loc( sThis.pcText ) action:@selector( control: ) keyEquivalent:@""];
			pmiItem.target = self;
			pmiItem.tag = sThis.iTag;
		}
		m_povFiles.menu = pmContext;
		psvFiles.documentView = m_povFiles;
		[pvContent addSubview:psvFiles];

		// The buttons below the list.
		const CGFloat fHalfW = (fInW - 8.0) / 2.0;
		AddButton( pvContent, NSMakeRect( fInX, fRow1Y, fHalfW, LSN_BUTTON_H ), CPortableStrings::m_pcWeAddWav, self, LSN_WT_ADD_WAV, CPortableStrings::m_pcWeTtLoadWav );
		NSButton * pbMeta = AddButton( pvContent, NSMakeRect( fInX + fHalfW + 8.0, fRow1Y, fHalfW, LSN_BUTTON_H ), CPortableStrings::m_pcWeAddMetadata, self, LSN_WT_ADD_METADATA, CPortableStrings::m_pcWeTtLoadMeta );
		const CGFloat fThirdW = (fInW - 16.0) / 3.0;
		NSButton * pbRemove = AddButton( pvContent, NSMakeRect( fInX, fRow2Y, fThirdW, LSN_BUTTON_H ), CPortableStrings::m_pcWeRemove, self, LSN_WT_REMOVE, CPortableStrings::m_pcWeTtRemove );
		NSButton * pbUp = AddButton( pvContent, NSMakeRect( fInX + fThirdW + 8.0, fRow2Y, fThirdW, LSN_BUTTON_H ), CPortableStrings::m_pcWeMoveUp, self, LSN_WT_MOVE_UP, CPortableStrings::m_pcWeTtMoveUp );
		NSButton * pbDown = AddButton( pvContent, NSMakeRect( fInX + (fThirdW + 8.0) * 2.0, fRow2Y, fThirdW, LSN_BUTTON_H ), CPortableStrings::m_pcWeMoveDown, self, LSN_WT_MOVE_DOWN, CPortableStrings::m_pcWeTtMoveDown );
		[m_paSelectionButtons addObjectsFromArray:@[ pbMeta, pbRemove, pbUp, pbDown ]];
	}

	// == Export All and Close.
	NSButton * pbExport = AddButton( pvContent, NSMakeRect( fW - LSN_M - 100.0 - LSN_M - 120.0, fButtonsY, 120.0, LSN_BUTTON_H ), CPortableStrings::m_pcWeExportAll, self, LSN_WT_EXPORT );
	NSButton * pbClose = AddButton( pvContent, NSMakeRect( fW - LSN_M - 100.0, fButtonsY, 100.0, LSN_BUTTON_H ), CPortableStrings::m_pcWeGenClose, self, LSN_WT_CLOSE );
	pbClose.keyEquivalent = @"\033";

	m_pwWindow = MakeWindow( CPortableStrings::m_pcWeWavEditor, NSMakeSize( fW, fH ), pvContent, false );
	m_pwWindow.delegate = self;
	[self reloadFiles];
	[m_pwWindow makeFirstResponder:m_povFiles];
	[m_pwWindow makeKeyAndOrderFront:nil];
}

/**
 * Builds the Sequencing page.
 *
 * \return Returns the page.
 */
- ( NSView * )											buildSequencingPage {
	using namespace lsn;
	LSNWavEditorFlippedView * pvPage = [[LSNWavEditorFlippedView alloc] initWithFrame:NSMakeRect( 0.0, 0.0, LSN_PAGE_W, LSN_PAGE_H )];
	const CGFloat fBoxX = 8.0;
	const CGFloat fBoxW = LSN_PAGE_W - 16.0;
	const CGFloat fInX = fBoxX + LSN_M;
	const CGFloat fInW = fBoxW - LSN_M * 2.0;
	const CGFloat fLabelW = 100.0;
	const CGFloat fComboW = 330.0;
	CGFloat fY = 6.0;
	m_ptfSeqTitle = AddLabel( pvPage, NSMakeRect( fBoxX, fY, fBoxW, 20.0 ), "" );
	m_ptfSeqTitle.font = [NSFont boldSystemFontOfSize:0.0];
	fY += 26.0;

	auto aTimeRow = [&]( CWavEditorModel::LSN_SEQ_COMBOS _sqcCombo, CWavEditorModel::LSN_SEQ_TEXTS _sqtText, const char * _pcLabel, const char * _pcTip ) {
		AddLabel( pvPage, NSMakeRect( fInX, fY, fLabelW, LSN_EDIT_H ), _pcLabel );
		NSComboBox * pcbCombo = [[NSComboBox alloc] initWithFrame:NSMakeRect( fInX + fLabelW, fY - 1.0, fComboW, 26.0 )];
		pcbCombo.usesDataSource = YES;
		pcbCombo.dataSource = self;
		pcbCombo.delegate = self;
		pcbCombo.editable = NO;
		pcbCombo.numberOfVisibleItems = 20;
		pcbCombo.tag = LSN_WT_SEQ_COMBO + _sqcCombo;
		pcbCombo.toolTip = Loc( CPortableStrings::m_pcWeTtTimeCombo );
		[pvPage addSubview:pcbCombo];
		self->m_pcbSeqCombo[_sqcCombo] = pcbCombo;
		const CGFloat fEditX = fInX + fLabelW + fComboW + 8.0;
		self->m_ptfSeqText[_sqtText] = AddEdit( pvPage, NSMakeRect( fEditX, fY, fInX + fInW - fEditX, LSN_EDIT_H ), self, LSN_WT_SEQ_TEXT + _sqtText, _pcTip );
		fY += LSN_ROW_H;
	};
	const CGFloat fModW[3] = { 110.0, 150.0, fInW - 110.0 - 150.0 - 16.0 };

	// == Track Start.
	NSBox * pbRange = AddGroup( pvPage, NSZeroRect, CPortableStrings::m_pcWeRange );
	const CGFloat fRangeY = fY;
	fY += LSN_GROUP_TITLE;
	aTimeRow( CWavEditorModel::LSN_SQC_START, CWavEditorModel::LSN_SQT_START, CPortableStrings::m_pcWeStartTime, CPortableStrings::m_pcWeTtStartTime );
	{
		const char * pcTexts[3] = { CPortableStrings::m_pcWeExactTime, CPortableStrings::m_pcWeMinusOne, CPortableStrings::m_pcWeStartSnap };
		const char * pcTips[3] = { CPortableStrings::m_pcWeTtExactTime, CPortableStrings::m_pcWeTtStartMinusOne, CPortableStrings::m_pcWeTtStartSnap };
		CGFloat fX = fInX;
		for ( size_t I = 0; I < 3; ++I ) {
			m_pbStartMod[I] = AddRadio( pvPage, NSMakeRect( fX, fY, fModW[I], LSN_EDIT_H ), pcTexts[I], self, @selector( startMod: ), NSInteger( I ), pcTips[I] );
			fX += fModW[I] + 8.0;
		}
		fY += LSN_ROW_H;
	}
	pbRange.frame = NSMakeRect( fBoxX, fRangeY, fBoxW, fY + 4.0 - fRangeY );
	fY += 4.0 + 8.0;

	// == Looping/One-Shot.
	NSBox * pbLoops = AddGroup( pvPage, NSZeroRect, CPortableStrings::m_pcWeLoops );
	const CGFloat fLoopsY = fY;
	fY += LSN_GROUP_TITLE;
	m_pbLoop = AddRadio( pvPage, NSMakeRect( fInX, fY, 110.0, LSN_EDIT_H ), CPortableStrings::m_pcWeLoop, self, @selector( loopMode: ), 1, CPortableStrings::m_pcWeTtLooping );
	m_pbOneShot = AddRadio( pvPage, NSMakeRect( fInX + 118.0, fY, 150.0, LSN_EDIT_H ), CPortableStrings::m_pcWeOneShot, self, @selector( loopMode: ), 0, CPortableStrings::m_pcWeTtOneShot );
	m_pbFindLoops = AddButton( pvPage, NSMakeRect( fInX + fInW - 160.0, fY - 1.0, 160.0, LSN_BUTTON_H ), CPortableStrings::m_pcWeFindLoops, self, LSN_WT_FIND_LOOPS );
	fY += LSN_ROW_H;
	aTimeRow( CWavEditorModel::LSN_SQC_STOP, CWavEditorModel::LSN_SQT_STOP, CPortableStrings::m_pcWeStopTime, CPortableStrings::m_pcWeTtEndTime );
	{
		// The stop modifiers (one-shot tracks) and the pre-fade and fade durations (looping tracks) share a row.
		const char * pcTexts[3] = { CPortableStrings::m_pcWeExactTime, CPortableStrings::m_pcWePlusOne, CPortableStrings::m_pcWeStopSnap };
		const char * pcTips[3] = { CPortableStrings::m_pcWeTtExactTime, CPortableStrings::m_pcWeTtStopPlusOne, CPortableStrings::m_pcWeTtStopSnap };
		CGFloat fX = fInX;
		for ( size_t I = 0; I < 3; ++I ) {
			m_pbStopMod[I] = AddRadio( pvPage, NSMakeRect( fX, fY, fModW[I], LSN_EDIT_H ), pcTexts[I], self, @selector( stopMod: ), NSInteger( I ), pcTips[I] );
			fX += fModW[I] + 8.0;
		}
		const CGFloat fHalfW = (fInW - 16.0) / 2.0;
		const struct {
			const char *								pcLabel;
			CWavEditorModel::LSN_SEQ_TEXTS				sqtText;
			const char *								pcTip;
		} sFields[] = {
			{ CPortableStrings::m_pcWeDelay, CWavEditorModel::LSN_SQT_PRE_FADE, CPortableStrings::m_pcWeTtPrefade },
			{ CPortableStrings::m_pcWeFadeTime, CWavEditorModel::LSN_SQT_FADE, CPortableStrings::m_pcWeTtFade },
		};
		fX = fInX;
		for ( const auto & fThis : sFields ) {
			NSTextField * ptfLabel = AddLabel( pvPage, NSMakeRect( fX, fY, fLabelW, LSN_EDIT_H ), fThis.pcLabel );
			m_ptfSeqText[fThis.sqtText] = AddEdit( pvPage, NSMakeRect( fX + fLabelW, fY, fHalfW - fLabelW - 70.0, LSN_EDIT_H ), self, LSN_WT_SEQ_TEXT + fThis.sqtText, fThis.pcTip );
			NSTextField * ptfSeconds = AddLabel( pvPage, NSMakeRect( fX + fHalfW - 64.0, fY, 64.0, LSN_EDIT_H ), CPortableStrings::m_pcWeSeconds );
			[m_paLoopViews addObjectsFromArray:@[ ptfLabel, m_ptfSeqText[fThis.sqtText], ptfSeconds ]];
			fX += fHalfW + 16.0;
		}
		fY += LSN_ROW_H;
	}
	m_ptfDescription = [NSTextField wrappingLabelWithString:@""];
	m_ptfDescription.frame = NSMakeRect( fInX, fY + 2.0, fInW, 52.0 );
	[pvPage addSubview:m_ptfDescription];
	fY += 58.0;
	pbLoops.frame = NSMakeRect( fBoxX, fLoopsY, fBoxW, fY + 4.0 - fLoopsY );
	fY += 4.0 + 8.0;

	// == Silence.
	NSBox * pbSilence = AddGroup( pvPage, NSZeroRect, CPortableStrings::m_pcWeSilences );
	const CGFloat fSilenceY = fY;
	fY += LSN_GROUP_TITLE;
	{
		const CGFloat fHalfW = (fInW - 16.0) / 2.0;
		const CGFloat fSilLabelW = 120.0;
		const struct {
			const char *								pcLabel;
			CWavEditorModel::LSN_SEQ_TEXTS				sqtText;
			const char *								pcTip;
		} sFields[] = {
			{ CPortableStrings::m_pcWeOpeningSil, CWavEditorModel::LSN_SQT_OPEN_SILENCE, CPortableStrings::m_pcWeTtOpeningSilence },
			{ CPortableStrings::m_pcWeTrail, CWavEditorModel::LSN_SQT_TRAIL_SILENCE, CPortableStrings::m_pcWeTtTrailingSilence },
		};
		CGFloat fX = fInX;
		for ( const auto & fThis : sFields ) {
			AddLabel( pvPage, NSMakeRect( fX, fY, fSilLabelW, LSN_EDIT_H ), fThis.pcLabel );
			m_ptfSeqText[fThis.sqtText] = AddEdit( pvPage, NSMakeRect( fX + fSilLabelW, fY, fHalfW - fSilLabelW - 70.0, LSN_EDIT_H ), self, LSN_WT_SEQ_TEXT + fThis.sqtText, fThis.pcTip );
			AddLabel( pvPage, NSMakeRect( fX + fHalfW - 64.0, fY, 64.0, LSN_EDIT_H ), CPortableStrings::m_pcWeSeconds );
			fX += fHalfW + 16.0;
		}
		fY += LSN_ROW_H;
	}
	pbSilence.frame = NSMakeRect( fBoxX, fSilenceY, fBoxW, fY + 4.0 - fSilenceY );
	return pvPage;
}

/**
 * Builds the File Settings page.
 *
 * \return Returns the page.
 */
- ( NSView * )											buildSettingsPage {
	using namespace lsn;
	LSNWavEditorFlippedView * pvPage = [[LSNWavEditorFlippedView alloc] initWithFrame:NSMakeRect( 0.0, 0.0, LSN_PAGE_W, LSN_PAGE_H )];
	const CGFloat fBoxX = 8.0;
	const CGFloat fBoxW = LSN_PAGE_W - 16.0;
	CGFloat fY = 6.0;
	m_ptfSetTitle = AddLabel( pvPage, NSMakeRect( fBoxX, fY, fBoxW, 20.0 ), "" );
	m_ptfSetTitle.font = [NSFont boldSystemFontOfSize:0.0];
	fY += 26.0;

	// == File Data and Metadata, side by side.
	const CGFloat fColW = (fBoxW - 8.0) / 2.0;
	const CGFloat fColLabelW = 116.0;
	const CGFloat fTopBoxH = LSN_GROUP_TITLE + LSN_ROW_H * 5.0 + 4.0;
	AddGroup( pvPage, NSMakeRect( fBoxX, fY, fColW, fTopBoxH ), CPortableStrings::m_pcWeFileData );
	AddGroup( pvPage, NSMakeRect( fBoxX + fColW + 8.0, fY, fColW, fTopBoxH ), CPortableStrings::m_pcWeMetadata );
	{
		const CGFloat fInX = fBoxX + LSN_M;
		const CGFloat fInW = fColW - LSN_M * 2.0;
		CGFloat fRowY = fY + LSN_GROUP_TITLE;
		const struct {
			const char *								pcLabel;
			CWavEditorModel::LSN_SET_TEXTS				sttText;
			const char *								pcTip;
		} sLeft[] = {
			{ CPortableStrings::m_pcWeTrackTitle, CWavEditorModel::LSN_STT_TITLE, CPortableStrings::m_pcWeTtTitle },
			{ CPortableStrings::m_pcWeFileNamePrefix, CWavEditorModel::LSN_STT_PREFIX, CPortableStrings::m_pcWeTtPrefix },
			{ CPortableStrings::m_pcWeFileNamePostfix, CWavEditorModel::LSN_STT_POSTFIX, CPortableStrings::m_pcWeTtPostfix },
		}, sRight[] = {
			{ CPortableStrings::m_pcWeArtist, CWavEditorModel::LSN_STT_ARTIST, CPortableStrings::m_pcWeTtArtist },
			{ CPortableStrings::m_pcWeAlbum, CWavEditorModel::LSN_STT_ALBUM, CPortableStrings::m_pcWeTtAlbum },
			{ CPortableStrings::m_pcWeYear, CWavEditorModel::LSN_STT_YEAR, CPortableStrings::m_pcWeTtYear },
			{ CPortableStrings::m_pcWeComments, CWavEditorModel::LSN_STT_COMMENT, CPortableStrings::m_pcWeTtComment },
		};
		for ( const auto & fThis : sLeft ) {
			AddLabel( pvPage, NSMakeRect( fInX, fRowY, fColLabelW, LSN_EDIT_H ), fThis.pcLabel );
			m_ptfSetText[fThis.sttText] = AddEdit( pvPage, NSMakeRect( fInX + fColLabelW, fRowY, fInW - fColLabelW, LSN_EDIT_H ), self, LSN_WT_SET_TEXT + fThis.sttText, fThis.pcTip );
			fRowY += LSN_ROW_H;
		}
		AddLabel( pvPage, NSMakeRect( fInX, fRowY, fColLabelW, LSN_EDIT_H ), CPortableStrings::m_pcWeActualHz );
		m_ppbSetCombo[CWavEditorModel::LSN_STC_HZ] = AddPopup( pvPage, NSMakeRect( fInX + fColLabelW, fRowY, fInW - fColLabelW, LSN_EDIT_H ),
			CWavEditorModel::SetComboItems( CWavEditorModel::LSN_STC_HZ ), self, @selector( setCombo: ), LSN_WT_SET_COMBO + CWavEditorModel::LSN_STC_HZ,
			CPortableStrings::m_pcWeTtActualHz );
		fRowY += LSN_ROW_H;
		AddLabel( pvPage, NSMakeRect( fInX, fRowY, fColLabelW, LSN_EDIT_H ), CPortableStrings::m_pcWeAoHz );
		m_ptfSetText[CWavEditorModel::LSN_STT_HZ] = AddEdit( pvPage, NSMakeRect( fInX + fColLabelW, fRowY, fInW - fColLabelW, LSN_EDIT_H ), self,
			LSN_WT_SET_TEXT + CWavEditorModel::LSN_STT_HZ, CPortableStrings::m_pcWeTtActualHzEdit );

		const CGFloat fRightX = fBoxX + fColW + 8.0 + LSN_M;
		const CGFloat fRightLabelW = 80.0;
		fRowY = fY + LSN_GROUP_TITLE;
		for ( const auto & fThis : sRight ) {
			AddLabel( pvPage, NSMakeRect( fRightX, fRowY, fRightLabelW, LSN_EDIT_H ), fThis.pcLabel );
			m_ptfSetText[fThis.sttText] = AddEdit( pvPage, NSMakeRect( fRightX + fRightLabelW, fRowY, fInW - fRightLabelW, LSN_EDIT_H ), self, LSN_WT_SET_TEXT + fThis.sttText, fThis.pcTip );
			fRowY += LSN_ROW_H;
		}
	}
	fY += fTopBoxH + 8.0;

	// == Characteristics.
	NSBox * pbChar = AddGroup( pvPage, NSZeroRect, CPortableStrings::m_pcWeCharacteristics );
	const CGFloat fCharY = fY;
	fY += LSN_GROUP_TITLE;
	{
		const CGFloat fInX = fBoxX + LSN_M;
		const CGFloat fInW = fBoxW - LSN_M * 2.0;
		const CGFloat fLabelW = 110.0;
		AddLabel( pvPage, NSMakeRect( fInX, fY, fLabelW, LSN_EDIT_H ), CPortableStrings::m_pcWePresets );
		m_ppbSetCombo[CWavEditorModel::LSN_STC_PRESET] = AddPopup( pvPage, NSMakeRect( fInX + fLabelW, fY, 320.0, LSN_EDIT_H ),
			CWavEditorModel::SetComboItems( CWavEditorModel::LSN_STC_PRESET ), self, @selector( setCombo: ), LSN_WT_SET_COMBO + CWavEditorModel::LSN_STC_PRESET,
			CPortableStrings::m_pcWeTtPresets );
		AddButton( pvPage, NSMakeRect( fInX + fInW - 90.0 * 2.0 - 8.0, fY - 1.0, 90.0, LSN_BUTTON_H ), CPortableStrings::m_pcWeSave, self, LSN_WT_SAVE_CHAR, CPortableStrings::m_pcWeTtPresetsSave );
		AddButton( pvPage, NSMakeRect( fInX + fInW - 90.0, fY - 1.0, 90.0, LSN_BUTTON_H ), CPortableStrings::m_pcWeLoad, self, LSN_WT_LOAD_CHAR, CPortableStrings::m_pcWeTtPresetsLoad );
		fY += LSN_ROW_H;

		AddLabel( pvPage, NSMakeRect( fInX, fY, fLabelW, LSN_EDIT_H ), CPortableStrings::m_pcWeAoVolume );
		m_ptfSetText[CWavEditorModel::LSN_STT_VOLUME] = AddEdit( pvPage, NSMakeRect( fInX + fLabelW, fY, 200.0, LSN_EDIT_H ), self,
			LSN_WT_SET_TEXT + CWavEditorModel::LSN_STT_VOLUME, CPortableStrings::m_pcWeTtCharVol );
		m_pbSetCheck[CWavEditorModel::LSN_STK_LOCK] = AddCheck( pvPage, NSMakeRect( fInX + fLabelW + 216.0, fY, 140.0, LSN_EDIT_H ), CPortableStrings::m_pcWeAoLockVol,
			self, @selector( setCheck: ), LSN_WT_SET_CHECK + CWavEditorModel::LSN_STK_LOCK, CPortableStrings::m_pcWeTtCharLock );
		m_pbSetCheck[CWavEditorModel::LSN_STK_INVERT] = AddCheck( pvPage, NSMakeRect( fInX + fLabelW + 216.0 + 148.0, fY, 140.0, LSN_EDIT_H ), CPortableStrings::m_pcWeAoInvertN,
			self, @selector( setCheck: ), LSN_WT_SET_CHECK + CWavEditorModel::LSN_STK_INVERT, CPortableStrings::m_pcWeTtCharInvert );
		fY += LSN_ROW_H;

		const struct {
			const char *								pcLabel;
			CWavEditorModel::LSN_SET_CHECKS				stkCheck;
			CWavEditorModel::LSN_SET_TEXTS				sttHz;
			CWavEditorModel::LSN_SET_COMBOS				stcType;
			CWavEditorModel::LSN_SET_TEXTS				sttFalloff;
			const char *								pcCheckTip;
			const char *								pcHzTip;
		} sFilters[] = {
			{ CPortableStrings::m_pcWeAoLpfHzZ, CWavEditorModel::LSN_STK_LPF, CWavEditorModel::LSN_STT_LPF, CWavEditorModel::LSN_STC_LPF_TYPE, CWavEditorModel::LSN_STT_LPF_FALLOFF,
				CPortableStrings::m_pcWeTtCharLpfCheck, CPortableStrings::m_pcWeTtCharLpf },
			{ CPortableStrings::m_pcWeAoHpf1Hz, CWavEditorModel::LSN_STK_HPF0, CWavEditorModel::LSN_STT_HPF0, CWavEditorModel::LSN_STC_HPF0_TYPE, CWavEditorModel::LSN_STT_HPF0_FALLOFF,
				CPortableStrings::m_pcWeTtCharHpf0Check, CPortableStrings::m_pcWeTtCharHpf0 },
			{ CPortableStrings::m_pcWeAoHpf2Hz, CWavEditorModel::LSN_STK_HPF1, CWavEditorModel::LSN_STT_HPF1, CWavEditorModel::LSN_STC_HPF1_TYPE, CWavEditorModel::LSN_STT_HPF1_FALLOFF,
				CPortableStrings::m_pcWeTtCharHpf1Check, CPortableStrings::m_pcWeTtCharHpf1 },
			{ CPortableStrings::m_pcWeAoHpf3Hz, CWavEditorModel::LSN_STK_HPF2, CWavEditorModel::LSN_STT_HPF2, CWavEditorModel::LSN_STC_HPF2_TYPE, CWavEditorModel::LSN_STT_HPF2_FALLOFF,
				CPortableStrings::m_pcWeTtCharHpf2Check, CPortableStrings::m_pcWeTtCharHpf2 },
		};
		for ( const auto & fThis : sFilters ) {
			m_pbSetCheck[fThis.stkCheck] = AddCheck( pvPage, NSMakeRect( fInX, fY, fLabelW, LSN_EDIT_H ), fThis.pcLabel, self, @selector( setCheck: ),
				LSN_WT_SET_CHECK + fThis.stkCheck, fThis.pcCheckTip );
			m_ptfSetText[fThis.sttHz] = AddEdit( pvPage, NSMakeRect( fInX + fLabelW, fY, 200.0, LSN_EDIT_H ), self, LSN_WT_SET_TEXT + fThis.sttHz, fThis.pcHzTip );
			m_ppbSetCombo[fThis.stcType] = AddPopup( pvPage, NSMakeRect( fInX + fLabelW + 208.0, fY, 90.0, LSN_EDIT_H ), CWavEditorModel::SetComboItems( fThis.stcType ),
				self, @selector( setCombo: ), LSN_WT_SET_COMBO + fThis.stcType );
			AddLabel( pvPage, NSMakeRect( fInX + fLabelW + 306.0, fY, 64.0, LSN_EDIT_H ), CPortableStrings::m_pcWeFalloff );
			m_ptfSetText[fThis.sttFalloff] = AddEdit( pvPage, NSMakeRect( fInX + fLabelW + 372.0, fY, 80.0, LSN_EDIT_H ), self, LSN_WT_SET_TEXT + fThis.sttFalloff );
			AddLabel( pvPage, NSMakeRect( fInX + fLabelW + 458.0, fY, fInW - fLabelW - 458.0, LSN_EDIT_H ), CPortableStrings::m_pcWeDbPerOctave );
			fY += LSN_ROW_H;
		}

		const struct {
			const char *								pcLabel;
			CWavEditorModel::LSN_SET_CHECKS				stkCheck;
			CGFloat										fW;
		} sChecks[] = {
			{ CPortableStrings::m_pcWeRf1, CWavEditorModel::LSN_STK_RF1, 130.0 },
			{ CPortableStrings::m_pcWeRf2, CWavEditorModel::LSN_STK_RF2, 130.0 },
			{ CPortableStrings::m_pcWeSunsoft5b, CWavEditorModel::LSN_STK_SUNSOFT_5B, fInW - 276.0 },
		};
		CGFloat fX = fInX;
		for ( const auto & cThis : sChecks ) {
			m_pbSetCheck[cThis.stkCheck] = AddCheck( pvPage, NSMakeRect( fX, fY, cThis.fW, LSN_EDIT_H ), cThis.pcLabel, self, @selector( setCheck: ),
				LSN_WT_SET_CHECK + cThis.stkCheck, CPortableStrings::m_pcWeTtCharLock );
			fX += cThis.fW + 8.0;
		}
		fY += LSN_ROW_H;
	}
	pbChar.frame = NSMakeRect( fBoxX, fCharY, fBoxW, fY + 4.0 - fCharY );
	fY += 4.0 + 8.0;

	AddButton( pvPage, NSMakeRect( fBoxX + fBoxW - 140.0, fY, 140.0, LSN_BUTTON_H ), CPortableStrings::m_pcWeApplyToAll, self, LSN_WT_APPLY_TO_ALL, CPortableStrings::m_pcWeTtApplyToAll );
	return pvPage;
}

/**
 * Builds the Output page.
 *
 * \return Returns the page.
 */
- ( NSView * )											buildOutputPage {
	using namespace lsn;
	LSNWavEditorFlippedView * pvPage = [[LSNWavEditorFlippedView alloc] initWithFrame:NSMakeRect( 0.0, 0.0, LSN_PAGE_W, LSN_PAGE_H )];
	const CGFloat fBoxX = 8.0;
	const CGFloat fBoxW = LSN_PAGE_W - 16.0;
	const CGFloat fInX = fBoxX + LSN_M;
	const CGFloat fInW = fBoxW - LSN_M * 2.0;
	CGFloat fY = 8.0;

	// == Noise.
	NSBox * pbNoise = AddGroup( pvPage, NSZeroRect, CPortableStrings::m_pcWeNoise );
	const CGFloat fNoiseY = fY;
	fY += LSN_GROUP_TITLE;
	{
		const struct {
			CWavEditorModel::LSN_OUT_CHECKS				okCheck;
			CWavEditorModel::LSN_OUT_COMBOS				ocCombo;
			CWavEditorModel::LSN_OUT_TEXTS				otVolume;
			const char *								pcCheckTip;
			const char *								pcComboTip;
			const char *								pcVolumeTip;
		} sRows[] = {
			{ CWavEditorModel::LSN_OK_MAINS, CWavEditorModel::LSN_OC_MAINS, CWavEditorModel::LSN_OT_MAINS_VOL,
				CPortableStrings::m_pcWeTtMainsHum, CPortableStrings::m_pcWeTtMainsColor, CPortableStrings::m_pcWeTtMainsVolume },
			{ CWavEditorModel::LSN_OK_NOISE, CWavEditorModel::LSN_OC_NOISE, CWavEditorModel::LSN_OT_NOISE_VOL,
				CPortableStrings::m_pcWeTtWhiteNoise, CPortableStrings::m_pcWeTtWhiteNoiseCombo, CPortableStrings::m_pcWeTtWhiteNoiseVolume },
		};
		for ( const auto & rThis : sRows ) {
			m_pbOutCheck[rThis.okCheck] = AddCheck( pvPage, NSMakeRect( fInX, fY, 22.0, LSN_EDIT_H ), "", self, @selector( outCheck: ),
				LSN_WT_OUT_CHECK + rThis.okCheck, rThis.pcCheckTip );
			m_ppbOutCombo[rThis.ocCombo] = AddPopup( pvPage, NSMakeRect( fInX + 26.0, fY, 220.0, LSN_EDIT_H ), CWavEditorModel::OutComboItems( rThis.ocCombo ),
				self, @selector( outCombo: ), LSN_WT_OUT_COMBO + rThis.ocCombo, rThis.pcComboTip );
			AddLabel( pvPage, NSMakeRect( fInX + 262.0, fY, 70.0, LSN_EDIT_H ), CPortableStrings::m_pcWeAoVolume );
			m_ptfOutText[rThis.otVolume] = AddEdit( pvPage, NSMakeRect( fInX + 334.0, fY, fInW - 334.0, LSN_EDIT_H ), self, LSN_WT_OUT_TEXT + rThis.otVolume, rThis.pcVolumeTip );
			fY += LSN_ROW_H;
		}
	}
	pbNoise.frame = NSMakeRect( fBoxX, fNoiseY, fBoxW, fY + 4.0 - fNoiseY );
	fY += 4.0 + 8.0;

	// == Master Volume.
	NSBox * pbMaster = AddGroup( pvPage, NSZeroRect, CPortableStrings::m_pcWeMasterVolume );
	const CGFloat fMasterY = fY;
	fY += LSN_GROUP_TITLE;
	{
		const struct {
			const char *								pcLabel;
			CWavEditorModel::LSN_OUT_TEXTS				otText;
			const char *								pcRadioTip;
			const char *								pcEditTip;
		} sRows[] = {
			{ CPortableStrings::m_pcWeAbsolute, CWavEditorModel::LSN_OT_ABSOLUTE, CPortableStrings::m_pcWeTtVolAbs, CPortableStrings::m_pcWeTtVolEdit },
			{ CPortableStrings::m_pcWeNormalize, CWavEditorModel::LSN_OT_NORMALIZE, CPortableStrings::m_pcWeTtVolNormal, CPortableStrings::m_pcWeTtVolNormalEdit },
			{ CPortableStrings::m_pcWeSetLoudnessTo, CWavEditorModel::LSN_OT_LOUDNESS, CPortableStrings::m_pcWeTtVolLoudness, CPortableStrings::m_pcWeTtVolLoudnessEdit },
		};
		for ( size_t I = 0; I < std::size( sRows ); ++I ) {
			m_pbVolMode[I] = AddRadio( pvPage, NSMakeRect( fInX, fY, 160.0, LSN_EDIT_H ), sRows[I].pcLabel, self, @selector( volMode: ), NSInteger( I ), sRows[I].pcRadioTip );
			m_ptfOutText[sRows[I].otText] = AddEdit( pvPage, NSMakeRect( fInX + 168.0, fY, fInW - 168.0, LSN_EDIT_H ), self, LSN_WT_OUT_TEXT + sRows[I].otText, sRows[I].pcEditTip );
			fY += LSN_ROW_H;
		}
	}
	pbMaster.frame = NSMakeRect( fBoxX, fMasterY, fBoxW, fY + 4.0 - fMasterY );
	fY += 4.0 + 8.0;

	// == Format.
	NSBox * pbFormat = AddGroup( pvPage, NSZeroRect, CPortableStrings::m_pcWeFormat );
	const CGFloat fFormatY = fY;
	fY += LSN_GROUP_TITLE;
	AddLabel( pvPage, NSMakeRect( fInX, fY, 40.0, LSN_EDIT_H ), CPortableStrings::m_pcWeAoHz );
	m_ptfOutText[CWavEditorModel::LSN_OT_HZ] = AddEdit( pvPage, NSMakeRect( fInX + 42.0, fY, 130.0, LSN_EDIT_H ), self, LSN_WT_OUT_TEXT + CWavEditorModel::LSN_OT_HZ, CPortableStrings::m_pcWeTtOutputHz );
	AddLabel( pvPage, NSMakeRect( fInX + 188.0, fY, 60.0, LSN_EDIT_H ), CPortableStrings::m_pcWeAoFormat );
	m_ppbOutCombo[CWavEditorModel::LSN_OC_FORMAT] = AddPopup( pvPage, NSMakeRect( fInX + 250.0, fY, 190.0, LSN_EDIT_H ), CWavEditorModel::OutComboItems( CWavEditorModel::LSN_OC_FORMAT ),
		self, @selector( outCombo: ), LSN_WT_OUT_COMBO + CWavEditorModel::LSN_OC_FORMAT, CPortableStrings::m_pcWeTtOutputFmt );
	AddLabel( pvPage, NSMakeRect( fInX + 456.0, fY, 40.0, LSN_EDIT_H ), CPortableStrings::m_pcWeAoBits );
	m_ppbOutCombo[CWavEditorModel::LSN_OC_BITS] = AddPopup( pvPage, NSMakeRect( fInX + 498.0, fY, 80.0, LSN_EDIT_H ), CWavEditorModel::OutComboItems( CWavEditorModel::LSN_OC_BITS ),
		self, @selector( outCombo: ), LSN_WT_OUT_COMBO + CWavEditorModel::LSN_OC_BITS, CPortableStrings::m_pcWeTtOutputBits );
	fY += LSN_ROW_H;
	m_pbOutCheck[CWavEditorModel::LSN_OK_DITHER] = AddCheck( pvPage, NSMakeRect( fInX, fY, 120.0, LSN_EDIT_H ), CPortableStrings::m_pcWeAoDither, self, @selector( outCheck: ),
		LSN_WT_OUT_CHECK + CWavEditorModel::LSN_OK_DITHER, CPortableStrings::m_pcWeTtOutputDither );
	m_ppbOutCombo[CWavEditorModel::LSN_OC_CHANNELS] = AddPopup( pvPage, NSMakeRect( fInX + 250.0, fY, 190.0, LSN_EDIT_H ), CWavEditorModel::OutComboItems( CWavEditorModel::LSN_OC_CHANNELS ),
		self, @selector( outCombo: ), LSN_WT_OUT_COMBO + CWavEditorModel::LSN_OC_CHANNELS, CPortableStrings::m_pcWeTtOutputChans );
	fY += LSN_ROW_H;
	pbFormat.frame = NSMakeRect( fBoxX, fFormatY, fBoxW, fY + 4.0 - fFormatY );
	fY += 4.0 + 8.0;

	// == Output Folder.
	NSBox * pbFolder = AddGroup( pvPage, NSZeroRect, CPortableStrings::m_pcWeOutputFolder );
	const CGFloat fFolderY = fY;
	fY += LSN_GROUP_TITLE;
	m_ptfOutText[CWavEditorModel::LSN_OT_FOLDER] = AddEdit( pvPage, NSMakeRect( fInX, fY, fInW - 108.0, LSN_EDIT_H ), self, LSN_WT_OUT_TEXT + CWavEditorModel::LSN_OT_FOLDER,
		CPortableStrings::m_pcWeTtFolder );
	AddButton( pvPage, NSMakeRect( fInX + fInW - 100.0, fY - 1.0, 100.0, LSN_BUTTON_H ), CPortableStrings::m_pcWeAoBrowse, self, LSN_WT_BROWSE, CPortableStrings::m_pcWeTtBrowse );
	fY += LSN_ROW_H;
	m_pbOutCheck[CWavEditorModel::LSN_OK_NUMBERED] = AddCheck( pvPage, NSMakeRect( fInX, fY, 200.0, LSN_EDIT_H ), CPortableStrings::m_pcWeNumbered, self, @selector( outCheck: ),
		LSN_WT_OUT_CHECK + CWavEditorModel::LSN_OK_NUMBERED, CPortableStrings::m_pcWeTtNumbered );
	fY += LSN_ROW_H;
	pbFolder.frame = NSMakeRect( fBoxX, fFolderY, fBoxW, fY + 4.0 - fFolderY );
	return pvPage;
}

/**
 * Rebuilds the Files list from the model, restoring the expanded and selected tracks, and updates the pages.
 */
- ( void )												reloadFiles {
	m_bSyncing = YES;
	m_vRows = m_wemModel.FileRows();
	[m_paItems removeAllObjects];
	for ( size_t I = 0; I < m_vRows.size(); ++I ) {
		LSNWavEditorItem * pweiItem = [[LSNWavEditorItem alloc] init];
		pweiItem->m_iRow = NSInteger( I );
		pweiItem->m_iExtension = -1;
		pweiItem->m_paChildren = [NSMutableArray array];
		for ( size_t J = 0; J < m_vRows[I].vExtensions.size(); ++J ) {
			LSNWavEditorItem * pweiChild = [[LSNWavEditorItem alloc] init];
			pweiChild->m_iRow = NSInteger( I );
			pweiChild->m_iExtension = NSInteger( J );
			[pweiItem->m_paChildren addObject:pweiChild];
		}
		[m_paItems addObject:pweiItem];
	}
	[m_povFiles reloadData];
	const auto & vSelected = m_wemModel.Selection();
	NSMutableIndexSet * pisRows = [NSMutableIndexSet indexSet];
	for ( size_t I = 0; I < m_vRows.size(); ++I ) {
		if ( m_sExpanded.count( m_vRows[I].ui32Id ) ) { [m_povFiles expandItem:m_paItems[I]]; }
	}
	for ( size_t I = 0; I < m_vRows.size(); ++I ) {
		if ( std::find( vSelected.begin(), vSelected.end(), m_vRows[I].ui32Id ) == vSelected.end() ) { continue; }
		const NSInteger iRow = [m_povFiles rowForItem:m_paItems[I]];
		if ( iRow >= 0 ) { [pisRows addIndex:NSUInteger( iRow )]; }
	}
	[m_povFiles selectRowIndexes:pisRows byExtendingSelection:NO];
	if ( pisRows.count ) { [m_povFiles scrollRowToVisible:NSInteger( pisRows.firstIndex )]; }
	m_bSyncing = NO;
	[self refresh];
}

/**
 * Updates every control of the pages from the model.
 */
- ( void )												refresh {
	using namespace lsn;
	m_bSyncing = YES;
	const auto & tShown = m_wemModel.Shown();
	const bool bSelected = !m_wemModel.Selection().empty();
	for ( NSButton * pbThis in m_paSelectionButtons ) { pbThis.enabled = bSelected; }

	// == Sequencing.
	SetText( m_ptfSeqTitle, m_wemModel.SequencingTitle() );
	const auto ssState = m_wemModel.SequencingState();
	for ( size_t I = 0; I < CWavEditorModel::LSN_SQT_TOTAL; ++I ) { SetText( m_ptfSeqText[I], CWavEditorModel::ToUtf8( tShown.wsSeqText[I] ) ); }
	for ( size_t I = 0; I < CWavEditorModel::LSN_SQC_TOTAL; ++I ) {
		NSComboBox * pcbCombo = m_pcbSeqCombo[I];
		[pcbCombo reloadData];
		pcbCombo.enabled = ssState.bHasMetadata;
		const int32_t i32Sel = tShown.i32SeqCombo[I];
		if ( ssState.bHasMetadata && i32Sel >= 0 && size_t( i32Sel ) < m_wemModel.MetadataCount() ) {
			if ( pcbCombo.indexOfSelectedItem != i32Sel ) { [pcbCombo selectItemAtIndex:i32Sel]; }
			SetText( pcbCombo, m_wemModel.MetadataItem( size_t( i32Sel ) ) );
		}
		else {
			if ( pcbCombo.indexOfSelectedItem >= 0 ) { [pcbCombo deselectItemAtIndex:pcbCombo.indexOfSelectedItem]; }
			SetText( pcbCombo, "" );
		}
	}
	for ( size_t I = 0; I < 3; ++I ) {
		m_pbStartMod[I].state = (tShown.i32StartMod == int32_t( I )) ? NSControlStateValueOn : NSControlStateValueOff;
		m_pbStopMod[I].state = (tShown.i32StopMod == int32_t( I )) ? NSControlStateValueOn : NSControlStateValueOff;
		m_pbStopMod[I].hidden = ssState.bLooping;
	}
	m_pbLoop.state = tShown.i32Loop == 1 ? NSControlStateValueOn : NSControlStateValueOff;
	m_pbOneShot.state = tShown.i32Loop == 0 ? NSControlStateValueOn : NSControlStateValueOff;
	for ( NSView * pvThis in m_paLoopViews ) { pvThis.hidden = !ssState.bLooping; }
	m_pbFindLoops.enabled = ssState.bHasMetadata;
	SetText( m_ptfDescription, ssState.sDescription );
	m_ptfDescription.textColor = ssState.bWarning ? [NSColor systemRedColor] : [NSColor labelColor];

	// == File Settings.
	SetText( m_ptfSetTitle, m_wemModel.SettingsTitle() );
	for ( size_t I = 0; I < CWavEditorModel::LSN_STT_TOTAL; ++I ) {
		SetText( m_ptfSetText[I], CWavEditorModel::ToUtf8( tShown.wsSetText[I] ) );
		m_ptfSetText[I].enabled = m_wemModel.SetTextEnabled( CWavEditorModel::LSN_SET_TEXTS( I ) );
	}
	for ( size_t I = 0; I < CWavEditorModel::LSN_STC_TOTAL; ++I ) { SelectPopup( m_ppbSetCombo[I], tShown.i32SetCombo[I] ); }
	for ( size_t I = 0; I < CWavEditorModel::LSN_STK_TOTAL; ++I ) { SetCheck( m_pbSetCheck[I], tShown.i8SetCheck[I] ); }

	// == Output.
	for ( size_t I = 0; I < CWavEditorModel::LSN_OT_TOTAL; ++I ) { SetText( m_ptfOutText[I], m_wemModel.OutText( CWavEditorModel::LSN_OUT_TEXTS( I ) ) ); }
	for ( size_t I = 0; I < CWavEditorModel::LSN_OC_TOTAL; ++I ) {
		SelectPopup( m_ppbOutCombo[I], m_wemModel.OutCombo( CWavEditorModel::LSN_OUT_COMBOS( I ) ) );
		m_ppbOutCombo[I].enabled = m_wemModel.OutComboEnabled( CWavEditorModel::LSN_OUT_COMBOS( I ) );
	}
	for ( size_t I = 0; I < CWavEditorModel::LSN_OK_TOTAL; ++I ) {
		m_pbOutCheck[I].state = m_wemModel.OutCheck( CWavEditorModel::LSN_OUT_CHECKS( I ) ) ? NSControlStateValueOn : NSControlStateValueOff;
	}
	m_pbOutCheck[CWavEditorModel::LSN_OK_DITHER].enabled = m_wemModel.DitherEnabled();
	m_ptfOutText[CWavEditorModel::LSN_OT_MAINS_VOL].enabled = m_wemModel.OutCheck( CWavEditorModel::LSN_OK_MAINS );
	m_ptfOutText[CWavEditorModel::LSN_OT_NOISE_VOL].enabled = m_wemModel.OutCheck( CWavEditorModel::LSN_OK_NOISE );
	const CWavEditorModel::LSN_VOLUME_MODES vmMode = m_wemModel.VolumeMode();
	const CWavEditorModel::LSN_OUT_TEXTS otVolumes[3] = { CWavEditorModel::LSN_OT_ABSOLUTE, CWavEditorModel::LSN_OT_NORMALIZE, CWavEditorModel::LSN_OT_LOUDNESS };
	for ( size_t I = 0; I < 3; ++I ) {
		m_pbVolMode[I].state = (vmMode == CWavEditorModel::LSN_VOLUME_MODES( I )) ? NSControlStateValueOn : NSControlStateValueOff;
		m_ptfOutText[otVolumes[I]].enabled = vmMode == CWavEditorModel::LSN_VOLUME_MODES( I );
	}
	m_bSyncing = NO;
}

/**
 * Passes the selection of the Files list to the model (an appended file selects its track) and updates the pages.
 */
- ( void )												syncSelection {
	std::vector<uint32_t> vIds;
	NSIndexSet * pisRows = m_povFiles.selectedRowIndexes;
	for ( NSUInteger I = pisRows.firstIndex; I != NSNotFound; I = [pisRows indexGreaterThanIndex:I] ) {
		LSNWavEditorItem * pweiItem = [m_povFiles itemAtRow:NSInteger( I )];
		if ( !pweiItem || pweiItem->m_iRow < 0 || size_t( pweiItem->m_iRow ) >= m_vRows.size() ) { continue; }
		const uint32_t ui32Id = m_vRows[size_t( pweiItem->m_iRow )].ui32Id;
		if ( std::find( vIds.begin(), vIds.end(), ui32Id ) == vIds.end() ) {
			try {
				vIds.push_back( ui32Id );
			}
			catch ( ... ) {}
		}
	}
	m_wemModel.SetSelection( vIds );
	[self refresh];
}

/**
 * Gets the number of children of an item of the Files list.
 *
 * \param _povView The outline view.
 * \param _iItem The item, or nil for the root.
 * \return Returns the number of children.
 */
- ( NSInteger )											outlineView:( NSOutlineView * )_povView numberOfChildrenOfItem:( id )_iItem {
	if ( !_iItem ) { return NSInteger( m_paItems.count ); }
	return NSInteger( ((LSNWavEditorItem *)_iItem)->m_paChildren.count );
}

/**
 * Gets a child of an item of the Files list.
 *
 * \param _povView The outline view.
 * \param _iIndex The index of the child.
 * \param _iItem The item, or nil for the root.
 * \return Returns the child.
 */
- ( id )												outlineView:( NSOutlineView * )_povView child:( NSInteger )_iIndex ofItem:( id )_iItem {
	if ( !_iItem ) { return m_paItems[NSUInteger( _iIndex )]; }
	return ((LSNWavEditorItem *)_iItem)->m_paChildren[NSUInteger( _iIndex )];
}

/**
 * Determines whether an item of the Files list has children.
 *
 * \param _povView The outline view.
 * \param _iItem The item.
 * \return Returns YES if the item can be expanded.
 */
- ( BOOL )												outlineView:( NSOutlineView * )_povView isItemExpandable:( id )_iItem {
	LSNWavEditorItem * pweiItem = (LSNWavEditorItem *)_iItem;
	return pweiItem->m_paChildren && pweiItem->m_paChildren.count != 0;
}

/**
 * Gets the text of a cell of the Files list.
 *
 * \param _povView The outline view.
 * \param _ptcColumn The column.
 * \param _iItem The item.
 * \return Returns the name or the details of the file.
 */
- ( id )												outlineView:( NSOutlineView * )_povView objectValueForTableColumn:( NSTableColumn * )_ptcColumn byItem:( id )_iItem {
	LSNWavEditorItem * pweiItem = (LSNWavEditorItem *)_iItem;
	if ( pweiItem->m_iRow < 0 || size_t( pweiItem->m_iRow ) >= m_vRows.size() ) { return @""; }
	const auto & frRow = m_vRows[size_t( pweiItem->m_iRow )];
	const bool bName = [_ptcColumn.identifier isEqualToString:@"0"];
	if ( pweiItem->m_iExtension < 0 ) { return Ns( bName ? frRow.sName : frRow.sDetails ); }
	if ( size_t( pweiItem->m_iExtension ) >= frRow.vExtensions.size() ) { return @""; }
	const auto & pExt = frRow.vExtensions[size_t( pweiItem->m_iExtension )];
	return Ns( bName ? pExt.first : pExt.second );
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
 * Remembers an expanded track.
 *
 * \param _nNotification The notification.
 */
- ( void )												outlineViewItemDidExpand:( NSNotification * )_nNotification {
	if ( m_bSyncing ) { return; }
	LSNWavEditorItem * pweiItem = _nNotification.userInfo[@"NSObject"];
	if ( pweiItem && pweiItem->m_iRow >= 0 && size_t( pweiItem->m_iRow ) < m_vRows.size() ) {
		try {
			m_sExpanded.insert( m_vRows[size_t( pweiItem->m_iRow )].ui32Id );
		}
		catch ( ... ) {}
	}
}

/**
 * Forgets a collapsed track.
 *
 * \param _nNotification The notification.
 */
- ( void )												outlineViewItemDidCollapse:( NSNotification * )_nNotification {
	if ( m_bSyncing ) { return; }
	LSNWavEditorItem * pweiItem = _nNotification.userInfo[@"NSObject"];
	if ( pweiItem && pweiItem->m_iRow >= 0 && size_t( pweiItem->m_iRow ) < m_vRows.size() ) {
		m_sExpanded.erase( m_vRows[size_t( pweiItem->m_iRow )].ui32Id );
	}
}

/**
 * Determines whether any selected (or any, if _bSelectedOnly is NO) track with appended files is expanded or collapsed.
 *
 * \param _bSelectedOnly If YES, only selected tracks are checked.
 * \param _bExpanded If YES, looks for an expanded track, otherwise for a collapsed one.
 * \return Returns YES if such a track exists.
 */
- ( BOOL )												anyTrack:( BOOL )_bSelectedOnly expanded:( BOOL )_bExpanded {
	const auto & vSelected = m_wemModel.Selection();
	for ( size_t I = 0; I < m_vRows.size(); ++I ) {
		if ( m_vRows[I].vExtensions.empty() ) { continue; }
		if ( _bSelectedOnly && std::find( vSelected.begin(), vSelected.end(), m_vRows[I].ui32Id ) == vSelected.end() ) { continue; }
		if ( bool( [m_povFiles isItemExpanded:m_paItems[I]] ) == bool( _bExpanded ) ) { return YES; }
	}
	return NO;
}

/**
 * Enables the items of the context menu that apply.
 *
 * \param _pmMenu The context menu.
 */
- ( void )												menuNeedsUpdate:( NSMenu * )_pmMenu {
	// A right-click on a row that is not selected selects it.
	const NSInteger iClicked = m_povFiles.clickedRow;
	if ( iClicked >= 0 && ![m_povFiles isRowSelected:iClicked] ) {
		[m_povFiles selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger( iClicked )] byExtendingSelection:NO];
	}
	const bool bSelected = !m_wemModel.Selection().empty();
	const bool bHasItems = !m_vRows.empty();
	for ( NSMenuItem * pmiItem in _pmMenu.itemArray ) {
		switch ( pmiItem.tag ) {
			case LSN_WT_ADD_WAV : { pmiItem.enabled = YES; break; }
			case LSN_WT_ADD_METADATA : {}						LSN_FALLTHROUGH
			case LSN_WT_REMOVE : {}								LSN_FALLTHROUGH
			case LSN_WT_MOVE_UP : {}							LSN_FALLTHROUGH
			case LSN_WT_MOVE_DOWN : { pmiItem.enabled = bSelected && bHasItems; break; }
			case LSN_WT_SELECT_ALL : { pmiItem.enabled = bHasItems; break; }
			case LSN_WT_EXPAND_SELECTED : { pmiItem.enabled = [self anyTrack:YES expanded:NO]; break; }
			case LSN_WT_EXPAND_ALL : { pmiItem.enabled = [self anyTrack:NO expanded:NO]; break; }
			case LSN_WT_COLLAPSE_SELECTED : { pmiItem.enabled = [self anyTrack:YES expanded:YES]; break; }
			case LSN_WT_COLLAPSE_ALL : { pmiItem.enabled = [self anyTrack:NO expanded:YES]; break; }
			default : {}
		}
	}
}

/**
 * Gets the number of metadata events of the shown track.
 *
 * \param _pcbCombo The combo box.
 * \return Returns the number of metadata events.
 */
- ( NSInteger )											numberOfItemsInComboBox:( NSComboBox * )_pcbCombo {
	return NSInteger( m_wemModel.MetadataCount() );
}

/**
 * Gets the text of a metadata event of the shown track.
 *
 * \param _pcbCombo The combo box.
 * \param _iIndex The index of the event.
 * \return Returns the text of the event.
 */
- ( id )												comboBox:( NSComboBox * )_pcbCombo objectValueForItemAtIndex:( NSInteger )_iIndex {
	return Ns( m_wemModel.MetadataItem( size_t( _iIndex ) ) );
}

/**
 * Applies the metadata event selected for the Start Time or Stop Time.
 *
 * \param _nNotification The notification.
 */
- ( void )												comboBoxSelectionDidChange:( NSNotification * )_nNotification {
	using namespace lsn;
	if ( m_bSyncing ) { return; }
	NSComboBox * pcbCombo = _nNotification.object;
	const NSInteger iTag = pcbCombo.tag - LSN_WT_SEQ_COMBO;
	if ( iTag < 0 || iTag >= CWavEditorModel::LSN_SQC_TOTAL || pcbCombo.indexOfSelectedItem < 0 ) { return; }
	m_wemModel.SetSeqCombo( CWavEditorModel::LSN_SEQ_COMBOS( iTag ), int32_t( pcbCombo.indexOfSelectedItem ) );
	[self refresh];
}

/**
 * Passes the text of an edit field to the model as it is typed.
 *
 * \param _nNotification The notification.
 */
- ( void )												controlTextDidChange:( NSNotification * )_nNotification {
	using namespace lsn;
	if ( m_bSyncing ) { return; }
	NSTextField * ptfField = _nNotification.object;
	const NSInteger iTag = ptfField.tag;
	const std::string sText = Str( ptfField.stringValue );
	if ( iTag >= LSN_WT_SEQ_TEXT && iTag < LSN_WT_SEQ_TEXT + CWavEditorModel::LSN_SQT_TOTAL ) {
		m_wemModel.SetSeqText( CWavEditorModel::LSN_SEQ_TEXTS( iTag - LSN_WT_SEQ_TEXT ), sText );
	}
	else if ( iTag >= LSN_WT_SET_TEXT && iTag < LSN_WT_SET_TEXT + CWavEditorModel::LSN_STT_TOTAL ) {
		m_wemModel.SetSetText( CWavEditorModel::LSN_SET_TEXTS( iTag - LSN_WT_SET_TEXT ), sText );
	}
	else if ( iTag >= LSN_WT_OUT_TEXT && iTag < LSN_WT_OUT_TEXT + CWavEditorModel::LSN_OT_TOTAL ) {
		m_wemModel.SetOutText( CWavEditorModel::LSN_OUT_TEXTS( iTag - LSN_WT_OUT_TEXT ), sText );
	}
	else { return; }
	[self refresh];
}

/**
 * Handles the start-modifier radio buttons.
 *
 * \param _pSender The radio button.
 */
- ( void )												startMod:( id )_pSender {
	m_wemModel.SetStartMod( lsn::LSN_START_STOP_TIME( [_pSender tag] ) );
	[self refresh];
}

/**
 * Handles the stop-modifier radio buttons.
 *
 * \param _pSender The radio button.
 */
- ( void )												stopMod:( id )_pSender {
	m_wemModel.SetStopMod( lsn::LSN_START_STOP_TIME( [_pSender tag] ) );
	[self refresh];
}

/**
 * Handles the Loop and One-Shot radio buttons.
 *
 * \param _pSender The radio button.
 */
- ( void )												loopMode:( id )_pSender {
	m_wemModel.SetLoop( [_pSender tag] == 1 );
	[self refresh];
}

/**
 * Handles the File Settings pop-up buttons.
 *
 * \param _pSender The pop-up button.
 */
- ( void )												setCombo:( id )_pSender {
	using namespace lsn;
	NSPopUpButton * ppbPopup = _pSender;
	const NSInteger iIdx = ppbPopup.tag - LSN_WT_SET_COMBO;
	if ( iIdx < 0 || iIdx >= CWavEditorModel::LSN_STC_TOTAL ) { return; }
	m_wemModel.SetSetCombo( CWavEditorModel::LSN_SET_COMBOS( iIdx ), int32_t( ppbPopup.indexOfSelectedItem ) );
	[self refresh];
}

/**
 * Handles the File Settings check boxes.  A mixed check box becomes checked when clicked.
 *
 * \param _pSender The check box.
 */
- ( void )												setCheck:( id )_pSender {
	using namespace lsn;
	NSButton * pbCheck = _pSender;
	const NSInteger iIdx = pbCheck.tag - LSN_WT_SET_CHECK;
	if ( iIdx < 0 || iIdx >= CWavEditorModel::LSN_STK_TOTAL ) { return; }
	// The order in which AppKit cycles through the mixed state does not matter:  a mixed check box always becomes checked.
	const bool bWasMixed = m_wemModel.Shown().i8SetCheck[iIdx] == CWavEditorModel::LSN_CS_MIXED;
	m_wemModel.SetSetCheck( CWavEditorModel::LSN_SET_CHECKS( iIdx ), bWasMixed || pbCheck.state == NSControlStateValueOn );
	[self refresh];
}

/**
 * Handles the Output pop-up buttons.
 *
 * \param _pSender The pop-up button.
 */
- ( void )												outCombo:( id )_pSender {
	using namespace lsn;
	NSPopUpButton * ppbPopup = _pSender;
	const NSInteger iIdx = ppbPopup.tag - LSN_WT_OUT_COMBO;
	if ( iIdx < 0 || iIdx >= CWavEditorModel::LSN_OC_TOTAL ) { return; }
	m_wemModel.SetOutCombo( CWavEditorModel::LSN_OUT_COMBOS( iIdx ), int32_t( ppbPopup.indexOfSelectedItem ) );
	[self refresh];
}

/**
 * Handles the Output check boxes.
 *
 * \param _pSender The check box.
 */
- ( void )												outCheck:( id )_pSender {
	using namespace lsn;
	NSButton * pbCheck = _pSender;
	const NSInteger iIdx = pbCheck.tag - LSN_WT_OUT_CHECK;
	if ( iIdx < 0 || iIdx >= CWavEditorModel::LSN_OK_TOTAL ) { return; }
	m_wemModel.SetOutCheck( CWavEditorModel::LSN_OUT_CHECKS( iIdx ), pbCheck.state == NSControlStateValueOn );
	[self refresh];
}

/**
 * Handles the master-volume radio buttons.
 *
 * \param _pSender The radio button.
 */
- ( void )												volMode:( id )_pSender {
	m_wemModel.SetVolumeMode( lsn::CWavEditorModel::LSN_VOLUME_MODES( [_pSender tag] ) );
	[self refresh];
}

/**
 * Adds .WAV files chosen by the user.
 */
- ( void )												addWavFiles {
	using namespace lsn;
	NSOpenPanel * popPanel = [NSOpenPanel openPanel];
	popPanel.title = Loc( CPortableStrings::m_pcWeAddWav );
	popPanel.allowedFileTypes = @[ @"wav", @"WAV" ];
	popPanel.allowsMultipleSelection = YES;
	const std::string sFolder = m_wemModel.LastWavFolder();
	if ( sFolder.size() ) { popPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder )]; }
	if ( [popPanel runModal] != NSModalResponseOK || !popPanel.URLs.count ) { return; }
	std::vector<std::string> vFiles;
	for ( NSURL * puUrl in popPanel.URLs ) {
		if ( !puUrl.path ) { continue; }
		try {
			vFiles.push_back( Str( puUrl.path ) );
		}
		catch ( ... ) {}
	}
	const std::string sFailed = m_wemModel.AddWavFiles( vFiles );
	[self reloadFiles];
	if ( sFailed.size() ) { ShowMessage( CPortableStrings::m_pcError, std::string( CPortableStrings::m_pcFailedToOpenFile ) + "\n\n" + sFailed, true ); }
}

/**
 * Loads a metadata file chosen by the user for the first selected track.
 */
- ( void )												addMetadata {
	using namespace lsn;
	const std::string sWav = m_wemModel.FirstSelectedPath();
	if ( sWav.empty() ) { return; }
	NSOpenPanel * popPanel = [NSOpenPanel openPanel];
	NSString * psWav = Ns( sWav );
	popPanel.title = [NSString stringWithFormat:@"%@:  %@", Loc( CPortableStrings::m_pcWeAddMetadata ), psWav.lastPathComponent];
	popPanel.allowedFileTypes = @[ @"txt", @"TXT" ];
	const std::string sFolder = m_wemModel.MetadataFolder( sWav );
	popPanel.directoryURL = sFolder.size() ? [NSURL fileURLWithPath:Ns( sFolder )] : [NSURL fileURLWithPath:psWav.stringByDeletingLastPathComponent];
	if ( [popPanel runModal] != NSModalResponseOK || !popPanel.URL.path ) { return; }
	if ( !m_wemModel.SetMetadata( Str( popPanel.URL.path ) ) ) {
		ShowMessage( CPortableStrings::m_pcError, CPortableStrings::m_pcWeAddMetaFailed, true );
		return;
	}
	[self refresh];
}

/**
 * Loads a project chosen by the user.
 */
- ( void )												loadProject {
	using namespace lsn;
	NSOpenPanel * popPanel = [NSOpenPanel openPanel];
	popPanel.allowedFileTypes = @[ @"bwav", @"BWAV" ];
	const std::string sFolder = m_wemModel.LastProjectsFolder();
	if ( sFolder.size() ) { popPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder )]; }
	if ( [popPanel runModal] != NSModalResponseOK || !popPanel.URL.path ) { return; }
	const std::string sPath = Str( popPanel.URL.path );
	m_wemModel.SetLastProjectsFolder( Str( popPanel.URL.path.stringByDeletingLastPathComponent ) );
	m_wemModel.SetLastProjectPath( sPath );
	LSN_WAV_EDITOR_WINDOW_OPTIONS wewoProject;
	std::string sError = CWavEditorModel::ReadProject( sPath, wewoProject );
	if ( sError.size() ) {
		ShowMessage( CPortableStrings::m_pcError, sError, true );
		return;
	}
	if ( m_wemModel.TrackCount() && !AskYesNo( CPortableStrings::m_pcWeGenContinue, CPortableStrings::m_pcWeLoadVerify ) ) { return; }
	sError = m_wemModel.LoadProject( wewoProject );
	m_sExpanded.clear();
	[self reloadFiles];
	if ( sError.size() ) { ShowMessage( CPortableStrings::m_pcError, sError, true ); }
}

/**
 * Saves the project to a file chosen by the user.
 */
- ( void )												saveProject {
	using namespace lsn;
	NSSavePanel * pspPanel = [NSSavePanel savePanel];
	pspPanel.allowedFileTypes = @[ @"bwav" ];
	pspPanel.canCreateDirectories = YES;
	const std::string sFolder = m_wemModel.LastProjectsFolder();
	if ( sFolder.size() ) { pspPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder )]; }
	const std::string sName = m_wemModel.LastProjectName();
	if ( sName.size() ) { pspPanel.nameFieldStringValue = Ns( sName + ".bwav" ); }
	if ( [pspPanel runModal] != NSModalResponseOK || !pspPanel.URL.path ) { return; }
	const std::string sError = m_wemModel.SaveProject( Str( pspPanel.URL.path ) );
	if ( sError.size() ) { ShowMessage( CPortableStrings::m_pcError, sError, true ); }
}

/**
 * Saves the shown characteristics to a file chosen by the user.
 */
- ( void )												saveCharacteristics {
	using namespace lsn;
	NSSavePanel * pspPanel = [NSSavePanel savePanel];
	pspPanel.allowedFileTypes = @[ @"bwc" ];
	pspPanel.canCreateDirectories = YES;
	std::error_code ecErr;
	std::filesystem::create_directories( m_wemModel.CharacteristicsFolder(), ecErr );
	const std::string sFolder = m_wemModel.CharacteristicsStartFolder();
	if ( sFolder.size() ) { pspPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder )]; }
	if ( [pspPanel runModal] != NSModalResponseOK || !pspPanel.URL.path ) { return; }
	const std::string sError = m_wemModel.SaveCharacteristics( Str( pspPanel.URL.path ) );
	if ( sError.size() ) { ShowMessage( CPortableStrings::m_pcError, sError, true ); }
}

/**
 * Loads characteristics from a file chosen by the user.
 */
- ( void )												loadCharacteristics {
	using namespace lsn;
	NSOpenPanel * popPanel = [NSOpenPanel openPanel];
	popPanel.allowedFileTypes = @[ @"bwc", @"BWC" ];
	std::error_code ecErr;
	const std::string sFolder = m_wemModel.CharacteristicsStartFolder();
	if ( sFolder.size() && std::filesystem::is_directory( std::filesystem::path( std::u8string( sFolder.begin(), sFolder.end() ) ), ecErr ) ) {
		popPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder )];
	}
	if ( [popPanel runModal] != NSModalResponseOK || !popPanel.URL.path ) { return; }
	const std::string sError = m_wemModel.LoadCharacteristics( Str( popPanel.URL.path ) );
	[self refresh];
	if ( sError.size() ) { ShowMessage( CPortableStrings::m_pcError, sError, true ); }
}

/**
 * Chooses the output folder.
 */
- ( void )												browseOutputFolder {
	using namespace lsn;
	NSOpenPanel * popPanel = [NSOpenPanel openPanel];
	popPanel.message = Loc( CPortableStrings::m_pcWeBrowseOutputFolder );
	popPanel.canChooseDirectories = YES;
	popPanel.canChooseFiles = NO;
	popPanel.canCreateDirectories = YES;
	popPanel.prompt = Ns( CPortableStrings::m_pcOk );
	const std::string sFolder = m_wemModel.OutText( CWavEditorModel::LSN_OT_FOLDER );
	if ( sFolder.size() ) { popPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder )]; }
	if ( [popPanel runModal] != NSModalResponseOK || !popPanel.URL.path ) { return; }
	m_wemModel.SetOutText( CWavEditorModel::LSN_OT_FOLDER, Str( popPanel.URL.path ) );
	[self refresh];
}

/**
 * Shows the Find Loop Points dialog for the shown track.
 */
- ( void )												findLoops {
	if ( !m_wemModel.SequencingState().bHasMetadata ) { return; }
	if ( m_pwWindow.attachedSheet ) { return; }
	LSNWavFindLoopsDialog * pfldDialog = [[LSNWavFindLoopsDialog alloc] init];
	[pfldDialog beginWithModel:&m_wemModel parent:m_pwWindow completion:^( BOOL _bApplied ) {
		if ( _bApplied ) { [self refresh]; }
	}];
}

/**
 * Verifies everything and creates the output files.  On an error the bad track, page, and field are shown.
 */
- ( void )												exportAll {
	using namespace lsn;
	[m_pwWindow makeFirstResponder:nil];
	CWavEditorModel::LSN_ERROR eError;
	const bool bOk = m_wemModel.Export( eError );
	if ( bOk ) { return; }
	[self reloadFiles];
	NSTextField * ptfField = nil;
	switch ( eError.pPage ) {
		case CWavEditorModel::LSN_P_SEQUENCING : {
			[m_ptvPages selectTabViewItemAtIndex:0];
			if ( eError.i32Field >= 0 && eError.i32Field < CWavEditorModel::LSN_SQT_TOTAL ) { ptfField = m_ptfSeqText[eError.i32Field]; }
			break;
		}
		case CWavEditorModel::LSN_P_SETTINGS : {
			[m_ptvPages selectTabViewItemAtIndex:1];
			if ( eError.i32Field >= 0 && eError.i32Field < CWavEditorModel::LSN_STT_TOTAL ) { ptfField = m_ptfSetText[eError.i32Field]; }
			break;
		}
		case CWavEditorModel::LSN_P_OUTPUT : {
			[m_ptvPages selectTabViewItemAtIndex:2];
			if ( eError.i32Field >= 0 && eError.i32Field < CWavEditorModel::LSN_OT_TOTAL ) { ptfField = m_ptfOutText[eError.i32Field]; }
			break;
		}
		default : {}
	}
	ShowMessage( CPortableStrings::m_pcError, eError.sMessage, true );
	if ( ptfField && !ptfField.hidden && ptfField.enabled ) {
		[m_pwWindow makeFirstResponder:ptfField];
		[ptfField selectText:nil];
	}
}

/**
 * Handles the buttons of the dialog and the items of the context menu.
 *
 * \param _pSender The button or menu item.
 */
- ( void )												control:( id )_pSender {
	switch ( [_pSender tag] ) {
		case LSN_WT_LOAD_PROJECT : { [self loadProject]; break; }
		case LSN_WT_SAVE_PROJECT : { [self saveProject]; break; }
		case LSN_WT_ADD_WAV : { [self addWavFiles]; break; }
		case LSN_WT_ADD_METADATA : { [self addMetadata]; break; }
		case LSN_WT_REMOVE : {
			m_wemModel.RemoveSelected();
			[self reloadFiles];
			break;
		}
		case LSN_WT_MOVE_UP : {}								LSN_FALLTHROUGH
		case LSN_WT_MOVE_DOWN : {
			m_wemModel.MoveSelected( [_pSender tag] == LSN_WT_MOVE_UP );
			[self reloadFiles];
			break;
		}
		case LSN_WT_SELECT_ALL : {
			[m_povFiles selectAll:nil];
			break;
		}
		case LSN_WT_EXPAND_SELECTED : {}						LSN_FALLTHROUGH
		case LSN_WT_EXPAND_ALL : {}								LSN_FALLTHROUGH
		case LSN_WT_COLLAPSE_SELECTED : {}						LSN_FALLTHROUGH
		case LSN_WT_COLLAPSE_ALL : {
			const NSInteger iTag = [_pSender tag];
			const bool bExpand = iTag == LSN_WT_EXPAND_SELECTED || iTag == LSN_WT_EXPAND_ALL;
			const bool bSelectedOnly = iTag == LSN_WT_EXPAND_SELECTED || iTag == LSN_WT_COLLAPSE_SELECTED;
			const auto vSelected = m_wemModel.Selection();
			for ( size_t I = 0; I < m_vRows.size(); ++I ) {
				if ( bSelectedOnly && std::find( vSelected.begin(), vSelected.end(), m_vRows[I].ui32Id ) == vSelected.end() ) { continue; }
				// The notifications update the set of expanded tracks.
				if ( bExpand ) { [m_povFiles expandItem:m_paItems[I]]; }
				else { [m_povFiles collapseItem:m_paItems[I]]; }
			}
			break;
		}
		case LSN_WT_FIND_LOOPS : { [self findLoops]; break; }
		case LSN_WT_SAVE_CHAR : { [self saveCharacteristics]; break; }
		case LSN_WT_LOAD_CHAR : { [self loadCharacteristics]; break; }
		case LSN_WT_APPLY_TO_ALL : {
			m_wemModel.ApplyToAll();
			[self refresh];
			break;
		}
		case LSN_WT_BROWSE : { [self browseOutputFolder]; break; }
		case LSN_WT_EXPORT : { [self exportAll]; break; }
		case LSN_WT_CLOSE : { [m_pwWindow close]; break; }
		default : {}
	}
}

/**
 * Finishes the dialog when its window closes:  stores the window options, calls the close handler, and lets the dialog be freed.
 *
 * \param _nNotification The notification.
 */
- ( void )												windowWillClose:( NSNotification * )_nNotification {
	if ( _nNotification.object != m_pwWindow ) { return; }
	__attribute__(( objc_precise_lifetime )) LSNWavEditorDialog * pwedKeep = self;
	if ( NSWindow * pwSheet = m_pwWindow.attachedSheet ) { [m_pwWindow endSheet:pwSheet returnCode:NSModalResponseCancel]; }
	[m_pwWindow makeFirstResponder:nil];
	if ( m_pwewoTarget ) { (*m_pwewoTarget) = m_wemModel.WindowOptions(); }
	std::function<void ()> fClosed = m_fClosed;
	m_fClosed = nullptr;
	g_pwedOpen = nil;
	if ( fClosed ) { fClosed(); }
}

/**
 * Stores the window options and closes the window.
 */
- ( void )												close {
	[m_pwWindow close];
}

/**
 * Brings the window to the front.
 */
- ( void )												bringToFront {
	[m_pwWindow makeKeyAndOrderFront:nil];
}

@end

namespace lsn {

	/**
	 * Shows the WAV Editor dialog (modeless:  the emulator stays usable while it is open).  If it is already open, it is brought to the front.
	 *
	 * \param _pPresetsFolder The folder of the user-defined presets (the WAV Editor keeps its characteristics in WAVEditor/ in it).
	 * \param _wewoOptions The WAV Editor window options (LSN_OPTIONS::wewoWavEditorWindow), updated when the dialog closes.  Must outlive the dialog.
	 * \param _fClosed Called after the dialog closes and _wewoOptions has been updated (to save the settings).
	 */
	void CMacWavEditorDialog::Show( const std::filesystem::path &_pPresetsFolder, LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoOptions, const std::function<void ()> &_fClosed ) {
		if ( g_pwedOpen ) {
			[g_pwedOpen bringToFront];
			return;
		}
		LSNWavEditorDialog * pwedDialog = [[LSNWavEditorDialog alloc] init];
		g_pwedOpen = pwedDialog;
		[pwedDialog showWithOptions:_wewoOptions charFolder:_pPresetsFolder / "WAVEditor" closed:_fClosed];
	}

	/**
	 * Closes the WAV Editor dialog if it is open (updating its options and calling its close handler).
	 */
	void CMacWavEditorDialog::Close() {
		if ( g_pwedOpen ) { [g_pwedOpen close]; }
	}

}

#endif
