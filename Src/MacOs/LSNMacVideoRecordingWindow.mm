#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

#include "LSNMacVideoRecordingWindow.h"
#include "LSNMacUi.h"
#include "../Portable/LSNPortableCheatsModel.h"
#include "../Portable/LSNPortableStrings.h"
#include "../Portable/LSNPortableVideoRecordingLayout.h"
#include "../Portable/LSNPortableVideoRecordingModel.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace lsn::macui;

namespace {

	/** The tags of the edits (+ CVideoRecordingModel::LSN_TEXTS). */
	constexpr NSInteger											LSN_RS_TEXT = 100;

	/** The tags of the pop-up buttons (+ CVideoRecordingModel::LSN_COMBOS). */
	constexpr NSInteger											LSN_RS_COMBO = 200;

	/** The tags of the check boxes (+ CVideoRecordingModel::LSN_CHECKS). */
	constexpr NSInteger											LSN_RS_CHECK = 300;

	/** The tags of the sliders (+ CVideoRecordingModel::LSN_SLIDERS). */
	constexpr NSInteger											LSN_RS_SLIDER = 400;

	/** The tags of the buttons. */
	enum LSN_VIDEO_RECORDING_BUTTONS : NSInteger {
		LSN_RS_FOLDER_BROWSE									= 1,				/**< The folder Browse button. */
		LSN_RS_FFMPEG_BROWSE,														/**< The FFmpeg Browse button. */
		LSN_RS_OK,																	/**< The OK button. */
		LSN_RS_DEFAULTS,															/**< The Restore Defaults button. */
		LSN_RS_CANCEL,																/**< The Cancel button. */
	};

	/**
	 * Converts a localized string that uses Windows line breaks for display.
	 *
	 * \param _sText The UTF-8 string.
	 * \return Returns the string with "\n" line breaks.
	 */
	NSString *													Loc( const std::string &_sText ) {
		return Ns( lsn::CCheatsModel::Lines( _sText ) );
	}

}


// == LSNVideoRecordingFlippedView.
/**
 * Class LSNVideoRecordingFlippedView
 * \brief A view with a top-left origin, like the layouts.
 *
 * Description: A view with a top-left origin, like the layouts.
 */
@interface LSNVideoRecordingFlippedView : NSView
@end

@implementation LSNVideoRecordingFlippedView
/**
 * Makes the view use a top-left origin, like the layouts.
 *
 * \return Returns YES.
 */
- ( BOOL )												isFlipped { return YES; }
@end


// == LSNVideoRecordingDialog.
/**
 * Class LSNVideoRecordingDialog
 * \brief The Video Recording Settings dialog.
 *
 * Description: The Video Recording Settings dialog (the logic is in CVideoRecordingModel).
 */
@interface LSNVideoRecordingDialog : NSObject <NSWindowDelegate, NSTextFieldDelegate> {
	lsn::CVideoRecordingModel							m_vrmModel;					/**< The model of the dialog. */
	lsn::LSN_VIDEO_EXPORT_OPTIONS *						m_pveoOptions;				/**< The options to update when OK is pressed. */
	NSWindow *											m_pwWindow;					/**< The window. */
	NSTextField *										m_ptfTexts[lsn::CVideoRecordingModel::LSN_T_TOTAL];		/**< The edits. */
	NSPopUpButton *										m_ppbCombos[lsn::CVideoRecordingModel::LSN_C_TOTAL];	/**< The pop-up buttons. */
	NSButton *											m_pbChecks[lsn::CVideoRecordingModel::LSN_K_TOTAL];		/**< The check boxes. */
	NSSlider *											m_psSliders[lsn::CVideoRecordingModel::LSN_S_TOTAL];	/**< The sliders. */
	NSTextField *										m_ptfHints[lsn::CVideoRecordingModel::LSN_H_TOTAL];		/**< The hints. */
	BOOL												m_bOk;						/**< Set when OK was pressed. */
	BOOL												m_bSyncing;					/**< Set while the controls are updated from the model. */
}
/**
 * Shows the dialog (modal).
 *
 * \param _pveoOptions The options to edit.
 * \param _rConsoleRate The frame rate of the current console.
 * \param _sDefaultFolder The UTF-8 default movie folder.
 * \return Returns YES if OK was pressed.
 */
- ( BOOL )												runWithOptions:( lsn::LSN_VIDEO_EXPORT_OPTIONS * )_pveoOptions rate:( lsn::CVideoExporter::LSN_RATE )_rConsoleRate
	defaultFolder:( const std::string & )_sDefaultFolder;
@end

@implementation LSNVideoRecordingDialog

/**
 * Shows the dialog (modal).
 *
 * \param _pveoOptions The options to edit.
 * \param _rConsoleRate The frame rate of the current console.
 * \param _sDefaultFolder The UTF-8 default movie folder.
 * \return Returns YES if OK was pressed.
 */
- ( BOOL )												runWithOptions:( lsn::LSN_VIDEO_EXPORT_OPTIONS * )_pveoOptions rate:( lsn::CVideoExporter::LSN_RATE )_rConsoleRate
	defaultFolder:( const std::string & )_sDefaultFolder {
	using namespace lsn;
	using VRM = CVideoRecordingModel;
	m_pveoOptions = _pveoOptions;
	m_bOk = NO;
	m_vrmModel.Init( (*_pveoOptions), _rConsoleRate, _sDefaultFolder );
	const auto vrwLayout = CPortableVideoRecordingLayout::VideoRecordingWindow();
	LSNVideoRecordingFlippedView * pvContent = [[LSNVideoRecordingFlippedView alloc] initWithFrame:NSMakeRect( 0.0, 0.0, vrwLayout.iW, vrwLayout.iH )];

	// The groups first, so that the controls are drawn over them.
	Group( pvContent, vrwLayout.rOutputGroup, CPortableStrings::m_pcVrOutput );
	Group( pvContent, vrwLayout.rVideoGroup, CPortableStrings::m_pcVrVideo );
	Group( pvContent, vrwLayout.rAudioGroup, CPortableStrings::m_pcVrAudio );
	Group( pvContent, vrwLayout.rCondGroup, CPortableStrings::m_pcVrConditions );

	auto aEdit = [&]( VRM::LSN_TEXTS _tField, const LSN_UI_RECT &_rRect ) {
		NSTextField * ptfEdit = Edit( pvContent, _rRect, self, LSN_RS_TEXT + NSInteger( _tField ) );
		ptfEdit.lineBreakMode = NSLineBreakByClipping;
		ptfEdit.cell.scrollable = YES;
		self->m_ptfTexts[_tField] = ptfEdit;
	};
	auto aCombo = [&]( VRM::LSN_COMBOS _cCombo, const LSN_UI_RECT &_rRect ) {
		self->m_ppbCombos[_cCombo] = Popup( pvContent, _rRect, self, @selector( combo: ), LSN_RS_COMBO + NSInteger( _cCombo ) );
	};
	auto aCheck = [&]( VRM::LSN_CHECKS _kCheck, const LSN_UI_RECT &_rRect, const char * _pcText ) {
		self->m_pbChecks[_kCheck] = Check( pvContent, _rRect, _pcText, self, @selector( check: ), LSN_RS_CHECK + NSInteger( _kCheck ) );
	};
	auto aSlider = [&]( VRM::LSN_SLIDERS _sSlider, VRM::LSN_HINTS _hHint, VRM::LSN_TEXTS _tField, const CPortableVideoRecordingLayout::LSN_ROW_SLIDER &_rsRow, const char * _pcLabel ) {
		Label( pvContent, _rsRow.rLabel, _pcLabel );
		self->m_ptfHints[_hHint] = Label( pvContent, _rsRow.rHint, "" );
		NSSlider * psSlider = [NSSlider sliderWithValue:0.0 minValue:0.0 maxValue:1.0 target:self action:@selector( slider: )];
		psSlider.frame = R( _rsRow.rSlider );
		psSlider.tag = LSN_RS_SLIDER + NSInteger( _sSlider );
		psSlider.continuous = YES;
		[pvContent addSubview:psSlider];
		self->m_psSliders[_sSlider] = psSlider;
		aEdit( _tField, _rsRow.rEdit );
	};

	// == Output.
	Label( pvContent, vrwLayout.rFolderLabel, CPortableStrings::m_pcVrFolder );
	aEdit( VRM::LSN_T_FOLDER, vrwLayout.rFolder );
	Button( pvContent, vrwLayout.rFolderBrowse, CPortableStrings::m_pcVrBrowse, self, @selector( button: ), LSN_RS_FOLDER_BROWSE );
	Label( pvContent, vrwLayout.rFfmpegLabel, CPortableStrings::m_pcVrFfmpeg );
	aEdit( VRM::LSN_T_FFMPEG, vrwLayout.rFfmpeg );
	Button( pvContent, vrwLayout.rFfmpegBrowse, CPortableStrings::m_pcVrBrowse, self, @selector( button: ), LSN_RS_FFMPEG_BROWSE );

	// == Video.
	Label( pvContent, vrwLayout.rFormatLabel, CPortableStrings::m_pcVrFormat );
	aCombo( VRM::LSN_C_FORMAT, vrwLayout.rFormat );
	Label( pvContent, vrwLayout.rPresetLabel, CPortableStrings::m_pcVrPreset );
	aCombo( VRM::LSN_C_PRESET, vrwLayout.rPreset );
	aSlider( VRM::LSN_S_QUALITY, VRM::LSN_H_QUALITY, VRM::LSN_T_QUALITY, vrwLayout.rsQuality, CPortableStrings::m_pcVrQualityLabel );
	aCheck( VRM::LSN_K_LOSSLESS, vrwLayout.rsQuality.rCheck, CPortableStrings::m_pcVrLossless );
	aSlider( VRM::LSN_S_ALT_QUALITY, VRM::LSN_H_ALT_QUALITY, VRM::LSN_T_ALT_QUALITY, vrwLayout.rsAltQuality, CPortableStrings::m_pcVrAltQualityLabel );
	aCheck( VRM::LSN_K_USE_ALT, vrwLayout.rsAltQuality.rCheck, CPortableStrings::m_pcVrUse );
	Label( pvContent, vrwLayout.rPixelLabel, CPortableStrings::m_pcVrPixelFormat );
	aCombo( VRM::LSN_C_PIXEL_FORMAT, vrwLayout.rPixel );
	Label( pvContent, vrwLayout.rFpsLabel, CPortableStrings::m_pcVrFrameRate );
	aEdit( VRM::LSN_T_FPS, vrwLayout.rFps );
	aCheck( VRM::LSN_K_MATCH_CONSOLE, vrwLayout.rMatchConsole, CPortableStrings::m_pcVrMatchConsole );
	aCheck( VRM::LSN_K_BLEND, vrwLayout.rBlend, CPortableStrings::m_pcVrBlendFrames );

	// == Audio.
	Label( pvContent, vrwLayout.rCodecLabel, CPortableStrings::m_pcVrCodec );
	aCombo( VRM::LSN_C_CODEC, vrwLayout.rCodec );
	aSlider( VRM::LSN_S_BITRATE, VRM::LSN_H_BITRATE, VRM::LSN_T_BITRATE, vrwLayout.rsBitrate, CPortableStrings::m_pcVrBitrate );

	// == Conditions.
	Label( pvContent, vrwLayout.rStartLabel, CPortableStrings::m_pcVrStartCondition );
	aCombo( VRM::LSN_C_START_COND, vrwLayout.rStartCond );
	aEdit( VRM::LSN_T_START, vrwLayout.rStart );
	Label( pvContent, vrwLayout.rEndLabel, CPortableStrings::m_pcVrEndCondition );
	aCombo( VRM::LSN_C_END_COND, vrwLayout.rEndCond );
	aEdit( VRM::LSN_T_END, vrwLayout.rEnd );

	// == Buttons.
	NSButton * pbOk = Button( pvContent, vrwLayout.rOk, CPortableStrings::m_pcOk, self, @selector( button: ), LSN_RS_OK );
	pbOk.keyEquivalent = @"\r";
	Button( pvContent, vrwLayout.rDefaults, CPortableStrings::m_pcVrDefaults, self, @selector( button: ), LSN_RS_DEFAULTS );
	NSButton * pbCancel = Button( pvContent, vrwLayout.rCancel, CPortableStrings::m_pcCancel, self, @selector( button: ), LSN_RS_CANCEL );
	pbCancel.keyEquivalent = @"\033";

	[self refresh];
	m_pwWindow = MakeWindow( CPortableStrings::m_pcVrTitle, NSMakeSize( vrwLayout.iW, vrwLayout.iH ), pvContent );
	m_pwWindow.delegate = self;
	[NSApp runModalForWindow:m_pwWindow];
	[m_pwWindow orderOut:nil];
	return m_bOk;
}

/**
 * Updates every control from the model.  The edit being typed in keeps its text.
 */
- ( void )												refresh {
	using namespace lsn;
	using VRM = CVideoRecordingModel;
	m_bSyncing = YES;
	for ( size_t I = 0; I < VRM::LSN_T_TOTAL; ++I ) {
		NSTextField * ptfEdit = m_ptfTexts[I];
		if ( !ptfEdit.currentEditor ) { SetText( ptfEdit, m_vrmModel.Text( VRM::LSN_TEXTS( I ) ) ); }
		NSString * psCue = Ns( m_vrmModel.Cue( VRM::LSN_TEXTS( I ) ) );
		if ( ![ptfEdit.placeholderString isEqualToString:psCue] ) { ptfEdit.placeholderString = psCue; }
	}
	for ( size_t I = 0; I < VRM::LSN_C_TOTAL; ++I ) {
		SetItems( m_ppbCombos[I], m_vrmModel.ComboItems( VRM::LSN_COMBOS( I ) ), m_vrmModel.ComboSel( VRM::LSN_COMBOS( I ) ) );
	}
	for ( size_t I = 0; I < VRM::LSN_K_TOTAL; ++I ) {
		m_pbChecks[I].state = m_vrmModel.Check( VRM::LSN_CHECKS( I ) ) ? NSControlStateValueOn : NSControlStateValueOff;
	}
	for ( size_t I = 0; I < VRM::LSN_S_TOTAL; ++I ) {
		const int32_t i32Max = m_vrmModel.SliderMax( VRM::LSN_SLIDERS( I ) );
		m_psSliders[I].maxValue = double( std::max( i32Max, 1 ) );
		m_psSliders[I].numberOfTickMarks = 0;
		m_psSliders[I].doubleValue = double( m_vrmModel.SliderPos( VRM::LSN_SLIDERS( I ) ) );
	}
	for ( size_t I = 0; I < VRM::LSN_H_TOTAL; ++I ) { SetText( m_ptfHints[I], m_vrmModel.Hint( VRM::LSN_HINTS( I ) ) ); }

	m_ppbCombos[VRM::LSN_C_PRESET].enabled = m_vrmModel.Enabled( VRM::LSN_E_PRESET );
	m_pbChecks[VRM::LSN_K_LOSSLESS].enabled = m_vrmModel.Enabled( VRM::LSN_E_LOSSLESS );
	m_psSliders[VRM::LSN_S_QUALITY].enabled = m_ptfTexts[VRM::LSN_T_QUALITY].enabled = m_vrmModel.Enabled( VRM::LSN_E_QUALITY );
	m_pbChecks[VRM::LSN_K_USE_ALT].enabled = m_vrmModel.Enabled( VRM::LSN_E_USE_ALT );
	m_psSliders[VRM::LSN_S_ALT_QUALITY].enabled = m_ptfTexts[VRM::LSN_T_ALT_QUALITY].enabled = m_vrmModel.Enabled( VRM::LSN_E_ALT_QUALITY );
	m_ptfTexts[VRM::LSN_T_FPS].enabled = m_vrmModel.Enabled( VRM::LSN_E_FPS );
	m_pbChecks[VRM::LSN_K_BLEND].enabled = m_vrmModel.Enabled( VRM::LSN_E_BLEND );
	m_psSliders[VRM::LSN_S_BITRATE].enabled = m_ptfTexts[VRM::LSN_T_BITRATE].enabled = m_vrmModel.Enabled( VRM::LSN_E_BITRATE );
	m_ptfTexts[VRM::LSN_T_START].enabled = m_vrmModel.Enabled( VRM::LSN_E_START );
	m_ptfTexts[VRM::LSN_T_END].enabled = m_vrmModel.Enabled( VRM::LSN_E_END );
	m_bSyncing = NO;
}

/**
 * Shows an invalid input and focuses its edit.
 *
 * \param _eError The error.
 */
- ( void )												showError:( const lsn::CVideoRecordingModel::LSN_ERROR & )_eError {
	NSAlert * paAlert = [[NSAlert alloc] init];
	paAlert.alertStyle = NSAlertStyleWarning;
	paAlert.messageText = Ns( lsn::CPortableStrings::m_pcError );
	paAlert.informativeText = Loc( _eError.sMessage );
	[paAlert runModal];
	if ( _eError.tField < lsn::CVideoRecordingModel::LSN_T_TOTAL ) {
		NSTextField * ptfEdit = m_ptfTexts[_eError.tField];
		if ( ptfEdit.enabled ) {
			[m_pwWindow makeFirstResponder:ptfEdit];
			[ptfEdit selectText:nil];
		}
	}
}

/**
 * Passes the text of an edit to the model as it is typed.
 *
 * \param _nNotification The notification.
 */
- ( void )												controlTextDidChange:( NSNotification * )_nNotification {
	if ( m_bSyncing ) { return; }
	NSTextField * ptfField = _nNotification.object;
	const NSInteger iIdx = ptfField.tag - LSN_RS_TEXT;
	if ( iIdx < 0 || iIdx >= lsn::CVideoRecordingModel::LSN_T_TOTAL ) { return; }
	m_vrmModel.SetText( lsn::CVideoRecordingModel::LSN_TEXTS( iIdx ), Str( ptfField.stringValue ) );
	[self refresh];
}

/**
 * Handles the pop-up buttons.
 *
 * \param _pSender The pop-up button.
 */
- ( void )												combo:( id )_pSender {
	if ( m_bSyncing ) { return; }
	NSPopUpButton * ppbPopup = _pSender;
	const NSInteger iIdx = ppbPopup.tag - LSN_RS_COMBO;
	if ( iIdx < 0 || iIdx >= lsn::CVideoRecordingModel::LSN_C_TOTAL ) { return; }
	lsn::CVideoRecordingModel::LSN_ERROR eError;
	const bool bChanged = m_vrmModel.SetComboSel( lsn::CVideoRecordingModel::LSN_COMBOS( iIdx ), int32_t( ppbPopup.indexOfSelectedItem ), eError );
	[self refresh];
	if ( !bChanged && eError.sMessage.size() ) { [self showError:eError]; }
}

/**
 * Handles the check boxes.
 *
 * \param _pSender The check box.
 */
- ( void )												check:( id )_pSender {
	if ( m_bSyncing ) { return; }
	NSButton * pbCheck = _pSender;
	const NSInteger iIdx = pbCheck.tag - LSN_RS_CHECK;
	if ( iIdx < 0 || iIdx >= lsn::CVideoRecordingModel::LSN_K_TOTAL ) { return; }
	m_vrmModel.SetCheck( lsn::CVideoRecordingModel::LSN_CHECKS( iIdx ), pbCheck.state == NSControlStateValueOn );
	[self refresh];
}

/**
 * Handles the sliders.
 *
 * \param _pSender The slider.
 */
- ( void )												slider:( id )_pSender {
	if ( m_bSyncing ) { return; }
	NSSlider * psSlider = _pSender;
	const NSInteger iIdx = psSlider.tag - LSN_RS_SLIDER;
	if ( iIdx < 0 || iIdx >= lsn::CVideoRecordingModel::LSN_S_TOTAL ) { return; }
	m_vrmModel.SetSliderPos( lsn::CVideoRecordingModel::LSN_SLIDERS( iIdx ), int32_t( std::lround( psSlider.doubleValue ) ) );
	[self refresh];
}

/**
 * Handles the buttons.
 *
 * \param _pSender The button.
 */
- ( void )												button:( id )_pSender {
	using namespace lsn;
	using VRM = CVideoRecordingModel;
	switch ( [_pSender tag] ) {
		case LSN_RS_FOLDER_BROWSE : {
			NSOpenPanel * popPanel = [NSOpenPanel openPanel];
			popPanel.message = Ns( CPortableStrings::m_pcVrBrowseFolder );
			popPanel.canChooseDirectories = YES;
			popPanel.canChooseFiles = NO;
			popPanel.canCreateDirectories = YES;
			popPanel.prompt = Ns( CPortableStrings::m_pcOk );
			const std::string & sCur = m_vrmModel.Text( VRM::LSN_T_FOLDER );
			const std::string sStart = sCur.size() ? sCur : m_vrmModel.DefaultFolder();
			if ( sStart.size() ) { popPanel.directoryURL = [NSURL fileURLWithPath:Ns( sStart )]; }
			if ( [popPanel runModal] != NSModalResponseOK || !popPanel.URL.path ) { break; }
			m_vrmModel.SetText( VRM::LSN_T_FOLDER, Str( popPanel.URL.path ) );
			[m_pwWindow makeFirstResponder:nil];
			[self refresh];
			break;
		}
		case LSN_RS_FFMPEG_BROWSE : {
			NSOpenPanel * popPanel = [NSOpenPanel openPanel];
			popPanel.message = Ns( CPortableStrings::m_pcVrSelectFfmpeg );
			popPanel.canChooseDirectories = NO;
			popPanel.canChooseFiles = YES;
			popPanel.treatsFilePackagesAsDirectories = YES;
			const std::string sFolder = m_vrmModel.FfmpegFolder();
			if ( sFolder.size() ) { popPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder )]; }
			if ( [popPanel runModal] != NSModalResponseOK || !popPanel.URL.path ) { break; }
			m_vrmModel.SetText( VRM::LSN_T_FFMPEG, Str( popPanel.URL.path ) );
			[m_pwWindow makeFirstResponder:nil];
			[self refresh];
			break;
		}
		case LSN_RS_DEFAULTS : {
			[m_pwWindow makeFirstResponder:nil];
			m_vrmModel.Defaults();
			[self refresh];
			break;
		}
		case LSN_RS_OK : {
			VRM::LSN_ERROR eError;
			if ( !m_vrmModel.Save( (*m_pveoOptions), eError ) ) {
				[self showError:eError];
				break;
			}
			m_bOk = YES;
			[NSApp stopModalWithCode:NSModalResponseOK];
			break;
		}
		case LSN_RS_CANCEL : {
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

namespace lsn {

	/**
	 * Shows the Video Recording Settings dialog (modal).
	 *
	 * \param _veoOptions The video-recording options to edit.
	 * \param _rConsoleRate The frame rate of the current console.
	 * \param _sDefaultFolder The UTF-8 default movie folder.
	 * \return Returns true if OK was pressed (and _veoOptions was updated).
	 */
	bool CMacVideoRecordingDialog::Show( LSN_VIDEO_EXPORT_OPTIONS &_veoOptions, CVideoExporter::LSN_RATE _rConsoleRate, const std::string &_sDefaultFolder ) {
		LSNVideoRecordingDialog * pvrdDialog = [[LSNVideoRecordingDialog alloc] init];
		return [pvrdDialog runWithOptions:&_veoOptions rate:_rConsoleRate defaultFolder:_sDefaultFolder];
	}

}

#endif
