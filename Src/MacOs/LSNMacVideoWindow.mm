#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

#include "LSNMacVideoWindow.h"
#include "LSNMacUi.h"
#include "../Portable/LSNPortableStrings.h"
#include "../Portable/LSNPortableVideoLayout.h"

#include <string>
#include <vector>

using namespace lsn::macui;

namespace {

	/**
	 * The tags of the controls of the Video Options dialog.  A control's tag is its page's base (LSN_VT_PAGE_BASE + page *
	 *	LSN_VT_PAGE_STRIDE) plus its offset.
	 */
	enum LSN_VIDEO_TAGS : NSInteger {
		LSN_VT_OK												= 1,		/**< The OK button. */
		LSN_VT_CANCEL,														/**< The Cancel button. */
		LSN_VT_PAGE_BASE										= 1000,		/**< The base tag of the first page. */
		LSN_VT_PAGE_STRIDE										= 1000,		/**< The distance between the tags of one page and the next. */
		LSN_VT_PRESET											= 2,		/**< The preset combo box of a page. */
		LSN_VT_DEFAULTS,													/**< The Defaults button of a page. */
		LSN_VT_CONV_DEFAULTS,												/**< The Defaults button of a group box. */
		LSN_VT_FIELD											= 100,		/**< The first field of a page. */
		LSN_VT_FIELD_STRIDE										= 4,		/**< The distance between the tags of one field and the next. */
	};

}

/**
 * Class LSNVideoFlippedView
 * \brief A view with a top-left origin, like the layouts.
 *
 * Description: A view with a top-left origin, like the layouts.
 */
@interface LSNVideoFlippedView : NSView
@end

@implementation LSNVideoFlippedView
/**
 * Makes the view use a top-left origin, like the layouts.
 *
 * \return Returns YES.
 */
- ( BOOL )												isFlipped { return YES; }
@end

/**
 * Class LSNVideoSwatchView
 * \brief Draws the swatches of a palette (with their indices, optionally).
 *
 * Description: Draws the swatches of a palette (with their indices, optionally).
 */
@interface LSNVideoSwatchView : NSView {
	std::vector<uint32_t>								m_vColors;		/**< The colors (0xRRGGBB). */
	BOOL												m_bIndices;		/**< Whether the indices are drawn on the swatches. */
}
/**
 * Sets the colors shown by the palette swatches and redraws them if they changed.
 *
 * \param _vColors The colors (0xAARRGGBB).
 * \param _bIndices YES to show the index of each color.
 */
- ( void )												setColors:( const std::vector<uint32_t> & )_vColors indices:( BOOL )_bIndices;
@end

@implementation LSNVideoSwatchView

/**
 * Makes the view use a top-left origin, like the layouts.
 *
 * \return Returns YES.
 */
- ( BOOL )												isFlipped { return YES; }

/**
 * Sets the colors shown by the palette swatches and redraws them if they changed.
 *
 * \param _vColors The colors (0xAARRGGBB).
 * \param _bIndices YES to show the index of each color.
 */
- ( void )												setColors:( const std::vector<uint32_t> & )_vColors indices:( BOOL )_bIndices {
	if ( m_vColors == _vColors && m_bIndices == _bIndices ) { return; }
	m_vColors = _vColors;
	m_bIndices = _bIndices;
	[self setNeedsDisplay:YES];
}

/**
 * Draws the palette swatches.
 *
 * \param _rDirty The area to draw.
 */
- ( void )												drawRect:( NSRect )_rDirty {
	const NSRect rBounds = self.bounds;
	[[NSColor controlBackgroundColor] setFill];
	NSRectFill( rBounds );
	const size_t sTotal = m_vColors.size();
	if ( sTotal ) {
		const NSInteger iCols = sTotal <= 64 ? 16 : 32;
		const NSInteger iRows = NSInteger( (sTotal + size_t( iCols ) - 1) / size_t( iCols ) );
		const CGFloat fCellW = rBounds.size.width / CGFloat( iCols );
		const CGFloat fCellH = rBounds.size.height / CGFloat( iRows );
		NSFont * pfFont = [NSFont monospacedDigitSystemFontOfSize:9.0 weight:NSFontWeightRegular];
		for ( size_t I = 0; I < sTotal; ++I ) {
			const uint32_t ui32Color = m_vColors[I];
			const NSRect rCell = NSMakeRect( CGFloat( I % size_t( iCols ) ) * fCellW, CGFloat( I / size_t( iCols ) ) * fCellH, fCellW, fCellH );
			[[NSColor colorWithSRGBRed:CGFloat( (ui32Color >> 16) & 0xFF ) / 255.0 green:CGFloat( (ui32Color >> 8) & 0xFF ) / 255.0
				blue:CGFloat( ui32Color & 0xFF ) / 255.0 alpha:1.0] setFill];
			NSRectFill( rCell );
			if ( m_bIndices && fCellH >= 12.0 ) {
				const uint32_t ui32Luma = ((ui32Color >> 16) & 0xFF) * 299 + ((ui32Color >> 8) & 0xFF) * 587 + (ui32Color & 0xFF) * 114;
				NSDictionary * pdAttr = @{ NSFontAttributeName : pfFont,
					NSForegroundColorAttributeName : (ui32Luma > 128000 ? [NSColor blackColor] : [NSColor whiteColor]) };
				NSString * psIdx = [NSString stringWithFormat:@"%02X", unsigned( I )];
				const NSSize sText = [psIdx sizeWithAttributes:pdAttr];
				[psIdx drawAtPoint:NSMakePoint( NSMidX( rCell ) - sText.width / 2.0, NSMidY( rCell ) - sText.height / 2.0 ) withAttributes:pdAttr];
			}
		}
	}
	[[NSColor gridColor] setStroke];
	NSFrameRect( rBounds );
}

@end

/**
 * Class LSNVideoDialog
 * \brief The Video Options dialog.
 *
 * Description: The Video Options dialog.
 */
@interface LSNVideoDialog : NSObject <NSWindowDelegate, NSTextFieldDelegate, NSTabViewDelegate> {
	lsn::CVideoOptionsModel								m_vomModel;		/**< The model of the dialog. */
	std::vector<lsn::CPortableVideoLayout::LSN_PAGE_RECTS>
														m_vRects;		/**< The layouts of the pages. */
	NSWindow *											m_pwWindow;		/**< The window. */
	NSTabView *											m_ptvTabs;		/**< The tabs of the pages. */
	NSTabView *											m_ptvSub[2];	/**< The tabs of the kinds of settings (one tab view for the global settings, one for the per-game settings). */
	NSButton *											m_pbPerGame;	/**< The Per-Game check box. */
	NSMutableDictionary<NSNumber *, NSView *> *			m_pdControls;	/**< The controls, by tag. */
	BOOL												m_bOk;			/**< Set when the dialog is closed with OK. */
	BOOL												m_bUpdating;	/**< Set while the controls are updated from the model. */
}
/**
 * Shows the Video dialog (modal).
 *
 * \param _ppeEmu The emulator whose video options are edited.
 * \return Returns YES if OK was pressed.
 */
- ( BOOL )												runWithEmulator:( lsn::CPortableEmulator * )_ppeEmu;
@end

@implementation LSNVideoDialog

/**
 * Remembers a control by tag.
 *
 * \param _pvView The control.
 * \param _iTag The tag.
 */
- ( void )												keep:( NSView * )_pvView tag:( NSInteger )_iTag {
	m_pdControls[@( _iTag )] = _pvView;
}

/**
 * Gets a control by tag.
 *
 * \param _iTag The tag.
 * \return Returns the control, or nil.
 */
- ( NSView * )											ctrl:( NSInteger )_iTag {
	return m_pdControls[@( _iTag )];
}

/**
 * Creates the controls of a page.
 *
 * \param _sPage The page index.
 * \return Returns the view of the page.
 */
- ( NSView * )											buildPage:( size_t )_sPage {
	using namespace lsn;
	const auto & prPage = m_vRects[_sPage];
	const NSInteger iBase = LSN_VT_PAGE_BASE + NSInteger( _sPage ) * LSN_VT_PAGE_STRIDE;
	SEL sAction = @selector( control: );
	LSNVideoFlippedView * pvPage = [[LSNVideoFlippedView alloc] initWithFrame:NSMakeRect( 0, 0, prPage.iW, prPage.iH )];
	if ( prPage.bPresets ) {
		NSTextField * ptfLabel = Label( pvPage, prPage.rPresetLabel, CPortableStrings::m_pcVoRegionalPreset );
		ptfLabel.toolTip = Ns( CPortableStrings::m_pcVoTtRegionalPreset );
		NSPopUpButton * ppbPreset = Popup( pvPage, prPage.rPreset, self, sAction, iBase + LSN_VT_PRESET );
		ppbPreset.toolTip = ptfLabel.toolTip;
		[self keep:ppbPreset tag:iBase + LSN_VT_PRESET];
	}
	for ( const auto & grGroup : prPage.vGroups ) {
		Group( pvPage, grGroup.rGroup, grGroup.sLabel );
		for ( const auto & rrRow : grGroup.vRows ) {
			const NSInteger iField = iBase + LSN_VT_FIELD + NSInteger( rrRow.vfField ) * LSN_VT_FIELD_STRIDE;
			NSString * psTip = Ns( CVideoOptionsModel::ToolTip( rrRow.vfField ) );
			NSView * pvCtrl = nil;
			switch ( CVideoOptionsFields::Info( rrRow.vfField ).vftType ) {
				case CVideoOptionsFields::LSN_VFT_COMBO : {
					NSTextField * ptfLabel = Label( pvPage, rrRow.rLabel, "" );
					[self keep:ptfLabel tag:iField + 1];
					pvCtrl = Popup( pvPage, rrRow.rControl, self, sAction, iField );
					ptfLabel.toolTip = psTip;
					break;
				}
				case CVideoOptionsFields::LSN_VFT_CHECK : {
					pvCtrl = Check( pvPage, rrRow.rControl, "", self, sAction, iField );
					break;
				}
				case CVideoOptionsFields::LSN_VFT_DISPLAY : {
					pvCtrl = [[LSNVideoSwatchView alloc] initWithFrame:R( rrRow.rControl )];
					[pvPage addSubview:pvCtrl];
					break;
				}
				default : {
					NSTextField * ptfLabel = Label( pvPage, rrRow.rLabel, "" );
					[self keep:ptfLabel tag:iField + 1];
					pvCtrl = Edit( pvPage, rrRow.rControl, self, iField );
					ptfLabel.toolTip = psTip;
				}
			}
			if ( !rrRow.bDesc ) { pvCtrl.toolTip = psTip; }
			[self keep:pvCtrl tag:iField];
			if ( rrRow.bDesc ) {
				NSTextField * ptfDesc = [NSTextField wrappingLabelWithString:psTip];
				ptfDesc.frame = R( rrRow.rDesc, 2 );
				ptfDesc.selectable = NO;
				[pvPage addSubview:ptfDesc];
				[self keep:ptfDesc tag:iField + 2];
			}
			if ( rrRow.vfCompanion != CVideoOptionsFields::LSN_VF_TOTAL ) {
				const NSInteger iCompanion = iBase + LSN_VT_FIELD + NSInteger( rrRow.vfCompanion ) * LSN_VT_FIELD_STRIDE;
				NSTextField * ptfEdit = Edit( pvPage, rrRow.rCompanion, self, iCompanion );
				ptfEdit.toolTip = Ns( CVideoOptionsModel::ToolTip( rrRow.vfCompanion ) );
				[self keep:ptfEdit tag:iCompanion];
				NSTextField * ptfResult = [NSTextField wrappingLabelWithString:@""];
				ptfResult.frame = R( rrRow.rResult, 2 );
				ptfResult.selectable = YES;
				[pvPage addSubview:ptfResult];
				[self keep:ptfResult tag:iCompanion + 1];
			}
		}
		if ( grGroup.bDefaults ) {
			NSButton * pbConv = Button( pvPage, grGroup.rDefaults, CPortableStrings::m_pcVoRestoreDefaults, self, sAction, iBase + LSN_VT_CONV_DEFAULTS );
			pbConv.toolTip = Ns( CPortableStrings::m_pcVoTtRestoreConvDefaults );
			[self keep:pbConv tag:iBase + LSN_VT_CONV_DEFAULTS];
		}
	}
	NSButton * pbDefaults = Button( pvPage, prPage.rDefaults, CPortableStrings::m_pcVoRestoreDefaults, self, sAction, iBase + LSN_VT_DEFAULTS );
	pbDefaults.toolTip = Ns( _sPage == 0 ? CPortableStrings::m_pcVoTtRestoreHostDefaults : CPortableStrings::m_pcVoTtRestoreDefaults );
	[self keep:pbDefaults tag:iBase + LSN_VT_DEFAULTS];
	return pvPage;
}

/**
 * Shows the Video dialog (modal).
 *
 * \param _ppeEmu The emulator whose video options are edited.
 * \return Returns YES if OK was pressed.
 */
- ( BOOL )												runWithEmulator:( lsn::CPortableEmulator * )_ppeEmu {
	using namespace lsn;
	m_vomModel.Init( _ppeEmu );
	m_pdControls = [NSMutableDictionary dictionary];
	const int iM = CPortableInputLayouts::LSN_M;
	int iSettingsW = 0, iSettingsH = 0;
	for ( size_t P = 0; P < m_vomModel.PageCount(); ++P ) {
		m_vRects.push_back( CPortableVideoLayout::Page( m_vomModel.Page( P ) ) );
		if ( P ) {
			iSettingsW = std::max( iSettingsW, m_vRects[P].iW );
			iSettingsH = std::max( iSettingsH, m_vRects[P].iH );
		}
	}
	std::vector<std::string> vKinds;
	for ( size_t K = 0; K < CVideoOptionsModel::KindCount(); ++K ) { vKinds.push_back( m_vomModel.Page( CVideoOptionsModel::SettingsPage( true, K ) ).sName ); }

	std::vector<NSView *> vTop;
	vTop.push_back( [self buildPage:0] );
	int iInnerW = m_vRects[0].iW, iInnerH = m_vRects[0].iH;
	for ( int G = 0; G < 2; ++G ) {
		std::vector<NSView *> vSub;
		for ( size_t K = 0; K < CVideoOptionsModel::KindCount(); ++K ) { vSub.push_back( [self buildPage:CVideoOptionsModel::SettingsPage( G == 0, K )] ); }
		LSNVideoFlippedView * pvHolder = [[LSNVideoFlippedView alloc] initWithFrame:NSMakeRect( 0, 0, 100, 100 )];
		m_ptvSub[G] = Tabs( pvHolder, NSMakePoint( iM, iM ), vSub, vKinds, iSettingsW, iSettingsH );
		m_ptvSub[G].delegate = self;
		[m_ptvSub[G] selectTabViewItemAtIndex:NSInteger( m_vomModel.StartKind() )];
		const NSRect rSub = m_ptvSub[G].frame;
		[pvHolder setFrameSize:NSMakeSize( NSMaxX( rSub ) + iM, NSMaxY( rSub ) + iM )];
		iInnerW = std::max( iInnerW, int( pvHolder.frame.size.width ) );
		iInnerH = std::max( iInnerH, int( pvHolder.frame.size.height ) );
		vTop.push_back( pvHolder );
	}

	LSNVideoFlippedView * pvContent = [[LSNVideoFlippedView alloc] initWithFrame:NSMakeRect( 0, 0, 100, 100 )];
	const int iTabsY = iM + CPortableInputLayouts::LSN_LABEL + iM;
	m_ptvTabs = Tabs( pvContent, NSMakePoint( iM, iTabsY ), vTop, { CPortableStrings::m_pcVoOutput, CPortableStrings::m_pcVoGlobal, CPortableStrings::m_pcVoPerGame }, iInnerW, iInnerH );
	m_ptvTabs.delegate = self;
	const NSRect rTabs = m_ptvTabs.frame;
	const int iW = int( rTabs.size.width ) + iM * 2;
	m_pbPerGame = Check( pvContent, { iW - iM - 220, iM, 220, CPortableInputLayouts::LSN_LABEL }, CPortableStrings::m_pcVoPerGame, self, @selector( perGame: ), 0 );
	m_pbPerGame.state = m_vomModel.PerGameInUse() ? NSControlStateValueOn : NSControlStateValueOff;
	m_pbPerGame.enabled = m_vomModel.PerGameAvailable();
	[m_ptvTabs selectTabViewItemAtIndex:m_vomModel.PerGameInUse() ? 2 : 1];
	const int iButtonsY = int( NSMaxY( rTabs ) ) + iM;
	const int iBtnW = CPortableInputLayouts::LSN_BUTTON_W;
	NSButton * pbOk = Button( pvContent, { iW - iM - iBtnW * 2 - iM, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcOk, self, @selector( control: ), LSN_VT_OK );
	pbOk.keyEquivalent = @"\r";
	NSButton * pbCancel = Button( pvContent, { iW - iM - iBtnW, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcCancel, self, @selector( control: ), LSN_VT_CANCEL );
	pbCancel.keyEquivalent = @"\033";
	const int iH = iButtonsY + CPortableInputLayouts::LSN_CTRL + iM;
	[pvContent setFrameSize:NSMakeSize( iW, iH )];

	m_pwWindow = MakeWindow( CPortableStrings::m_pcVideoOptions, NSMakeSize( iW, iH ), pvContent );
	m_pwWindow.delegate = self;
	for ( size_t P = 0; P < m_vomModel.PageCount(); ++P ) { [self refreshPage:P]; }
	[NSApp runModalForWindow:m_pwWindow];
	[m_pwWindow orderOut:nil];
	if ( !m_bOk ) { m_vomModel.Cancel(); }
	return m_bOk;
}

/**
 * Gets the page shown by the selected tabs.
 *
 * \return Returns the page index.
 */
- ( size_t )											currentPage {
	using namespace lsn;
	const NSInteger iTop = [m_ptvTabs indexOfTabViewItem:m_ptvTabs.selectedTabViewItem];
	if ( iTop <= 0 ) { return 0; }
	NSTabView * ptvSub = m_ptvSub[iTop == 1 ? 0 : 1];
	const NSInteger iKind = [ptvSub indexOfTabViewItem:ptvSub.selectedTabViewItem];
	return CVideoOptionsModel::SettingsPage( iTop == 1, iKind < 0 ? 0 : size_t( iKind ) );
}

/**
 * Updates the controls of a page from the model.
 *
 * \param _sPage The page index.
 */
- ( void )												refreshPage:( size_t )_sPage {
	using namespace lsn;
	m_bUpdating = YES;
	const NSInteger iBase = LSN_VT_PAGE_BASE + NSInteger( _sPage ) * LSN_VT_PAGE_STRIDE;
	const bool bCanEdit = m_vomModel.CanEdit( _sPage );
	const auto & prPage = m_vRects[_sPage];
	if ( prPage.bPresets ) { SetItems( (NSPopUpButton *)[self ctrl:iBase + LSN_VT_PRESET], m_vomModel.RegionNames( _sPage ), m_vomModel.RegionIndex( _sPage ) ); }
	((NSControl *)[self ctrl:iBase + LSN_VT_DEFAULTS]).enabled = bCanEdit;
	((NSControl *)[self ctrl:iBase + LSN_VT_CONV_DEFAULTS]).enabled = bCanEdit && CVideoOptionsFields::GpuAvailable();
	for ( const auto & grGroup : prPage.vGroups ) {
		for ( const auto & rrRow : grGroup.vRows ) {
			const NSInteger iField = iBase + LSN_VT_FIELD + NSInteger( rrRow.vfField ) * LSN_VT_FIELD_STRIDE;
			const bool bEnabled = m_vomModel.Editable( _sPage, rrRow.vfField );
			if ( rrRow.vfCompanion != CVideoOptionsFields::LSN_VF_TOTAL ) {
				const NSInteger iCompanion = iBase + LSN_VT_FIELD + NSInteger( rrRow.vfCompanion ) * LSN_VT_FIELD_STRIDE;
				const bool bCompanion = m_vomModel.Editable( _sPage, rrRow.vfCompanion );
				NSTextField * ptfEdit = (NSTextField *)[self ctrl:iCompanion];
				if ( !ptfEdit.currentEditor ) { SetText( ptfEdit, m_vomModel.Text( _sPage, rrRow.vfCompanion ) ); }
				ptfEdit.enabled = bCompanion;
				NSTextField * ptfResult = (NSTextField *)[self ctrl:iCompanion + 1];
				SetText( ptfResult, m_vomModel.ResultText( _sPage, rrRow.vfCompanion ) );
				ptfResult.textColor = bCompanion ? [NSColor labelColor] : [NSColor disabledControlTextColor];
			}
			NSView * pvCtrl = [self ctrl:iField];
			NSTextField * ptfLabel = (NSTextField *)[self ctrl:iField + 1];
			if ( ptfLabel ) {
				SetText( ptfLabel, m_vomModel.Label( _sPage, rrRow.vfField ) );
				ptfLabel.textColor = bEnabled ? [NSColor labelColor] : [NSColor disabledControlTextColor];
			}
			NSTextField * ptfDesc = (NSTextField *)[self ctrl:iField + 2];
			if ( ptfDesc ) { ptfDesc.textColor = bEnabled ? [NSColor secondaryLabelColor] : [NSColor disabledControlTextColor]; }
			switch ( CVideoOptionsFields::Info( rrRow.vfField ).vftType ) {
				case CVideoOptionsFields::LSN_VFT_COMBO : {
					SetItems( (NSPopUpButton *)pvCtrl, m_vomModel.Choices( _sPage, rrRow.vfField ), m_vomModel.ChoiceIndex( _sPage, rrRow.vfField ) );
					break;
				}
				case CVideoOptionsFields::LSN_VFT_CHECK : {
					SetTitle( (NSButton *)pvCtrl, m_vomModel.Label( _sPage, rrRow.vfField ) );
					((NSButton *)pvCtrl).state = m_vomModel.Checked( _sPage, rrRow.vfField ) ? NSControlStateValueOn : NSControlStateValueOff;
					break;
				}
				case CVideoOptionsFields::LSN_VFT_DISPLAY : {
					[(LSNVideoSwatchView *)pvCtrl setColors:m_vomModel.PaletteColors( _sPage ) indices:m_vomModel.ShowIndices( _sPage )];
					break;
				}
				default : {
					NSTextField * ptfEdit = (NSTextField *)pvCtrl;
					if ( !ptfEdit.currentEditor ) { SetText( ptfEdit, m_vomModel.Text( _sPage, rrRow.vfField ) ); }
				}
			}
			if ( [pvCtrl isKindOfClass:[NSControl class]] ) { ((NSControl *)pvCtrl).enabled = bEnabled; }
		}
	}
	m_bUpdating = NO;
}

/**
 * Turns per-game settings on or off and shows the matching tabs.
 *
 * \param _pbSender The Per-Game check box.
 */
- ( void )												perGame:( NSButton * )_pbSender {
	m_vomModel.SetPerGame( _pbSender.state == NSControlStateValueOn );
	[m_ptvTabs selectTabViewItemAtIndex:(_pbSender.state == NSControlStateValueOn) ? 2 : 1];
	[self refreshPage:[self currentPage]];
}

/**
 * Updates the controls of the page that is shown.
 *
 * \param _ptvTabView The tab view.
 * \param _ptviItem The selected tab.
 */
- ( void )												tabView:( NSTabView * )_ptvTabView didSelectTabViewItem:( NSTabViewItem * )_ptviItem {
	if ( m_pwWindow ) { [self refreshPage:[self currentPage]]; }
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
 * Applies the text of an edited field.
 *
 * \param _nNotification The notification.
 */
- ( void )												controlTextDidChange:( NSNotification * )_nNotification {
	if ( m_bUpdating ) { return; }
	[self apply:(NSControl *)_nNotification.object];
}

/**
 * Shows the value actually used when editing of a field ends.
 *
 * \param _nNotification The notification.
 */
- ( void )												controlTextDidEndEditing:( NSNotification * )_nNotification {
	if ( m_bUpdating ) { return; }
	const NSInteger iTag = ((NSControl *)_nNotification.object).tag;
	if ( iTag >= LSN_VT_PAGE_BASE ) { [self refreshPage:size_t( (iTag - LSN_VT_PAGE_BASE) / LSN_VT_PAGE_STRIDE )]; }
}

/**
 * Applies a change to a button, check box, or pop-up button.
 *
 * \param _pcSender The control.
 */
- ( void )												control:( NSControl * )_pcSender {
	if ( m_bUpdating ) { return; }
	[self apply:_pcSender];
}

/**
 * Passes the value of a control to the model (or handles OK, Cancel, and the Defaults buttons).
 *
 * \param _pcSender The control.
 */
- ( void )												apply:( NSControl * )_pcSender {
	using namespace lsn;
	const NSInteger iTag = _pcSender.tag;
	if ( iTag == LSN_VT_OK ) {
		m_bOk = YES;
		[m_pwWindow makeFirstResponder:nil];
		[NSApp stopModalWithCode:NSModalResponseOK];
		return;
	}
	if ( iTag == LSN_VT_CANCEL ) {
		[NSApp stopModalWithCode:NSModalResponseCancel];
		return;
	}
	if ( iTag < LSN_VT_PAGE_BASE ) { return; }
	const size_t sPage = size_t( (iTag - LSN_VT_PAGE_BASE) / LSN_VT_PAGE_STRIDE );
	const NSInteger iLocal = (iTag - LSN_VT_PAGE_BASE) % LSN_VT_PAGE_STRIDE;
	if ( sPage >= m_vomModel.PageCount() ) { return; }
	if ( iLocal == LSN_VT_PRESET ) { m_vomModel.SetRegion( sPage, int( ((NSPopUpButton *)_pcSender).indexOfSelectedItem ) ); }
	else if ( iLocal == LSN_VT_DEFAULTS ) { m_vomModel.RestoreDefaults( sPage ); }
	else if ( iLocal == LSN_VT_CONV_DEFAULTS ) { m_vomModel.RestoreConvolutionDefaults( sPage ); }
	else if ( iLocal >= LSN_VT_FIELD && (iLocal - LSN_VT_FIELD) % LSN_VT_FIELD_STRIDE == 0 ) {
		const auto vfField = CVideoOptionsFields::LSN_VIDEO_FIELD( (iLocal - LSN_VT_FIELD) / LSN_VT_FIELD_STRIDE );
		switch ( CVideoOptionsFields::Info( vfField ).vftType ) {
			case CVideoOptionsFields::LSN_VFT_COMBO : {
				if ( m_vomModel.SetChoice( sPage, vfField, int( ((NSPopUpButton *)_pcSender).indexOfSelectedItem ) ) == CVideoOptionsModel::LSN_CR_FROM_FILE ) {
					NSOpenPanel * popPanel = [NSOpenPanel openPanel];
					popPanel.title = Ns( CPortableStrings::m_pcVoPalTypes );
					popPanel.allowedFileTypes = @[ @"pal", @"PAL", @"fpal", @"FPAL" ];
					const std::string sFolder = m_vomModel.PaletteFolder( sPage );
					if ( sFolder.size() ) { popPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder ) isDirectory:YES]; }
					if ( [popPanel runModal] == NSModalResponseOK && popPanel.URL ) {
						m_vomModel.SetPaletteFile( sPage, Str( popPanel.URL.path ) );
					}
				}
				break;
			}
			case CVideoOptionsFields::LSN_VFT_CHECK : {
				m_vomModel.SetChecked( sPage, vfField, ((NSButton *)_pcSender).state == NSControlStateValueOn );
				break;
			}
			case CVideoOptionsFields::LSN_VFT_FLOAT : {}		LSN_FALLTHROUGH
			case CVideoOptionsFields::LSN_VFT_INT : {}			LSN_FALLTHROUGH
			case CVideoOptionsFields::LSN_VFT_TEXT : {
				m_vomModel.SetText( sPage, vfField, Str( _pcSender.stringValue ) );
				break;
			}
			default : {}
		}
	}
	[self refreshPage:sPage];
}

@end

namespace lsn {

	/**
	 * Shows the Video dialog (modal).
	 *
	 * \param _peEmu The emulator whose video options are edited.
	 * \return Returns true if OK was pressed.
	 */
	bool CMacVideoDialog::Show( CPortableEmulator &_peEmu ) {
		LSNVideoDialog * pvdDialog = [[LSNVideoDialog alloc] init];
		return [pvdDialog runWithEmulator:&_peEmu];
	}

}

#endif
