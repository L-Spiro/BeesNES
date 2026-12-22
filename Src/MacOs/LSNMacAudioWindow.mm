#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

#include "LSNMacAudioWindow.h"
#include "LSNMacUi.h"
#include "../Portable/LSNPortableAudioLayouts.h"
#include "../Portable/LSNPortableStrings.h"

#include <string>
#include <vector>

using namespace lsn::macui;

namespace {

	/**
	 * The tags of the controls of the Audio Options dialog.  A control's tag is its page's base (LSN_AT_PAGE * (page + 1), or
	 *	LSN_AT_RECORDING) plus its LSN_AI_* or LSN_AR_* offset.
	 */
	enum LSN_AUDIO_TAGS : NSInteger {
		LSN_AT_OK												= 1,	/**< The OK button. */
		LSN_AT_CANCEL,													/**< The Cancel button. */
		LSN_AT_PAGE												= 100,	/**< The base tag of the General pages (global, then per-game). */
		LSN_AT_RECORDING										= 300,	/**< The base tag of the Recording page. */

		LSN_AI_DEVICE											= 1,	/**< The output-device combo box. */
		LSN_AI_ENABLED,													/**< The Enabled check box. */
		LSN_AI_FORMAT,													/**< The output-format combo box. */
		LSN_AI_DITHER,													/**< The Dither check box. */
		LSN_AI_PRESET,													/**< The preset combo box. */
		LSN_AI_INVERT,													/**< The Invert check box. */
		LSN_AI_SIGNAL_INTERFERENCE,										/**< The Signal Interference check box. */
		LSN_AI_RP2A03,													/**< The RP2A03 check box. */
		LSN_AI_TRACK											= 10,	/**< The first track bar. */
		LSN_AI_TRACK_EDIT										= 20,	/**< The first field beside a track bar. */
		LSN_AI_FILTER											= 30,	/**< The first filter field. */
		LSN_AI_FILTER_CHECK										= 35,	/**< The first filter check box. */
		LSN_AI_LABEL											= 40,	/**< The first label. */

		LSN_AR_PATH												= 1,	/**< The path field of a stream. */
		LSN_AR_BROWSE,													/**< The Browse button of a stream. */
		LSN_AR_HZ,														/**< The sample-rate field of a stream. */
		LSN_AR_ENABLED,													/**< The Enabled check box of a stream. */
		LSN_AR_FORMAT,													/**< The format combo box of a stream. */
		LSN_AR_BITS,													/**< The bits combo box of a stream. */
		LSN_AR_DITHER,													/**< The Dither check box of a stream. */
		LSN_AR_START,													/**< The start-condition combo box of a stream. */
		LSN_AR_END,														/**< The end-condition combo box of a stream. */
		LSN_AR_START_PARM,												/**< The start-condition parameter field of a stream. */
		LSN_AR_END_PARM,												/**< The end-condition parameter field of a stream. */
		LSN_AR_PATH_LABEL,												/**< The path label of a stream. */
		LSN_AR_HZ_LABEL,												/**< The sample-rate label of a stream. */
		LSN_AR_FORMAT_LABEL,											/**< The format label of a stream. */
		LSN_AR_BITS_LABEL,												/**< The bits label of a stream. */
		LSN_AR_START_LABEL,												/**< The start-condition label of a stream. */
		LSN_AR_END_LABEL,												/**< The end-condition label of a stream. */
		LSN_AR_STRIDE											= 20,	/**< The distance between the tags of one stream and the next. */
		LSN_AR_META_FORMAT										= 60,	/**< The metadata-format combo box. */
		LSN_AR_META_ENABLED,											/**< The metadata Enabled check box. */
		LSN_AR_META_ALL,												/**< The All button of the metadata. */
		LSN_AR_META_NONE,												/**< The None button of the metadata. */
		LSN_AR_META												= 70,	/**< The first metadata check box. */
	};

}

/**
 * Class LSNAudioFlippedView
 * \brief A view with a top-left origin, like the layouts.
 *
 * Description: A view with a top-left origin, like the layouts.
 */
@interface LSNAudioFlippedView : NSView
@end

@implementation LSNAudioFlippedView
/**
 * Makes the view use a top-left origin, like the layouts.
 *
 * \return Returns YES.
 */
- ( BOOL )												isFlipped { return YES; }
@end

/**
 * Class LSNAudioDialog
 * \brief The Audio Options dialog.
 *
 * Description: The Audio Options dialog.
 */
@interface LSNAudioDialog : NSObject <NSWindowDelegate, NSTextFieldDelegate> {
	lsn::CAudioPageModel								m_apmPages[2];		/**< The models of the General pages (global and per-game). */
	lsn::CAudioRecordingModel							m_armRecording;		/**< The model of the Recording page. */
	lsn::LSN_OPTIONS *									m_poOptions;		/**< The options being edited. */
	NSWindow *											m_pwWindow;			/**< The window. */
	NSTabView *											m_ptvTabs;			/**< The tabs of the pages. */
	NSButton *											m_pbPerGame;		/**< The Per-Game check box. */
	NSMutableDictionary<NSNumber *, NSView *> *			m_pdControls;		/**< The controls, by tag. */
	BOOL												m_bOk;				/**< Set when the dialog is closed with OK. */
	BOOL												m_bUpdating;		/**< Set while the controls are updated from the models. */
}
/**
 * Shows the Audio dialog (modal).
 *
 * \param _poOptions The options to edit.
 * \param _dApuHz The APU clock rate, the sample rate of the raw stream.
 * \return Returns YES if OK was pressed.
 */
- ( BOOL )												runWithOptions:( lsn::LSN_OPTIONS * )_poOptions apuHz:( double )_dApuHz;
@end

@implementation LSNAudioDialog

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
 * Shows the Audio dialog (modal).
 *
 * \param _poOptions The options to edit.
 * \param _dApuHz The APU clock rate, the sample rate of the raw stream.
 * \return Returns YES if OK was pressed.
 */
- ( BOOL )												runWithOptions:( lsn::LSN_OPTIONS * )_poOptions apuHz:( double )_dApuHz {
	using namespace lsn;
	m_poOptions = _poOptions;
	m_apmPages[0].Init( &_poOptions->aoGlobalAudioOptions );
	m_apmPages[1].Init( &_poOptions->aoThisGameAudioOptions );
	m_armRecording.Init( _poOptions, _dApuHz );
	m_pdControls = [NSMutableDictionary dictionary];
	const auto gpLayout = CPortableAudioLayouts::GeneralPage();
	const auto rpLayout = CPortableAudioLayouts::RecordingPage();
	const int iM = CPortableInputLayouts::LSN_M;
	SEL sAction = @selector( control: );
	const char * pcTrackLabels[CAudioPageModel::LSN_TR_TOTAL] = {
		CPortableStrings::m_pcAoVolume, CPortableStrings::m_pcAoBgVol, CPortableStrings::m_pcAoVolume, CPortableStrings::m_pcAoP1Volume,
		CPortableStrings::m_pcAoP2Volume, CPortableStrings::m_pcAoTriVolume, CPortableStrings::m_pcAoNoiseVolume, CPortableStrings::m_pcAoDmcVolume,
		CPortableStrings::m_pcAoSignalInterferenceVolume,
	};
	const char * pcFilterLabels[CAudioPageModel::LSN_FE_TOTAL] = {
		CPortableStrings::m_pcAoLpf, CPortableStrings::m_pcAoHpf1, CPortableStrings::m_pcAoHpf2, CPortableStrings::m_pcAoHpf3,
	};
	std::vector<NSView *> vPages;
	for ( NSInteger P = 0; P < 2; ++P ) {
		const NSInteger iBase = LSN_AT_PAGE * (P + 1);
		LSNAudioFlippedView * pvPage = [[LSNAudioFlippedView alloc] initWithFrame:NSMakeRect( 0, 0, gpLayout.iW, gpLayout.iH )];
		Group( pvPage, gpLayout.rGeneralGroup, CPortableStrings::m_pcAoGeneral );
		Group( pvPage, gpLayout.rCharGroup, CPortableStrings::m_pcAoCharacteristics );
		[self keep:Label( pvPage, gpLayout.rDeviceLabel, CPortableStrings::m_pcAoDevice ) tag:iBase + LSN_AI_LABEL];
		[self keep:Popup( pvPage, gpLayout.rDevice, self, sAction, iBase + LSN_AI_DEVICE ) tag:iBase + LSN_AI_DEVICE];
		[self keep:Check( pvPage, gpLayout.rEnabled, CPortableStrings::m_pcAoEnabled, self, sAction, iBase + LSN_AI_ENABLED ) tag:iBase + LSN_AI_ENABLED];
		[self keep:Label( pvPage, gpLayout.rFormatLabel, CPortableStrings::m_pcAoFormat ) tag:iBase + LSN_AI_LABEL + 1];
		[self keep:Popup( pvPage, gpLayout.rFormat, self, sAction, iBase + LSN_AI_FORMAT ) tag:iBase + LSN_AI_FORMAT];
		[self keep:Check( pvPage, gpLayout.rDither, CPortableStrings::m_pcAoDither, self, sAction, iBase + LSN_AI_DITHER ) tag:iBase + LSN_AI_DITHER];
		[self keep:Label( pvPage, gpLayout.rPresetLabel, CPortableStrings::m_pcAoPreset ) tag:iBase + LSN_AI_LABEL + 2];
		[self keep:Popup( pvPage, gpLayout.rPreset, self, sAction, iBase + LSN_AI_PRESET ) tag:iBase + LSN_AI_PRESET];
		for ( NSInteger I = 0; I < CAudioPageModel::LSN_FE_TOTAL; ++I ) {
			[self keep:Label( pvPage, gpLayout.rFilterLabel[I], pcFilterLabels[I] ) tag:iBase + LSN_AI_LABEL + 3 + I];
			[self keep:Edit( pvPage, gpLayout.rFilter[I], self, iBase + LSN_AI_FILTER + I ) tag:iBase + LSN_AI_FILTER + I];
			[self keep:Check( pvPage, gpLayout.rFilterCheck[I], CPortableStrings::m_pcAoEnabled, self, sAction, iBase + LSN_AI_FILTER_CHECK + I ) tag:iBase + LSN_AI_FILTER_CHECK + I];
		}
		for ( NSInteger I = 0; I < CAudioPageModel::LSN_TR_TOTAL; ++I ) {
			[self keep:Label( pvPage, gpLayout.rTrackLabel[I], pcTrackLabels[I] ) tag:iBase + LSN_AI_LABEL + 10 + I];
			NSSlider * psSlider = [NSSlider sliderWithValue:0.0 minValue:0.0 maxValue:double( CAudioPageModel::TrackMax( CAudioPageModel::LSN_TRACKS( I ) ) ) target:self action:sAction];
			psSlider.frame = R( gpLayout.rTrack[I] );
			psSlider.tag = iBase + LSN_AI_TRACK + I;
			psSlider.continuous = YES;
			[pvPage addSubview:psSlider];
			[self keep:psSlider tag:iBase + LSN_AI_TRACK + I];
			[self keep:Edit( pvPage, gpLayout.rTrackEdit[I], self, iBase + LSN_AI_TRACK_EDIT + I ) tag:iBase + LSN_AI_TRACK_EDIT + I];
		}
		[self keep:Check( pvPage, gpLayout.rInvert, CPortableStrings::m_pcAoInvert, self, sAction, iBase + LSN_AI_INVERT ) tag:iBase + LSN_AI_INVERT];
		[self keep:Check( pvPage, gpLayout.rSignalInterference, CPortableStrings::m_pcAoSignalInterference, self, sAction, iBase + LSN_AI_SIGNAL_INTERFERENCE ) tag:iBase + LSN_AI_SIGNAL_INTERFERENCE];
		[self keep:Check( pvPage, gpLayout.rRp2A03, CPortableStrings::m_pcAoRp2A03, self, sAction, iBase + LSN_AI_RP2A03 ) tag:iBase + LSN_AI_RP2A03];
		vPages.push_back( pvPage );
	}

	LSNAudioFlippedView * pvRec = [[LSNAudioFlippedView alloc] initWithFrame:NSMakeRect( 0, 0, rpLayout.iW, rpLayout.iH )];
	for ( NSInteger S = 0; S < CAudioRecordingModel::LSN_S_TOTAL; ++S ) {
		const auto & srThis = rpLayout.srStreams[S];
		const NSInteger iS = LSN_AT_RECORDING + S * LSN_AR_STRIDE;
		Group( pvRec, srThis.rGroup, S == 0 ? CPortableStrings::m_pcAoRaw : CPortableStrings::m_pcAoCaptureOutput );
		[self keep:Label( pvRec, srThis.rPathLabel, CPortableStrings::m_pcAoPath ) tag:iS + LSN_AR_PATH_LABEL];
		[self keep:Edit( pvRec, srThis.rPath, self, iS + LSN_AR_PATH ) tag:iS + LSN_AR_PATH];
		[self keep:Button( pvRec, srThis.rBrowse, CPortableStrings::m_pcAoBrowse, self, sAction, iS + LSN_AR_BROWSE ) tag:iS + LSN_AR_BROWSE];
		[self keep:Label( pvRec, srThis.rHzLabel, CPortableStrings::m_pcAoHz ) tag:iS + LSN_AR_HZ_LABEL];
		NSTextField * ptfHz = Edit( pvRec, srThis.rHz, self, iS + LSN_AR_HZ );
		ptfHz.editable = NO;
		ptfHz.stringValue = Ns( m_armRecording.HzText( CAudioRecordingModel::LSN_STREAMS( S ) ) );
		[self keep:ptfHz tag:iS + LSN_AR_HZ];
		[self keep:Check( pvRec, srThis.rEnabled, CPortableStrings::m_pcAoEnabled, self, sAction, iS + LSN_AR_ENABLED ) tag:iS + LSN_AR_ENABLED];
		[self keep:Label( pvRec, srThis.rFormatLabel, CPortableStrings::m_pcAoFormat ) tag:iS + LSN_AR_FORMAT_LABEL];
		[self keep:Popup( pvRec, srThis.rFormat, self, sAction, iS + LSN_AR_FORMAT ) tag:iS + LSN_AR_FORMAT];
		[self keep:Label( pvRec, srThis.rBitsLabel, CPortableStrings::m_pcAoBits ) tag:iS + LSN_AR_BITS_LABEL];
		[self keep:Popup( pvRec, srThis.rBits, self, sAction, iS + LSN_AR_BITS ) tag:iS + LSN_AR_BITS];
		[self keep:Check( pvRec, srThis.rDither, CPortableStrings::m_pcAoDither, self, sAction, iS + LSN_AR_DITHER ) tag:iS + LSN_AR_DITHER];
		[self keep:Label( pvRec, srThis.rStartLabel, CPortableStrings::m_pcAoStartCondition ) tag:iS + LSN_AR_START_LABEL];
		[self keep:Popup( pvRec, srThis.rStart, self, sAction, iS + LSN_AR_START ) tag:iS + LSN_AR_START];
		[self keep:Label( pvRec, srThis.rEndLabel, CPortableStrings::m_pcAoEndCondition ) tag:iS + LSN_AR_END_LABEL];
		[self keep:Popup( pvRec, srThis.rEnd, self, sAction, iS + LSN_AR_END ) tag:iS + LSN_AR_END];
		[self keep:Edit( pvRec, srThis.rStartParm, self, iS + LSN_AR_START_PARM ) tag:iS + LSN_AR_START_PARM];
		[self keep:Edit( pvRec, srThis.rEndParm, self, iS + LSN_AR_END_PARM ) tag:iS + LSN_AR_END_PARM];
		if ( S == CAudioRecordingModel::LSN_S_RAW ) {
			const NSInteger iR = LSN_AT_RECORDING;
			Group( pvRec, rpLayout.rMetaGroup, CPortableStrings::m_pcAoMetadata );
			[self keep:Popup( pvRec, rpLayout.rMetaFormat, self, sAction, iR + LSN_AR_META_FORMAT ) tag:iR + LSN_AR_META_FORMAT];
			[self keep:Check( pvRec, rpLayout.rMetaEnabled, CPortableStrings::m_pcAoEnabled, self, sAction, iR + LSN_AR_META_ENABLED ) tag:iR + LSN_AR_META_ENABLED];
			[self keep:Check( pvRec, rpLayout.rMetaAll, CPortableStrings::m_pcAoMetaAll, self, sAction, iR + LSN_AR_META_ALL ) tag:iR + LSN_AR_META_ALL];
			[self keep:Check( pvRec, rpLayout.rMetaNone, CPortableStrings::m_pcAoMetaNone, self, sAction, iR + LSN_AR_META_NONE ) tag:iR + LSN_AR_META_NONE];
			const char * pcMeta[CAudioRecordingModel::LSN_M_TOTAL] = {
				CPortableStrings::m_pcAoMetaPulse1, CPortableStrings::m_pcAoMetaPulse2, CPortableStrings::m_pcAoMetaTriangle, CPortableStrings::m_pcAoMetaNoise,
				CPortableStrings::m_pcAoMetaDmc, CPortableStrings::m_pcAoMetaStatus, CPortableStrings::m_pcAoMetaFrame, CPortableStrings::m_pcAoCaptureAll,
			};
			for ( NSInteger I = 0; I < CAudioRecordingModel::LSN_M_TOTAL; ++I ) {
				[self keep:Check( pvRec, rpLayout.rMeta[I], pcMeta[I], self, sAction, iR + LSN_AR_META + I ) tag:iR + LSN_AR_META + I];
			}
		}
	}
	vPages.push_back( pvRec );

	LSNAudioFlippedView * pvContent = [[LSNAudioFlippedView alloc] initWithFrame:NSMakeRect( 0, 0, 100, 100 )];
	const int iTabsY = iM + CPortableInputLayouts::LSN_LABEL + iM;
	m_ptvTabs = Tabs( pvContent, NSMakePoint( iM, iTabsY ), vPages,
		{ CPortableStrings::m_pcAoGlobal, CPortableStrings::m_pcAoPerGame, CPortableStrings::m_pcAoStreamToFile }, gpLayout.iW, gpLayout.iH );
	const NSRect rTabs = m_ptvTabs.frame;
	const int iW = int( rTabs.size.width ) + iM * 2;
	m_pbPerGame = Check( pvContent, { iW - iM - 220, iM, 220, CPortableInputLayouts::LSN_LABEL }, CPortableStrings::m_pcAoPerGame, self, @selector( perGame: ), 0 );
	m_pbPerGame.state = _poOptions->aoThisGameAudioOptions.bUseGlobal ? NSControlStateValueOff : NSControlStateValueOn;
	if ( _poOptions->ui16AudioOptionsTab < 3 ) { [m_ptvTabs selectTabViewItemAtIndex:NSInteger( _poOptions->ui16AudioOptionsTab )]; }
	else if ( !_poOptions->aoThisGameAudioOptions.bUseGlobal ) { [m_ptvTabs selectTabViewItemAtIndex:1]; }
	const int iButtonsY = int( NSMaxY( rTabs ) ) + iM;
	const int iBtnW = CPortableInputLayouts::LSN_BUTTON_W;
	NSButton * pbOk = Button( pvContent, { iW - iM - iBtnW * 2 - iM, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcOk, self, sAction, LSN_AT_OK );
	pbOk.keyEquivalent = @"\r";
	NSButton * pbCancel = Button( pvContent, { iW - iM - iBtnW, iButtonsY, iBtnW, CPortableInputLayouts::LSN_CTRL }, CPortableStrings::m_pcCancel, self, sAction, LSN_AT_CANCEL );
	pbCancel.keyEquivalent = @"\033";
	const int iH = iButtonsY + CPortableInputLayouts::LSN_CTRL + iM;
	[pvContent setFrameSize:NSMakeSize( iW, iH )];

	m_pwWindow = MakeWindow( CPortableStrings::m_pcAudioOptions, NSMakeSize( iW, iH ), pvContent );
	m_pwWindow.delegate = self;
	[self refresh];
	[NSApp runModalForWindow:m_pwWindow];
	[m_pwWindow orderOut:nil];
	if ( m_bOk ) {
		for ( auto & apmThis : m_apmPages ) { apmThis.Save(); }
		m_armRecording.Save();
		_poOptions->aoThisGameAudioOptions.bUseGlobal = m_pbPerGame.state != NSControlStateValueOn;
		_poOptions->ui16AudioOptionsTab = uint32_t( [m_ptvTabs indexOfTabViewItem:m_ptvTabs.selectedTabViewItem] );
	}
	return m_bOk;
}

/**
 * Updates every control from the models.
 */
- ( void )												refresh {
	using namespace lsn;
	m_bUpdating = YES;
	const auto vPresets = CAudioPageModel::PresetChoices();
	for ( NSInteger P = 0; P < 2; ++P ) {
		const NSInteger iBase = LSN_AT_PAGE * (P + 1);
		CAudioPageModel & apmThis = m_apmPages[P];
		const BOOL bPage = P == 0 || m_pbPerGame.state == NSControlStateValueOn;
		for ( NSInteger I = LSN_AI_DEVICE; I < LSN_AI_LABEL + 20; ++I ) {
			NSView * pvThis = [self ctrl:iBase + I];
			if ( [pvThis isKindOfClass:[NSControl class]] ) { ((NSControl *)pvThis).enabled = bPage; }
		}
		SetItems( ((NSPopUpButton *)[self ctrl:iBase + LSN_AI_DEVICE]), Texts( apmThis.DeviceChoices() ), apmThis.DeviceIndex() );
		SetItems( ((NSPopUpButton *)[self ctrl:iBase + LSN_AI_FORMAT]), Texts( apmThis.FormatChoices() ), apmThis.FormatIndex() );
		SetItems( ((NSPopUpButton *)[self ctrl:iBase + LSN_AI_PRESET]), Texts( vPresets ), apmThis.PresetIndex() );
		[self check:iBase + LSN_AI_ENABLED on:apmThis.Checked( CAudioPageModel::LSN_CH_ENABLED )];
		[self check:iBase + LSN_AI_DITHER on:apmThis.Checked( CAudioPageModel::LSN_CH_DITHER )];
		((NSControl *)[self ctrl:iBase + LSN_AI_DITHER]).enabled = bPage && apmThis.DitherEnabled();
		[self check:iBase + LSN_AI_INVERT on:apmThis.Checked( CAudioPageModel::LSN_CH_INVERT )];
		[self check:iBase + LSN_AI_SIGNAL_INTERFERENCE on:apmThis.Checked( CAudioPageModel::LSN_CH_SIGNAL_INTERFERENCE )];
		[self check:iBase + LSN_AI_RP2A03 on:apmThis.Checked( CAudioPageModel::LSN_CH_RP2A02 )];
		for ( NSInteger I = 0; I < CAudioPageModel::LSN_FE_TOTAL; ++I ) {
			SetText( ((NSControl *)[self ctrl:iBase + LSN_AI_FILTER + I]), apmThis.FilterText( CAudioPageModel::LSN_FILTERS( I ) ) );
			[self check:iBase + LSN_AI_FILTER_CHECK + I on:apmThis.Checked( CAudioPageModel::LSN_CHECKS( CAudioPageModel::LSN_CH_LPF + I ) )];
		}
		for ( NSInteger I = 0; I < CAudioPageModel::LSN_TR_TOTAL; ++I ) {
			((NSControl *)[self ctrl:iBase + LSN_AI_TRACK + I]).doubleValue = double( apmThis.Track( CAudioPageModel::LSN_TRACKS( I ) ) );
			NSTextField * ptfEdit = (NSTextField *)[self ctrl:iBase + LSN_AI_TRACK_EDIT + I];
			if ( !ptfEdit.currentEditor ) { SetText( ptfEdit, apmThis.TrackText( CAudioPageModel::LSN_TRACKS( I ) ) ); }
		}
	}
	for ( NSInteger S = 0; S < CAudioRecordingModel::LSN_S_TOTAL; ++S ) {
		const auto sStream = CAudioRecordingModel::LSN_STREAMS( S );
		const auto & sThis = m_armRecording.Stream( sStream );
		const NSInteger iS = LSN_AT_RECORDING + S * LSN_AR_STRIDE;
		const BOOL bOn = m_armRecording.Enabled( sStream );
		NSTextField * ptfPath = (NSTextField *)[self ctrl:iS + LSN_AR_PATH];
		if ( !ptfPath.currentEditor ) { SetText( ptfPath, sThis.sPath ); }
		[self check:iS + LSN_AR_ENABLED on:sThis.bEnabled];
		SetItems( ((NSPopUpButton *)[self ctrl:iS + LSN_AR_FORMAT]), Texts( CAudioRecordingModel::FormatChoices() ), CInputPageModel::IndexOf( CAudioRecordingModel::FormatChoices(), sThis.i64Format ) );
		SetItems( ((NSPopUpButton *)[self ctrl:iS + LSN_AR_BITS]), Texts( CAudioRecordingModel::BitsChoices() ), CInputPageModel::IndexOf( CAudioRecordingModel::BitsChoices(), sThis.i64Bits ) );
		[self check:iS + LSN_AR_DITHER on:sThis.bDither];
		SetItems( ((NSPopUpButton *)[self ctrl:iS + LSN_AR_START]), Texts( CAudioRecordingModel::StartChoices() ), CInputPageModel::IndexOf( CAudioRecordingModel::StartChoices(), sThis.i64Start ) );
		SetItems( ((NSPopUpButton *)[self ctrl:iS + LSN_AR_END]), Texts( CAudioRecordingModel::EndChoices() ), CInputPageModel::IndexOf( CAudioRecordingModel::EndChoices(), sThis.i64End ) );
		NSTextField * ptfStart = (NSTextField *)[self ctrl:iS + LSN_AR_START_PARM];
		if ( !ptfStart.currentEditor ) { SetText( ptfStart, sThis.sStart ); }
		NSTextField * ptfEnd = (NSTextField *)[self ctrl:iS + LSN_AR_END_PARM];
		if ( !ptfEnd.currentEditor ) { SetText( ptfEnd, sThis.sEnd ); }
		const NSInteger iOnIds[] = { LSN_AR_PATH, LSN_AR_BROWSE, LSN_AR_FORMAT, LSN_AR_START, LSN_AR_END, LSN_AR_PATH_LABEL, LSN_AR_HZ_LABEL, LSN_AR_FORMAT_LABEL, LSN_AR_START_LABEL, LSN_AR_END_LABEL };
		for ( auto iThis : iOnIds ) { ((NSControl *)[self ctrl:iS + iThis]).enabled = bOn; }
		((NSControl *)[self ctrl:iS + LSN_AR_BITS]).enabled = m_armRecording.BitsEnabled( sStream );
		((NSControl *)[self ctrl:iS + LSN_AR_BITS_LABEL]).enabled = m_armRecording.BitsEnabled( sStream );
		((NSControl *)[self ctrl:iS + LSN_AR_DITHER]).enabled = m_armRecording.DitherEnabled( sStream );
		ptfStart.enabled = m_armRecording.StartParmEnabled( sStream );
		ptfEnd.enabled = m_armRecording.EndParmEnabled( sStream );
		if ( S == CAudioRecordingModel::LSN_S_RAW ) {
			const NSInteger iR = LSN_AT_RECORDING;
			const BOOL bMeta = m_armRecording.MetaEnabled( sStream );
			SetItems( ((NSPopUpButton *)[self ctrl:iR + LSN_AR_META_FORMAT]), Texts( CAudioRecordingModel::MetaFormatChoices() ), 0 );
			[self check:iR + LSN_AR_META_ENABLED on:sThis.bMeta];
			((NSControl *)[self ctrl:iR + LSN_AR_META_ENABLED]).enabled = bOn;
			((NSControl *)[self ctrl:iR + LSN_AR_META_FORMAT]).enabled = bMeta;
			((NSControl *)[self ctrl:iR + LSN_AR_META_ALL]).enabled = bMeta;
			((NSControl *)[self ctrl:iR + LSN_AR_META_NONE]).enabled = bMeta;
			[self check:iR + LSN_AR_META_ALL on:false];
			[self check:iR + LSN_AR_META_NONE on:false];
			for ( NSInteger I = 0; I < CAudioRecordingModel::LSN_M_TOTAL; ++I ) {
				[self check:iR + LSN_AR_META + I on:sThis.bMetaFlags[I]];
				((NSControl *)[self ctrl:iR + LSN_AR_META + I]).enabled = bMeta;
			}
		}
	}
	m_bUpdating = NO;
}

/**
 * Checks or unchecks a check box by tag.
 *
 * \param _iTag The tag of the check box.
 * \param _bOn True to check it.
 */
- ( void )												check:( NSInteger )_iTag on:( bool )_bOn {
	((NSButton *)[self ctrl:_iTag]).state = _bOn ? NSControlStateValueOn : NSControlStateValueOff;
}

/**
 * Shows the per-game page or the global page.
 *
 * \param _pbSender The Per-Game check box.
 */
- ( void )												perGame:( NSButton * )_pbSender {
	[m_ptvTabs selectTabViewItemAtIndex:(_pbSender.state == NSControlStateValueOn) ? 1 : 0];
	[self refresh];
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
 * Applies a change to a button, check box, pop-up button, or slider.
 *
 * \param _pcSender The control.
 */
- ( void )												control:( NSControl * )_pcSender {
	if ( m_bUpdating ) { return; }
	[self apply:_pcSender];
}

/**
 * Passes the value of a control to the models (or handles OK and Cancel).
 *
 * \param _pcSender The control.
 */
- ( void )												apply:( NSControl * )_pcSender {
	using namespace lsn;
	const NSInteger iTag = _pcSender.tag;
	if ( iTag == LSN_AT_OK ) {
		[self confirm];
		return;
	}
	if ( iTag == LSN_AT_CANCEL ) {
		[NSApp stopModalWithCode:NSModalResponseCancel];
		return;
	}
	const bool bChecked = [_pcSender isKindOfClass:[NSButton class]] && ((NSButton *)_pcSender).state == NSControlStateValueOn;
	const int iSel = [_pcSender isKindOfClass:[NSPopUpButton class]] ? int( ((NSPopUpButton *)_pcSender).indexOfSelectedItem ) : -1;
	const std::string sText = [_pcSender isKindOfClass:[NSTextField class]] ? Str( _pcSender.stringValue ) : std::string();
	if ( iTag >= LSN_AT_RECORDING ) {
		const NSInteger iLocal = iTag - LSN_AT_RECORDING;
		if ( iLocal >= LSN_AR_META_FORMAT ) {
			auto & sRaw = m_armRecording.Stream( CAudioRecordingModel::LSN_S_RAW );
			if ( iLocal == LSN_AR_META_ENABLED ) { sRaw.bMeta = bChecked; }
			else if ( iLocal == LSN_AR_META_ALL ) { m_armRecording.SetAllMeta( CAudioRecordingModel::LSN_S_RAW, true ); }
			else if ( iLocal == LSN_AR_META_NONE ) { m_armRecording.SetAllMeta( CAudioRecordingModel::LSN_S_RAW, false ); }
			else if ( iLocal >= LSN_AR_META && iLocal < LSN_AR_META + CAudioRecordingModel::LSN_M_TOTAL ) { sRaw.bMetaFlags[iLocal-LSN_AR_META] = bChecked; }
			[self refresh];
			return;
		}
		const auto sStream = CAudioRecordingModel::LSN_STREAMS( iLocal / LSN_AR_STRIDE );
		auto & sThis = m_armRecording.Stream( sStream );
		switch ( iLocal % LSN_AR_STRIDE ) {
			case LSN_AR_PATH : { sThis.sPath = sText; break; }
			case LSN_AR_START_PARM : { sThis.sStart = sText; break; }
			case LSN_AR_END_PARM : { sThis.sEnd = sText; break; }
			case LSN_AR_ENABLED : { sThis.bEnabled = bChecked; break; }
			case LSN_AR_DITHER : { sThis.bDither = bChecked; break; }
			case LSN_AR_FORMAT : {
				if ( iSel >= 0 ) { sThis.i64Format = CAudioRecordingModel::FormatChoices()[size_t( iSel )].i64Value; }
				break;
			}
			case LSN_AR_BITS : {
				if ( iSel >= 0 ) { sThis.i64Bits = CAudioRecordingModel::BitsChoices()[size_t( iSel )].i64Value; }
				break;
			}
			case LSN_AR_START : {
				if ( iSel >= 0 ) { sThis.i64Start = CAudioRecordingModel::StartChoices()[size_t( iSel )].i64Value; }
				break;
			}
			case LSN_AR_END : {
				if ( iSel >= 0 ) { sThis.i64End = CAudioRecordingModel::EndChoices()[size_t( iSel )].i64Value; }
				break;
			}
			case LSN_AR_BROWSE : {
				NSSavePanel * pspPanel = [NSSavePanel savePanel];
				pspPanel.allowedFileTypes = @[ @"wav" ];
				const std::string sFolder = m_armRecording.BrowseFolder( sStream );
				if ( sFolder.size() ) { pspPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder )]; }
				if ( [pspPanel runModal] == NSModalResponseOK && pspPanel.URL ) {
					m_armRecording.SetBrowsedPath( sStream, Str( pspPanel.URL.path ) );
				}
				break;
			}
			default : {}
		}
		[self refresh];
		return;
	}
	const NSInteger iPage = iTag / LSN_AT_PAGE - 1;
	const NSInteger iCtrl = iTag % LSN_AT_PAGE;
	if ( iPage < 0 || iPage > 1 ) { return; }
	CAudioPageModel & apmThis = m_apmPages[iPage];
	if ( iCtrl == LSN_AI_DEVICE ) { apmThis.SetDevice( iSel ); }
	else if ( iCtrl == LSN_AI_FORMAT ) { apmThis.SetFormat( iSel ); }
	else if ( iCtrl == LSN_AI_PRESET ) { apmThis.SetPreset( iSel ); }
	else if ( iCtrl == LSN_AI_ENABLED ) { apmThis.SetChecked( CAudioPageModel::LSN_CH_ENABLED, bChecked ); }
	else if ( iCtrl == LSN_AI_DITHER ) { apmThis.SetChecked( CAudioPageModel::LSN_CH_DITHER, bChecked ); }
	else if ( iCtrl == LSN_AI_INVERT ) { apmThis.SetChecked( CAudioPageModel::LSN_CH_INVERT, bChecked ); }
	else if ( iCtrl == LSN_AI_SIGNAL_INTERFERENCE ) { apmThis.SetChecked( CAudioPageModel::LSN_CH_SIGNAL_INTERFERENCE, bChecked ); }
	else if ( iCtrl == LSN_AI_RP2A03 ) { apmThis.SetChecked( CAudioPageModel::LSN_CH_RP2A02, bChecked ); }
	else if ( iCtrl >= LSN_AI_TRACK && iCtrl < LSN_AI_TRACK + CAudioPageModel::LSN_TR_TOTAL ) {
		apmThis.SetTrack( CAudioPageModel::LSN_TRACKS( iCtrl - LSN_AI_TRACK ), int( std::lround( _pcSender.doubleValue ) ) );
	}
	else if ( iCtrl >= LSN_AI_TRACK_EDIT && iCtrl < LSN_AI_TRACK_EDIT + CAudioPageModel::LSN_TR_TOTAL ) {
		apmThis.SetTrackText( CAudioPageModel::LSN_TRACKS( iCtrl - LSN_AI_TRACK_EDIT ), sText );
	}
	else if ( iCtrl >= LSN_AI_FILTER && iCtrl < LSN_AI_FILTER + CAudioPageModel::LSN_FE_TOTAL ) {
		apmThis.SetFilterText( CAudioPageModel::LSN_FILTERS( iCtrl - LSN_AI_FILTER ), sText );
	}
	else if ( iCtrl >= LSN_AI_FILTER_CHECK && iCtrl < LSN_AI_FILTER_CHECK + CAudioPageModel::LSN_FE_TOTAL ) {
		apmThis.SetChecked( CAudioPageModel::LSN_CHECKS( CAudioPageModel::LSN_CH_LPF + iCtrl - LSN_AI_FILTER_CHECK ), bChecked );
	}
	[self refresh];
}

/**
 * Verifies the recording options, showing the first error, and closes the dialog with OK if they are valid.
 */
- ( void )												confirm {
	using namespace lsn;
	CAudioRecordingModel::LSN_STREAMS sBad = CAudioRecordingModel::LSN_S_RAW;
	std::string sError;
	const auto vRes = m_armRecording.Verify( sBad, sError );
	if ( vRes != CAudioRecordingModel::LSN_V_OK ) {
		[m_ptvTabs selectTabViewItemAtIndex:2];
		NSAlert * paAlert = [[NSAlert alloc] init];
		paAlert.alertStyle = NSAlertStyleWarning;
		paAlert.messageText = Ns( CPortableStrings::m_pcError );
		paAlert.informativeText = Ns( sError );
		[paAlert runModal];
		const NSInteger iFocus = vRes == CAudioRecordingModel::LSN_V_PATH ? LSN_AR_PATH : (vRes == CAudioRecordingModel::LSN_V_START ? LSN_AR_START_PARM : LSN_AR_END_PARM);
		[m_pwWindow makeFirstResponder:[self ctrl:LSN_AT_RECORDING + sBad * LSN_AR_STRIDE + iFocus]];
		return;
	}
	m_bOk = YES;
	[NSApp stopModalWithCode:NSModalResponseOK];
}

@end

namespace lsn {

	/**
	 * Shows the Audio dialog (modal).
	 *
	 * \param _oOptions The options to edit.
	 * \param _dApuHz The APU clock rate, the sample rate of the raw stream.
	 * \return Returns true if OK was pressed.
	 */
	bool CMacAudioDialog::Show( LSN_OPTIONS &_oOptions, double _dApuHz ) {
		LSNAudioDialog * padDialog = [[LSNAudioDialog alloc] init];
		return [padDialog runWithOptions:&_oOptions apuHz:_dApuHz];
	}

}

#endif
