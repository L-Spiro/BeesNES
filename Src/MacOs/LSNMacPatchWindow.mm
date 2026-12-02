#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

#include "LSNMacPatchWindow.h"
#include "LSNMacUi.h"
#include "../Portable/LSNPortablePatchLayout.h"
#include "../Portable/LSNPortablePatchModel.h"
#include "../Portable/LSNPortableStrings.h"

#include <filesystem>
#include <string>
#include <vector>

using namespace lsn::macui;

namespace {

	enum LSN_PATCH_TAGS : NSInteger {
		LSN_PT_ROM_BROWSE										= 1,
		LSN_PT_PATCH_BROWSE,
		LSN_PT_QUICK,

		LSN_PM_REVEAL_COMPATIBLE								= 10,
		LSN_PM_SELECT_COMPATIBLE,
		LSN_PM_REVEAL_CRC,
		LSN_PM_EXPAND_SELECTED,
		LSN_PM_EXPAND_ALL,
		LSN_PM_COLLAPSE_SELECTED,
		LSN_PM_COLLAPSE_ALL,
	};

	/**
	 * Converts an RGBA color to an NSColor.
	 *
	 * \param _ui32Rgba The color (0xRRGGBBAA).
	 * \return Returns the color.
	 */
	NSColor *												Color( uint32_t _ui32Rgba ) {
		return [NSColor colorWithSRGBRed:((_ui32Rgba >> 24) & 0xFF) / 255.0 green:((_ui32Rgba >> 16) & 0xFF) / 255.0 blue:((_ui32Rgba >> 8) & 0xFF) / 255.0
			alpha:(_ui32Rgba & 0xFF) / 255.0];
	}

	/**
	 * Gets the path of a URL.
	 *
	 * \param _puUrl The URL, or nil.
	 * \return Returns the UTF-8 path, or an empty string.
	 */
	std::string												Folder( NSURL * _puUrl ) {
		return _puUrl ? Str( _puUrl.path ) : std::string();
	}

}

@interface LSNPatchFlippedView : NSView
@end

@implementation LSNPatchFlippedView
/**
 * Makes the view use a top-left origin, like the layouts.
 *
 * \return Returns YES.
 */
- ( BOOL )												isFlipped { return YES; }
@end

@interface LSNPatchDialog : NSObject <NSWindowDelegate, NSTextFieldDelegate, NSOutlineViewDataSource, NSOutlineViewDelegate, NSMenuDelegate> {
	lsn::CPatchModel									m_pmModel;
	NSWindow *											m_pwWindow;
	NSTextField *										m_ptfRom;
	NSOutlineView *										m_povTree;
	NSButton *											m_pbQuick;
	NSTextView *										m_ptvDetails;
	NSMutableArray<NSTextField *> *						m_paInfoNames;
	NSMutableArray<NSTextField *> *						m_paInfoValues;
	NSMutableArray<NSNumber *> *						m_paItems;
	BOOL												m_bSyncing;
}
/**
 * Shows the Patch dialog (modal).
 *
 * \param _poOptions The options holding the folders used by the dialog.
 */
- ( void )												runWithOptions:( lsn::LSN_OPTIONS * )_poOptions;
@end

@implementation LSNPatchDialog

/**
 * Shows the Patch dialog (modal).
 *
 * \param _poOptions The options holding the folders used by the dialog.
 */
- ( void )												runWithOptions:( lsn::LSN_OPTIONS * )_poOptions {
	using namespace lsn;
	m_pmModel.Init( _poOptions );
	m_paItems = [NSMutableArray array];
	m_paInfoNames = [NSMutableArray array];
	m_paInfoValues = [NSMutableArray array];
	const auto pwLayout = CPortablePatchLayout::PatchWindow();
	LSNPatchFlippedView * pvContent = [[LSNPatchFlippedView alloc] initWithFrame:NSMakeRect( 0, 0, pwLayout.iW, pwLayout.iH )];
	SEL sAction = @selector( control: );
	Group( pvContent, pwLayout.rFileGroup, CPortableStrings::m_pcPatchFile );
	Label( pvContent, pwLayout.rRomLabel, CPortableStrings::m_pcPatchRomToPatch );
	m_ptfRom = Edit( pvContent, pwLayout.rRom, self, 0 );
	Button( pvContent, pwLayout.rRomBrowse, CPortableStrings::m_pcPatchBrowse, self, sAction, LSN_PT_ROM_BROWSE );
	Label( pvContent, pwLayout.rPatchLabel, CPortableStrings::m_pcPatchPatchFiles );

	NSScrollView * psvTree = [[NSScrollView alloc] initWithFrame:R( pwLayout.rTree )];
	psvTree.hasVerticalScroller = YES;
	psvTree.hasHorizontalScroller = YES;
	psvTree.borderType = NSBezelBorder;
	m_povTree = [[NSOutlineView alloc] initWithFrame:psvTree.bounds];
	NSTableColumn * ptcName = [[NSTableColumn alloc] initWithIdentifier:@"0"];
	ptcName.title = Ns( CPortableStrings::m_pcPatchPatch );
	ptcName.width = pwLayout.rTree.iW * 0.55;
	ptcName.editable = NO;
	NSTableColumn * ptcDetails = [[NSTableColumn alloc] initWithIdentifier:@"1"];
	ptcDetails.title = Ns( CPortableStrings::m_pcPatchDetails );
	ptcDetails.width = pwLayout.rTree.iW * 0.9;
	ptcDetails.editable = NO;
	[m_povTree addTableColumn:ptcName];
	[m_povTree addTableColumn:ptcDetails];
	m_povTree.outlineTableColumn = ptcName;
	m_povTree.allowsMultipleSelection = YES;
	m_povTree.dataSource = self;
	m_povTree.delegate = self;
	NSMenu * pmContext = [[NSMenu alloc] initWithTitle:@""];
	pmContext.autoenablesItems = NO;
	pmContext.delegate = self;
	const struct { const char * pcText; NSInteger iTag; } sItems[] = {
		{ CPortableStrings::m_pcPatchRevealCompatible, LSN_PM_REVEAL_COMPATIBLE },
		{ CPortableStrings::m_pcPatchSelectCompatible, LSN_PM_SELECT_COMPATIBLE },
		{ CPortableStrings::m_pcPatchRevealBps, LSN_PM_REVEAL_CRC },
		{ nullptr, 0 },
		{ CPortableStrings::m_pcPatchExpandSelected, LSN_PM_EXPAND_SELECTED },
		{ CPortableStrings::m_pcPatchExpandAll, LSN_PM_EXPAND_ALL },
		{ CPortableStrings::m_pcPatchCollapseSelected, LSN_PM_COLLAPSE_SELECTED },
		{ CPortableStrings::m_pcPatchCollapseAll, LSN_PM_COLLAPSE_ALL },
	};
	for ( const auto & sThis : sItems ) {
		if ( !sThis.pcText ) {
			[pmContext addItem:[NSMenuItem separatorItem]];
			continue;
		}
		NSMenuItem * pmiItem = [pmContext addItemWithTitle:Ns( sThis.pcText ) action:@selector( context: ) keyEquivalent:@""];
		pmiItem.target = self;
		pmiItem.tag = sThis.iTag;
	}
	m_povTree.menu = pmContext;
	psvTree.documentView = m_povTree;
	[pvContent addSubview:psvTree];
	Button( pvContent, pwLayout.rPatchBrowse, CPortableStrings::m_pcPatchBrowse, self, sAction, LSN_PT_PATCH_BROWSE );
	m_pbQuick = Button( pvContent, pwLayout.rQuick, CPortableStrings::m_pcPatchQuickPatch, self, sAction, LSN_PT_QUICK );

	Group( pvContent, pwLayout.rInfoGroup, CPortableStrings::m_pcPatchSrcInfo );
	for ( int I = 0; I < CPortablePatchLayout::LSN_INFO_LINES; ++I ) {
		[m_paInfoNames addObject:Label( pvContent, pwLayout.rInfoName[I], "" )];
		NSTextField * ptfValue = Label( pvContent, pwLayout.rInfoValue[I], "" );
		ptfValue.selectable = YES;
		[m_paInfoValues addObject:ptfValue];
	}

	NSTabView * ptvTabs = [[NSTabView alloc] initWithFrame:R( pwLayout.rDetails )];
	NSTabViewItem * ptviDetails = [[NSTabViewItem alloc] initWithIdentifier:@"0"];
	ptviDetails.label = Ns( CPortableStrings::m_pcPatchDetails );
	[ptvTabs addTabViewItem:ptviDetails];
	const NSRect rInner = ptvTabs.contentRect;
	NSScrollView * psvDetails = [[NSScrollView alloc] initWithFrame:NSMakeRect( 0, 0, rInner.size.width, rInner.size.height )];
	psvDetails.hasVerticalScroller = YES;
	psvDetails.borderType = NSBezelBorder;
	psvDetails.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
	m_ptvDetails = [[NSTextView alloc] initWithFrame:psvDetails.bounds];
	m_ptvDetails.editable = NO;
	m_ptvDetails.font = [NSFont userFixedPitchFontOfSize:0.0];
	m_ptvDetails.autoresizingMask = NSViewWidthSizable;
	psvDetails.documentView = m_ptvDetails;
	ptviDetails.view = psvDetails;
	[pvContent addSubview:ptvTabs];

	m_pwWindow = MakeWindow( CPortableStrings::m_pcPatchTitle, NSMakeSize( pwLayout.iW, pwLayout.iH ), pvContent );
	m_pwWindow.delegate = self;
	[self reload];
	[NSApp runModalForWindow:m_pwWindow];
	[m_pwWindow orderOut:nil];
}

/**
 * Rebuilds the tree from the model, restoring the expanded and selected nodes.
 */
- ( void )												reload {
	using namespace lsn;
	m_bSyncing = YES;
	[m_paItems removeAllObjects];
	for ( size_t I = 0; I < m_pmModel.Nodes().size(); ++I ) { [m_paItems addObject:[NSNumber numberWithInteger:NSInteger( I )]]; }
	[m_povTree reloadData];
	const auto & vNodes = m_pmModel.Nodes();
	for ( size_t I = 0; I < vNodes.size(); ++I ) {
		if ( vNodes[I].vChildren.empty() ) { continue; }
		if ( vNodes[I].bExpanded ) { [m_povTree expandItem:m_paItems[I]]; }
		else { [m_povTree collapseItem:m_paItems[I]]; }
	}
	NSMutableIndexSet * pisRows = [NSMutableIndexSet indexSet];
	for ( int iNode : m_pmModel.Selected() ) {
		const NSInteger iRow = [m_povTree rowForItem:m_paItems[NSUInteger( iNode )]];
		if ( iRow >= 0 ) { [pisRows addIndex:NSUInteger( iRow )]; }
	}
	[m_povTree selectRowIndexes:pisRows byExtendingSelection:NO];
	m_bSyncing = NO;
	[self refresh];
}

/**
 * Updates the ROM information, details, and buttons from the model.
 */
- ( void )												refresh {
	using namespace lsn;
	const auto vInfo = m_pmModel.InfoLines();
	for ( NSUInteger I = 0; I < m_paInfoNames.count; ++I ) {
		SetText( m_paInfoNames[I], I < vInfo.size() ? vInfo[I].first : std::string() );
		SetText( m_paInfoValues[I], I < vInfo.size() ? vInfo[I].second : std::string() );
	}
	m_ptvDetails.string = Ns( m_pmModel.DetailsText() );
	m_pbQuick.enabled = m_pmModel.QuickEnabled();
	[m_povTree setNeedsDisplay:YES];
}

/**
 * Gets the number of children of a node.
 *
 * \param _povView The outline view.
 * \param _iItem The node, or nil for the root.
 * \return Returns the number of children.
 */
- ( NSInteger )											outlineView:( NSOutlineView * )_povView numberOfChildrenOfItem:( id )_iItem {
	if ( !_iItem ) {
		NSInteger iCount = 0;
		for ( const auto & nThis : m_pmModel.Nodes() ) {
			if ( nThis.iParent < 0 ) { ++iCount; }
		}
		return iCount;
	}
	return NSInteger( m_pmModel.Nodes()[size_t( ((NSNumber *)_iItem).integerValue )].vChildren.size() );
}

/**
 * Gets a child of a node.
 *
 * \param _povView The outline view.
 * \param _iIndex The index of the child.
 * \param _iItem The node, or nil for the root.
 * \return Returns the child.
 */
- ( id )												outlineView:( NSOutlineView * )_povView child:( NSInteger )_iIndex ofItem:( id )_iItem {
	if ( !_iItem ) {
		NSInteger iCount = 0;
		for ( size_t I = 0; I < m_pmModel.Nodes().size(); ++I ) {
			if ( m_pmModel.Nodes()[I].iParent < 0 ) {
				if ( iCount++ == _iIndex ) { return m_paItems[I]; }
			}
		}
		return nil;
	}
	const auto & nThis = m_pmModel.Nodes()[size_t( ((NSNumber *)_iItem).integerValue )];
	return m_paItems[NSUInteger( nThis.vChildren[size_t( _iIndex )] )];
}

/**
 * Determines whether a node has children.
 *
 * \param _povView The outline view.
 * \param _iItem The node.
 * \return Returns YES if the node can be expanded.
 */
- ( BOOL )												outlineView:( NSOutlineView * )_povView isItemExpandable:( id )_iItem {
	return m_pmModel.Nodes()[size_t( ((NSNumber *)_iItem).integerValue )].vChildren.size() != 0;
}

/**
 * Gets the text of a cell.
 *
 * \param _povView The outline view.
 * \param _ptcColumn The column.
 * \param _iItem The node.
 * \return Returns the name or the details of the node.
 */
- ( id )												outlineView:( NSOutlineView * )_povView objectValueForTableColumn:( NSTableColumn * )_ptcColumn byItem:( id )_iItem {
	const auto & nThis = m_pmModel.Nodes()[size_t( ((NSNumber *)_iItem).integerValue )];
	return Ns( [_ptcColumn.identifier isEqualToString:@"0"] ? nThis.sName : nThis.sDetails );
}

/**
 * Colors a cell by how well its patch matches the ROM.
 *
 * \param _povView The outline view.
 * \param _iCell The cell.
 * \param _ptcColumn The column.
 * \param _iItem The node.
 */
- ( void )												outlineView:( NSOutlineView * )_povView willDisplayCell:( id )_iCell forTableColumn:( NSTableColumn * )_ptcColumn item:( id )_iItem {
	const uint32_t ui32Rgba = lsn::CPatchModel::ColorRgba( m_pmModel.Color( int( ((NSNumber *)_iItem).integerValue ) ) );
	if ( [_iCell isKindOfClass:[NSTextFieldCell class]] ) {
		NSTextFieldCell * ptfcCell = (NSTextFieldCell *)_iCell;
		ptfcCell.drawsBackground = (ui32Rgba & 0xFF) != 0;
		ptfcCell.backgroundColor = Color( ui32Rgba );
	}
}

/**
 * Passes the selection to the model.
 *
 * \param _nNotification The notification.
 */
- ( void )												outlineViewSelectionDidChange:( NSNotification * )_nNotification {
	if ( m_bSyncing ) { return; }
	m_pmModel.ClearSelection();
	NSIndexSet * pisRows = m_povTree.selectedRowIndexes;
	for ( NSUInteger I = pisRows.firstIndex; I != NSNotFound; I = [pisRows indexGreaterThanIndex:I] ) {
		id iItem = [m_povTree itemAtRow:NSInteger( I )];
		if ( iItem ) { m_pmModel.SetSelected( int( ((NSNumber *)iItem).integerValue ), true ); }
	}
	[self refresh];
}

/**
 * Passes the expanded node to the model.
 *
 * \param _nNotification The notification.
 */
- ( void )												outlineViewItemDidExpand:( NSNotification * )_nNotification {
	if ( m_bSyncing ) { return; }
	id iItem = _nNotification.userInfo[@"NSObject"];
	if ( iItem ) { m_pmModel.SetExpanded( int( ((NSNumber *)iItem).integerValue ), true ); }
}

/**
 * Passes the collapsed node to the model.
 *
 * \param _nNotification The notification.
 */
- ( void )												outlineViewItemDidCollapse:( NSNotification * )_nNotification {
	if ( m_bSyncing ) { return; }
	id iItem = _nNotification.userInfo[@"NSObject"];
	if ( iItem ) { m_pmModel.SetExpanded( int( ((NSNumber *)iItem).integerValue ), false ); }
}

/**
 * Enables the items of the context menu that apply.
 *
 * \param _pmMenu The context menu.
 */
- ( void )												menuNeedsUpdate:( NSMenu * )_pmMenu {
	const bool bHasItems = m_pmModel.HasItems();
	for ( NSMenuItem * pmiItem in _pmMenu.itemArray ) {
		switch ( pmiItem.tag ) {
			case LSN_PM_REVEAL_COMPATIBLE : {}		LSN_FALLTHROUGH
			case LSN_PM_SELECT_COMPATIBLE : {}		LSN_FALLTHROUGH
			case LSN_PM_REVEAL_CRC : { pmiItem.enabled = bHasItems; break; }
			case LSN_PM_EXPAND_SELECTED : { pmiItem.enabled = m_pmModel.AnySelectedHasUnexpandedChildren(); break; }
			case LSN_PM_EXPAND_ALL : { pmiItem.enabled = m_pmModel.AnyHasUnexpandedChildren(); break; }
			case LSN_PM_COLLAPSE_SELECTED : { pmiItem.enabled = m_pmModel.AnySelectedHasExpandedChildren(); break; }
			case LSN_PM_COLLAPSE_ALL : { pmiItem.enabled = m_pmModel.AnyHasExpandedChildren(); break; }
			default : {}
		}
	}
}

/**
 * Handles an item of the context menu.
 *
 * \param _pmiSender The menu item.
 */
- ( void )												context:( NSMenuItem * )_pmiSender {
	switch ( _pmiSender.tag ) {
		case LSN_PM_REVEAL_COMPATIBLE : { m_pmModel.RevealCompatible( false ); break; }
		case LSN_PM_SELECT_COMPATIBLE : { m_pmModel.RevealCompatible( true ); break; }
		case LSN_PM_REVEAL_CRC : { m_pmModel.RevealCrc(); break; }
		case LSN_PM_EXPAND_SELECTED : { m_pmModel.ExpandSelected(); break; }
		case LSN_PM_EXPAND_ALL : { m_pmModel.ExpandAll(); break; }
		case LSN_PM_COLLAPSE_SELECTED : { m_pmModel.CollapseSelected(); break; }
		case LSN_PM_COLLAPSE_ALL : { m_pmModel.CollapseAll(); break; }
		default : { return; }
	}
	[self reload];
}

/**
 * Loads the ROM whose path is typed.
 *
 * \param _nNotification The notification.
 */
- ( void )												controlTextDidChange:( NSNotification * )_nNotification {
	if ( _nNotification.object == m_ptfRom ) {
		m_pmModel.SetRomPath( Str( m_ptfRom.stringValue ) );
		[self refresh];
		[m_povTree reloadData];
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

/**
 * Asks a question with a warning alert.
 *
 * \param _pcText The UTF-8 question.
 * \return Returns YES if Yes was pressed.
 */
- ( BOOL )												ask:( const char * )_pcText {
	NSAlert * paAlert = [[NSAlert alloc] init];
	paAlert.alertStyle = NSAlertStyleWarning;
	paAlert.messageText = Ns( lsn::CPortableStrings::m_pcPatchWarnTitle );
	paAlert.informativeText = Ns( _pcText );
	[paAlert addButtonWithTitle:Ns( lsn::CPortableStrings::m_pcYes )];
	[paAlert addButtonWithTitle:Ns( lsn::CPortableStrings::m_pcNo )];
	return [paAlert runModal] == NSAlertFirstButtonReturn;
}

/**
 * Shows an error with a warning alert.
 *
 * \param _sText The UTF-8 message.
 */
- ( void )												error:( const std::string & )_sText {
	NSAlert * paAlert = [[NSAlert alloc] init];
	paAlert.alertStyle = NSAlertStyleWarning;
	paAlert.messageText = Ns( lsn::CPortableStrings::m_pcError );
	paAlert.informativeText = Ns( _sText );
	[paAlert runModal];
}

/**
 * Handles the buttons of the dialog.
 *
 * \param _pcSender The button.
 */
- ( void )												control:( NSControl * )_pcSender {
	using namespace lsn;
	switch ( _pcSender.tag ) {
		case LSN_PT_ROM_BROWSE : {
			NSOpenPanel * popPanel = [NSOpenPanel openPanel];
			popPanel.title = Ns( CPortableStrings::m_pcPatchTitle );
			popPanel.allowedFileTypes = @[ @"nes", @"NES", @"zip", @"ZIP" ];
			const std::string sFolder = m_pmModel.RomFolder();
			if ( sFolder.size() ) { popPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder )]; }
			if ( [popPanel runModal] != NSModalResponseOK || !popPanel.URL ) { break; }
			const std::string sPath = m_pmModel.RomPathForFile( Folder( popPanel.URL ) );
			m_ptfRom.stringValue = Ns( sPath );
			m_pmModel.SetRomPath( sPath );
			[self reload];
			break;
		}
		case LSN_PT_PATCH_BROWSE : {
			NSOpenPanel * popPanel = [NSOpenPanel openPanel];
			popPanel.title = Ns( CPortableStrings::m_pcPatchTitle );
			popPanel.allowedFileTypes = @[ @"ips", @"IPS", @"bps", @"BPS", @"zip", @"ZIP" ];
			const std::string sFolder = m_pmModel.PatchFolder();
			if ( sFolder.size() ) { popPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder )]; }
			if ( [popPanel runModal] != NSModalResponseOK || !popPanel.URL ) { break; }
			m_pmModel.LoadPatches( Folder( popPanel.URL ) );
			[self reload];
			break;
		}
		case LSN_PT_QUICK : {
			[self quickPatch];
			[self reload];
			break;
		}
		default : {}
	}
}

/**
 * Applies the selected patches with their default names, after a warning if a patch is not known to match the ROM.
 */
- ( void )												quickPatch {
	using namespace lsn;
	bool bWarn = false;
	const auto vTargets = m_pmModel.QuickTargets( bWarn );
	if ( vTargets.empty() || !m_pmModel.RomLoaded() ) { return; }
	if ( vTargets.size() == 1 ) {
		if ( bWarn && ![self ask:CPortableStrings::m_pcPatchWarnIncompatible1] ) { return; }
		NSSavePanel * pspPanel = [NSSavePanel savePanel];
		pspPanel.allowedFileTypes = @[ @"nes" ];
		const std::string sFolder = m_pmModel.OutputFolder();
		if ( sFolder.size() ) { pspPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder )]; }
		pspPanel.nameFieldStringValue = Ns( m_pmModel.DefaultOutputName( vTargets[0] ) );
		if ( [pspPanel runModal] != NSModalResponseOK || !pspPanel.URL ) { return; }
		std::string sPath = Folder( pspPanel.URL );
		std::filesystem::path pPath( std::u8string( sPath.begin(), sPath.end() ) );
		if ( !pPath.has_extension() ) { pPath += ".nes"; }
		const std::u8string u8Out = pPath.u8string();
		const std::u8string u8Folder = pPath.parent_path().u8string();
		m_pmModel.SetOutputFolder( std::string( u8Folder.begin(), u8Folder.end() ) );
		const std::string sError = m_pmModel.Patch( vTargets[0], std::string( u8Out.begin(), u8Out.end() ) );
		if ( sError.size() ) { [self error:sError]; }
		return;
	}
	if ( bWarn && ![self ask:CPortableStrings::m_pcPatchWarnIncompatibleX] ) { return; }
	NSOpenPanel * popPanel = [NSOpenPanel openPanel];
	popPanel.title = Ns( CPortableStrings::m_pcOutputFolder );
	popPanel.canChooseDirectories = YES;
	popPanel.canChooseFiles = NO;
	popPanel.canCreateDirectories = YES;
	const std::string sStart = m_pmModel.OutputFolder();
	if ( sStart.size() ) { popPanel.directoryURL = [NSURL fileURLWithPath:Ns( sStart )]; }
	if ( [popPanel runModal] != NSModalResponseOK || !popPanel.URL ) { return; }
	const std::string sFolder = Folder( popPanel.URL );
	m_pmModel.SetOutputFolder( sFolder );
	for ( int iNode : vTargets ) {
		const std::string sError = m_pmModel.Patch( iNode, m_pmModel.NewFilePath( sFolder, iNode ) );
		if ( sError.size() ) {
			[self error:sError];
			break;
		}
	}
}

@end

namespace lsn {

	/**
	 * Shows the Patch dialog (modal).
	 *
	 * \param _oOptions The options holding the folders used by the dialog.
	 */
	void CMacPatchDialog::Show( LSN_OPTIONS &_oOptions ) {
		LSNPatchDialog * ppdDialog = [[LSNPatchDialog alloc] init];
		[ppdDialog runWithOptions:&_oOptions];
	}

}

#endif
