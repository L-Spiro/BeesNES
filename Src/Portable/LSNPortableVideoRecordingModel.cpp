/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The model of the Video Recording Settings dialog of the macOS and Linux front ends (the logic of the Windows
 *	CVideoRecordingWindow), shared by both.
 */

#include "LSNPortableVideoRecordingModel.h"
#include "LSNPortableExpression.h"
#include "LSNPortableStrings.h"
#include "../Utilities/LSNUtilities.h"
#include "../Video/LSNFfmpegProcess.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>

namespace lsn {

	namespace {

		/**
		 * Formats a localized UTF-8 string with arguments.
		 *
		 * \param _pcFormat The std::format string.
		 * \param _aArgs The arguments.
		 * \return Returns the formatted string, or the format string if formatting failed.
		 */
		template <typename ... _tArgs>
		std::string												Format( const char * _pcFormat, const _tArgs &... _aArgs ) {
			try {
				return std::vformat( std::string_view( _pcFormat ), std::make_format_args( _aArgs... ) );
			}
			catch ( ... ) { return std::string( _pcFormat ); }
		}

		/**
		 * Converts a wide string to UTF-8.
		 *
		 * \param _pwcText The wide string, or nullptr.
		 * \return Returns the UTF-8 string.
		 */
		std::string												Utf8( const wchar_t * _pwcText ) {
			return _pwcText ? CFfmpegProcess::ToUtf8( _pwcText ) : std::string();
		}

	}

	// == Functions.
	/**
	 * Prepares the model.
	 *
	 * \param _veoOptions The video-recording options to edit (copied).
	 * \param _rConsoleRate The frame rate of the current console.
	 * \param _sDefaultFolder The UTF-8 default movie folder (shown when no folder is set).
	 */
	void CVideoRecordingModel::Init( const LSN_VIDEO_EXPORT_OPTIONS &_veoOptions, CVideoExporter::LSN_RATE _rConsoleRate, const std::string &_sDefaultFolder ) {
		try {
			m_veoWorking = _veoOptions;
			m_rConsoleRate = _rConsoleRate;
			m_sDefaultFolder = _sDefaultFolder;
			m_sCustomFps.clear();
			if ( m_veoWorking.vfFormat >= LSN_VF_TOTAL ) { m_veoWorking.vfFormat = LSN_VF_H264; }

			// Output.
			m_sTexts[LSN_T_FOLDER] = CFfmpegProcess::ToUtf8( m_veoWorking.wsOutputFolder );
			m_sTexts[LSN_T_FFMPEG] = CFfmpegProcess::ToUtf8( m_veoWorking.wsFfmpegPath );
			m_bChecks[LSN_K_BLEND] = m_veoWorking.bInterpolateFrames;

			// Conditions.
			m_i32ComboSel[LSN_C_START_COND] = m_veoWorking.scStart < LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_TOTAL ? int32_t( m_veoWorking.scStart ) : 0;
			m_i32ComboSel[LSN_C_END_COND] = m_veoWorking.ecEnd < LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_TOTAL ? int32_t( m_veoWorking.ecEnd ) : 0;
			m_sTexts[LSN_T_START] = m_veoWorking.vStartHistory.size() ? CFfmpegProcess::ToUtf8( m_veoWorking.vStartHistory[0] ) : std::string();
			if ( m_veoWorking.vStartHistory.empty() && m_veoWorking.scStart == LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_START_AT_FRAME ) {
				m_sTexts[LSN_T_START] = std::to_string( m_veoWorking.ui64StartFrame );
			}
			m_sTexts[LSN_T_END] = m_veoWorking.vEndHistory.size() ? CFfmpegProcess::ToUtf8( m_veoWorking.vEndHistory[0] ) : std::string();
			if ( m_veoWorking.vEndHistory.empty() ) {
				if ( m_veoWorking.ecEnd == LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_END_AT_FRAME ) {
					m_sTexts[LSN_T_END] = std::to_string( m_veoWorking.ui64EndFrame );
				}
				else if ( m_veoWorking.ecEnd == LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_DURATION ) {
					m_sTexts[LSN_T_END] = std::format( "{}", m_veoWorking.dEndSeconds );
				}
			}
		}
		catch ( ... ) {}
		m_vfShown = m_veoWorking.vfFormat;
		m_i32ComboSel[LSN_C_FORMAT] = int32_t( m_vfShown );
		LoadFormat( m_vfShown );
	}

	/**
	 * Sets the text of an edit field (as the user types).  A quality or bitrate moves its slider.
	 *
	 * \param _tField The field.
	 * \param _sText The UTF-8 text.
	 */
	void CVideoRecordingModel::SetText( LSN_TEXTS _tField, const std::string &_sText ) {
		if ( _tField >= LSN_T_TOTAL ) { return; }
		try {
			m_sTexts[_tField] = _sText;
		}
		catch ( ... ) { return; }
		LSN_SLIDERS sSlider = LSN_S_TOTAL;
		switch ( _tField ) {
			case LSN_T_QUALITY : { sSlider = LSN_S_QUALITY; break; }
			case LSN_T_ALT_QUALITY : { sSlider = LSN_S_ALT_QUALITY; break; }
			case LSN_T_BITRATE : { sSlider = LSN_S_BITRATE; break; }
			default : { return; }
		}
		// Move the slider to match the value (TrackBarFromEdit()).
		int32_t i32Min, i32Max, i32Step, i32Value;
		if ( !SliderRange( sSlider, i32Min, i32Max, i32Step ) ) { return; }
		if ( !ReadRangedValue( _tField, i32Min, i32Max, i32Value ) ) { return; }
		m_i32SliderPos[sSlider] = (i32Value - i32Min + (i32Step >> 1)) / i32Step;
	}

	/**
	 * Gets the cue (placeholder) of an edit field:  an example of what to enter.
	 *
	 * \param _tField The field.
	 * \return Returns the UTF-8 cue, or an empty string.
	 */
	std::string CVideoRecordingModel::Cue( LSN_TEXTS _tField ) const {
		switch ( _tField ) {
			case LSN_T_FOLDER : { return m_sDefaultFolder; }
			case LSN_T_FFMPEG : { return CPortableStrings::m_pcVrFfmpegCue; }
			case LSN_T_FPS : { return Format( CPortableStrings::m_pcVrFpsCue, "60", "{60000,1001}" ); }
			case LSN_T_START : { return Format( CPortableStrings::m_pcVrStartFrameCue, "60*60" ); }
			case LSN_T_END : {
				if ( m_i32ComboSel[LSN_C_END_COND] == LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_DURATION ) { return Format( CPortableStrings::m_pcVrSecondsCue, "60*2 + 30" ); }
				return Format( CPortableStrings::m_pcVrEndFrameCue, "60*60*2" );
			}
			default : { return std::string(); }
		}
	}

	/**
	 * Gets the items of a combo box.
	 *
	 * \param _cCombo The combo box.
	 * \return Returns the UTF-8 items.
	 */
	std::vector<std::string> CVideoRecordingModel::ComboItems( LSN_COMBOS _cCombo ) const {
		std::vector<std::string> vRet;
		try {
			switch ( _cCombo ) {
				case LSN_C_FORMAT : {
					for ( uint32_t I = 0; I < LSN_VF_TOTAL; ++I ) { vRet.push_back( Utf8( CVideoFormat::ToStrPWStr( LSN_VIDEO_FORMAT( I ) ) ) ); }
					break;
				}
				case LSN_C_PRESET : {
					const LSN_VIDEO_FORMAT_DATA * pvfdData = CVideoFormat::Data( m_vfShown );
					if ( pvfdData ) {
						for ( uint32_t I = 0; (*pvfdData).pvpPresets && I < (*pvfdData).ui32TotalPresets; ++I ) {
							vRet.push_back( (*pvfdData).pvpPresets[I].pcName ? (*pvfdData).pvpPresets[I].pcName : "" );
						}
						if ( !(*pvfdData).ui32TotalPresets ) { vRet.push_back( CPortableStrings::m_pcVrNoPresets ); }
					}
					break;
				}
				case LSN_C_PIXEL_FORMAT : {
					for ( auto vpfThis : m_vPixelFormats ) {
						const LSN_VIDEO_PIXEL_FORMAT_DATA * pvpfdData = CVideoFormat::PixelFormatData( vpfThis );
						vRet.push_back( pvpfdData ? Utf8( (*pvpfdData).pwcName ) : std::string() );
					}
					break;
				}
				case LSN_C_CODEC : {
					for ( auto vacThis : m_vCodecs ) {
						const LSN_VIDEO_AUDIO_CODEC_DATA * pvacdData = CVideoFormat::AudioCodecData( vacThis );
						vRet.push_back( pvacdData ? Utf8( (*pvacdData).pwcName ) : std::string() );
					}
					break;
				}
				case LSN_C_START_COND : {
					vRet = { CPortableStrings::m_pcVrNone, CPortableStrings::m_pcVrStartAtFrame };
					break;
				}
				case LSN_C_END_COND : {
					vRet = { CPortableStrings::m_pcVrNone, CPortableStrings::m_pcVrEndAtFrame, CPortableStrings::m_pcVrDurationSeconds };
					break;
				}
				default : {}
			}
		}
		catch ( ... ) { vRet.clear(); }
		return vRet;
	}

	/**
	 * Gets the selected item of a combo box.
	 *
	 * \param _cCombo The combo box.
	 * \return Returns the index of the selected item, or -1.
	 */
	int32_t CVideoRecordingModel::ComboSel( LSN_COMBOS _cCombo ) const {
		return _cCombo < LSN_C_TOTAL ? m_i32ComboSel[_cCombo] : -1;
	}

	/**
	 * Selects an item of a combo box.  Selecting another format first reads the shown format; if it is invalid, the selection does not
	 *	change and the error is returned.
	 *
	 * \param _cCombo The combo box.
	 * \param _i32Sel The index of the item.
	 * \param _eError Receives the error if the format could not change.
	 * \return Returns false if the selection could not change.
	 */
	bool CVideoRecordingModel::SetComboSel( LSN_COMBOS _cCombo, int32_t _i32Sel, LSN_ERROR &_eError ) {
		_eError = LSN_ERROR();
		if ( _cCombo >= LSN_C_TOTAL || _i32Sel < 0 ) { return false; }
		switch ( _cCombo ) {
			case LSN_C_FORMAT : {
				if ( _i32Sel >= int32_t( LSN_VF_TOTAL ) ) { return false; }
				const LSN_VIDEO_FORMAT vfNew = LSN_VIDEO_FORMAT( _i32Sel );
				if ( vfNew == m_vfShown ) { return true; }
				// Keep the settings of the format being left.  They must be valid first.
				if ( !ReadFormat( m_vfShown, _eError ) ) { return false; }
				m_vfShown = vfNew;
				m_veoWorking.vfFormat = vfNew;
				m_i32ComboSel[LSN_C_FORMAT] = _i32Sel;
				m_sCustomFps.clear();
				LoadFormat( m_vfShown );
				return true;
			}
			case LSN_C_CODEC : {
				// Keep the bitrate if the new codec supports it.
				int32_t i32Bitrate = 0;
				const LSN_VIDEO_AUDIO_CODEC_DATA * pvacdOld = CVideoFormat::AudioCodecData( SelectedCodec() );
				const bool bHadBitrate = pvacdOld && !(*pvacdOld).bLossless &&
					ReadRangedValue( LSN_T_BITRATE, int32_t( (*pvacdOld).ui32MinBitrate ), int32_t( (*pvacdOld).ui32MaxBitrate ), i32Bitrate );
				if ( size_t( _i32Sel ) >= m_vCodecs.size() ) { return false; }
				m_i32ComboSel[LSN_C_CODEC] = _i32Sel;
				const LSN_VIDEO_AUDIO_CODEC_DATA * pvacdNew = CVideoFormat::AudioCodecData( SelectedCodec() );
				if ( !bHadBitrate || !pvacdNew || !(int32_t( (*pvacdNew).ui32MinBitrate ) <= i32Bitrate && i32Bitrate <= int32_t( (*pvacdNew).ui32MaxBitrate )) ) {
					i32Bitrate = 0;
				}
				LoadBitrate( SelectedCodec(), uint32_t( i32Bitrate ) );
				return true;
			}
			default : {
				if ( size_t( _i32Sel ) >= ComboItems( _cCombo ).size() ) { return false; }
				m_i32ComboSel[_cCombo] = _i32Sel;
				return true;
			}
		}
	}

	/**
	 * Checks or unchecks a check box.  Checking Match Console shows the console's frame rate (as an example of how to enter a
	 *	fraction); unchecking it restores the custom frame rate.
	 *
	 * \param _kCheck The check box.
	 * \param _bChecked Whether the check box is checked.
	 */
	void CVideoRecordingModel::SetCheck( LSN_CHECKS _kCheck, bool _bChecked ) {
		if ( _kCheck >= LSN_K_TOTAL ) { return; }
		const bool bWas = m_bChecks[_kCheck];
		m_bChecks[_kCheck] = _bChecked;
		if ( _kCheck == LSN_K_MATCH_CONSOLE && bWas != _bChecked ) {
			try {
				if ( _bChecked ) {
					m_sCustomFps = m_sTexts[LSN_T_FPS];
					m_sTexts[LSN_T_FPS] = FrameRateText( m_rConsoleRate.ui32Num, m_rConsoleRate.ui32Den );
				}
				else if ( !m_sCustomFps.empty() ) {
					m_sTexts[LSN_T_FPS] = m_sCustomFps;
				}
			}
			catch ( ... ) {}
		}
	}

	/**
	 * Gets the number of positions of a slider minus 1.
	 *
	 * \param _sSlider The slider.
	 * \return Returns the highest position of the slider.
	 */
	int32_t CVideoRecordingModel::SliderMax( LSN_SLIDERS _sSlider ) const {
		int32_t i32Min, i32Max, i32Step;
		if ( !SliderRange( _sSlider, i32Min, i32Max, i32Step ) ) { return 0; }
		return (i32Max - i32Min) / i32Step;
	}

	/**
	 * Moves a slider (as the user drags it), setting the text of its edit field.
	 *
	 * \param _sSlider The slider.
	 * \param _i32Pos The position.
	 */
	void CVideoRecordingModel::SetSliderPos( LSN_SLIDERS _sSlider, int32_t _i32Pos ) {
		int32_t i32Min, i32Max, i32Step;
		if ( !SliderRange( _sSlider, i32Min, i32Max, i32Step ) ) { return; }
		const int32_t i32Pos = std::clamp( _i32Pos, 0, (i32Max - i32Min) / i32Step );
		m_i32SliderPos[_sSlider] = i32Pos;
		const int64_t i64Value = std::clamp<int64_t>( int64_t( i32Min ) + int64_t( i32Pos ) * i32Step, i32Min, i32Max );
		static const LSN_TEXTS tFields[LSN_S_TOTAL] = { LSN_T_QUALITY, LSN_T_ALT_QUALITY, LSN_T_BITRATE };
		try {
			m_sTexts[tFields[_sSlider]] = std::to_string( i64Value );
		}
		catch ( ... ) {}
	}

	/**
	 * Gets a hint.
	 *
	 * \param _hHint The hint.
	 * \return Returns the UTF-8 hint.
	 */
	std::string CVideoRecordingModel::Hint( LSN_HINTS _hHint ) const {
		const LSN_VIDEO_FORMAT_DATA * pvfdData = CVideoFormat::Data( m_vfShown );
		if ( !pvfdData ) { return std::string(); }
		try {
			int32_t i32Value = 0;
			switch ( _hHint ) {
				case LSN_H_QUALITY : {
					if ( (*pvfdData).bAlwaysLossless ) { return CPortableStrings::m_pcVrAlwaysLossless; }
					if ( !ReadRangedValue( LSN_T_QUALITY, (*pvfdData).vqdQuality.i32Min, (*pvfdData).vqdQuality.i32Max, i32Value ) ) {
						i32Value = m_veoWorking.foFormat[m_vfShown].i32Quality;
					}
					return QualityHint( (*pvfdData).vqdQuality, i32Value );
				}
				case LSN_H_ALT_QUALITY : {
					if ( !ReadRangedValue( LSN_T_ALT_QUALITY, (*pvfdData).vqdAltQuality.i32Min, (*pvfdData).vqdAltQuality.i32Max, i32Value ) ) {
						i32Value = m_veoWorking.foFormat[m_vfShown].i32AltQuality;
					}
					return QualityHint( (*pvfdData).vqdAltQuality, i32Value );
				}
				case LSN_H_BITRATE : {
					const LSN_VIDEO_AUDIO_CODEC_DATA * pvacdData = CVideoFormat::AudioCodecData( SelectedCodec() );
					if ( !pvacdData ) { return std::string(); }
					if ( (*pvacdData).bLossless ) { return CPortableStrings::m_pcVrNoBitrate; }
					return Format( CPortableStrings::m_pcVrRangeHigherBetter, std::string( CPortableStrings::m_pcVrKbps ), (*pvacdData).ui32MinBitrate, (*pvacdData).ui32MaxBitrate );
				}
				default : { return std::string(); }
			}
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Determines whether a control is enabled.
	 *
	 * \param _eControl The control.
	 * \return Returns true if the control is enabled.
	 */
	bool CVideoRecordingModel::Enabled( LSN_ENABLES _eControl ) const {
		const LSN_VIDEO_FORMAT_DATA * pvfdData = CVideoFormat::Data( m_vfShown );
		if ( !pvfdData ) { return false; }
		const bool bLosslessAvailable = !(*pvfdData).bAlwaysLossless && (*pvfdData).pcLosslessArgs != nullptr;
		const bool bLossless = (*pvfdData).bAlwaysLossless || (bLosslessAvailable && m_bChecks[LSN_K_LOSSLESS]);
		const bool bHasQuality = (*pvfdData).vqdQuality.vqmMode != LSN_VQM_NONE;
		const bool bHasAlt = (*pvfdData).vqdAltQuality.vqmMode != LSN_VQM_NONE;
		const bool bUseAlt = bHasAlt && m_bChecks[LSN_K_USE_ALT];
		const bool bMatchConsole = m_bChecks[LSN_K_MATCH_CONSOLE];
		const LSN_VIDEO_AUDIO_CODEC_DATA * pvacdData = CVideoFormat::AudioCodecData( SelectedCodec() );
		switch ( _eControl ) {
			case LSN_E_PRESET : { return (*pvfdData).ui32TotalPresets > 1; }
			case LSN_E_LOSSLESS : { return bLosslessAvailable; }
			case LSN_E_QUALITY : { return bHasQuality && !bLossless && !bUseAlt; }
			case LSN_E_USE_ALT : { return bHasAlt && !bLossless; }
			case LSN_E_ALT_QUALITY : { return bUseAlt && !bLossless; }
			case LSN_E_FPS : {}											LSN_FALLTHROUGH
			case LSN_E_BLEND : { return !bMatchConsole; }
			case LSN_E_BITRATE : { return pvacdData && !(*pvacdData).bLossless; }
			case LSN_E_START : { return m_i32ComboSel[LSN_C_START_COND] != LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_NONE; }
			case LSN_E_END : { return m_i32ComboSel[LSN_C_END_COND] != LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_NONE; }
			default : { return true; }
		}
	}

	/**
	 * Restores the default settings of the shown format.
	 */
	void CVideoRecordingModel::Defaults() {
		m_veoWorking.foFormat[m_vfShown] = LSN_VIDEO_EXPORT_OPTIONS::LSN_FORMAT_OPTIONS::Defaults( m_vfShown );
		m_sCustomFps.clear();
		LoadFormat( m_vfShown );
	}

	/**
	 * Verifies the inputs and copies them to options.
	 *
	 * \param _veoOptions Receives the options if every input is valid.
	 * \param _eError Receives the error if an input is invalid.
	 * \return Returns true if every input is valid.
	 */
	bool CVideoRecordingModel::Save( LSN_VIDEO_EXPORT_OPTIONS &_veoOptions, LSN_ERROR &_eError ) {
		_eError = LSN_ERROR();
		if ( !ReadFormat( m_vfShown, _eError ) ) { return false; }
		if ( !ReadGlobal( _eError ) ) { return false; }
		m_veoWorking.vfFormat = m_vfShown;
		try {
			_veoOptions = m_veoWorking;
		}
		catch ( ... ) {
			_eError.sMessage = CPortableStrings::m_pcOutOfMemory;
			return false;
		}
		return true;
	}

	/**
	 * Gets the folder from which to browse for FFmpeg:  the folder of the FFmpeg that would be used, or an empty string.
	 *
	 * \return Returns the UTF-8 folder.
	 */
	std::string CVideoRecordingModel::FfmpegFolder() const {
		try {
			std::wstring wsFound = CFfmpegProcess::ResolveFfmpeg( CFfmpegProcess::FromUtf8( Trim( m_sTexts[LSN_T_FFMPEG] ) ) );
			if ( wsFound.empty() ) { return std::string(); }
			return CFfmpegProcess::ToUtf8( std::filesystem::path( wsFound ).parent_path().wstring() );
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Gets the text shown for a frame rate:  the number of frames per second if it is a whole number, otherwise {numerator,denominator}.
	 *
	 * \param _ui32Num The numerator.
	 * \param _ui32Den The denominator.
	 * \return Returns the text for the frame rate.
	 */
	std::string CVideoRecordingModel::FrameRateText( uint32_t _ui32Num, uint32_t _ui32Den ) {
		try {
			if ( _ui32Den == 1 ) { return std::to_string( _ui32Num ); }
			return "{" + std::to_string( _ui32Num ) + "," + std::to_string( _ui32Den ) + "}";
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Parses a frame rate:  a whole number of frames per second or a {numerator,denominator} pair of whole numbers (each an expression).
	 *
	 * \param _sText The text to parse.
	 * \param _ui32Num Receives the numerator.
	 * \param _ui32Den Receives the denominator.
	 * \return Returns true if the text is a valid frame rate.
	 */
	bool CVideoRecordingModel::ParseFrameRate( const std::string &_sText, uint32_t &_ui32Num, uint32_t &_ui32Den ) {
		std::vector<double> vValues;
		if ( !CPortableExpression::AsDoubles( _sText, vValues ) ) { return false; }
		if ( vValues.size() != 1 && vValues.size() != 2 ) { return false; }
		uint32_t ui32Values[2] = { 0, 1 };
		for ( size_t I = 0; I < vValues.size(); ++I ) {
			// Whole numbers only; fractions are given as {numerator,denominator}.
			if ( !(vValues[I] >= 1.0 && vValues[I] <= double( UINT32_MAX )) || std::floor( vValues[I] ) != vValues[I] ) { return false; }
			ui32Values[I] = uint32_t( vValues[I] );
		}
		if ( !LSN_VIDEO_EXPORT_OPTIONS::LSN_FORMAT_OPTIONS::ValidFrameRate( ui32Values[0], ui32Values[1] ) ) { return false; }
		_ui32Num = ui32Values[0];
		_ui32Den = ui32Values[1];
		return true;
	}

	/**
	 * Shows the settings of a video format.
	 *
	 * \param _vfFormat The video format whose settings (in m_veoWorking) are to be shown.
	 */
	void CVideoRecordingModel::LoadFormat( LSN_VIDEO_FORMAT _vfFormat ) {
		const LSN_VIDEO_FORMAT_DATA * pvfdData = CVideoFormat::Data( _vfFormat );
		if ( !pvfdData ) { return; }
		LSN_VIDEO_EXPORT_OPTIONS::LSN_FORMAT_OPTIONS &foOptions = m_veoWorking.foFormat[_vfFormat];
		foOptions.Validate( _vfFormat );
		try {
			// Presets.
			m_i32ComboSel[LSN_C_PRESET] = (*pvfdData).ui32TotalPresets ? int32_t( std::min( foOptions.ui32Preset, (*pvfdData).ui32TotalPresets - 1 ) ) : 0;

			// Quality.
			SetUpSlider( LSN_S_QUALITY, foOptions.i32Quality );
			SetUpSlider( LSN_S_ALT_QUALITY, foOptions.i32AltQuality );
			m_bChecks[LSN_K_LOSSLESS] = (*pvfdData).bAlwaysLossless || foOptions.bLossless;
			m_bChecks[LSN_K_USE_ALT] = foOptions.bUseAltQuality;

			// Pixel formats.
			m_vPixelFormats.clear();
			m_i32ComboSel[LSN_C_PIXEL_FORMAT] = -1;
			for ( uint32_t I = 0; I < LSN_VPF_TOTAL; ++I ) {
				if ( !CVideoFormat::SupportsPixelFormat( _vfFormat, LSN_VIDEO_PIXEL_FORMAT( I ) ) || !CVideoFormat::PixelFormatData( LSN_VIDEO_PIXEL_FORMAT( I ) ) ) { continue; }
				if ( LSN_VIDEO_PIXEL_FORMAT( I ) == foOptions.vpfPixelFormat ) { m_i32ComboSel[LSN_C_PIXEL_FORMAT] = int32_t( m_vPixelFormats.size() ); }
				m_vPixelFormats.push_back( LSN_VIDEO_PIXEL_FORMAT( I ) );
			}

			// Frame rate.
			m_bChecks[LSN_K_MATCH_CONSOLE] = foOptions.MatchesConsole();
			if ( foOptions.MatchesConsole() ) {
				m_sTexts[LSN_T_FPS] = FrameRateText( m_rConsoleRate.ui32Num, m_rConsoleRate.ui32Den );
			}
			else {
				m_sTexts[LSN_T_FPS] = FrameRateText( foOptions.ui32FrameRateNum, foOptions.ui32FrameRateDen );
			}

			// Audio codecs.
			m_vCodecs.clear();
			m_i32ComboSel[LSN_C_CODEC] = -1;
			for ( uint32_t I = 0; I < LSN_VAC_TOTAL; ++I ) {
				if ( !CVideoFormat::SupportsAudioCodec( _vfFormat, LSN_VIDEO_AUDIO_CODEC( I ) ) || !CVideoFormat::AudioCodecData( LSN_VIDEO_AUDIO_CODEC( I ) ) ) { continue; }
				if ( LSN_VIDEO_AUDIO_CODEC( I ) == foOptions.vacAudioCodec ) { m_i32ComboSel[LSN_C_CODEC] = int32_t( m_vCodecs.size() ); }
				m_vCodecs.push_back( LSN_VIDEO_AUDIO_CODEC( I ) );
			}
		}
		catch ( ... ) {}
		LoadBitrate( foOptions.vacAudioCodec, foOptions.ui32AudioBitrate );
	}

	/**
	 * Reads the shown settings of a video format into m_veoWorking.
	 *
	 * \param _vfFormat The video format whose settings are shown.
	 * \param _eError Receives the error if an input is invalid.
	 * \return Returns true if every input is valid.
	 */
	bool CVideoRecordingModel::ReadFormat( LSN_VIDEO_FORMAT _vfFormat, LSN_ERROR &_eError ) {
		const LSN_VIDEO_FORMAT_DATA * pvfdData = CVideoFormat::Data( _vfFormat );
		if ( !pvfdData ) { return true; }
		LSN_VIDEO_EXPORT_OPTIONS::LSN_FORMAT_OPTIONS foTmp = m_veoWorking.foFormat[_vfFormat];
		try {
			if ( (*pvfdData).ui32TotalPresets && m_i32ComboSel[LSN_C_PRESET] >= 0 ) { foTmp.ui32Preset = uint32_t( m_i32ComboSel[LSN_C_PRESET] ); }

			foTmp.bLossless = !(*pvfdData).bAlwaysLossless && (*pvfdData).pcLosslessArgs && m_bChecks[LSN_K_LOSSLESS];
			foTmp.bUseAltQuality = (*pvfdData).vqdAltQuality.vqmMode != LSN_VQM_NONE && m_bChecks[LSN_K_USE_ALT];
			const bool bQualityUsed = !(*pvfdData).bAlwaysLossless && !foTmp.bLossless;

			// Each quality value is checked only if it is used; an unused value that is invalid is left as it was.
			if ( (*pvfdData).vqdQuality.vqmMode != LSN_VQM_NONE ) {
				int32_t i32Value;
				if ( ReadRangedValue( LSN_T_QUALITY, (*pvfdData).vqdQuality.i32Min, (*pvfdData).vqdQuality.i32Max, i32Value ) ) {
					foTmp.i32Quality = i32Value;
				}
				else if ( bQualityUsed && !foTmp.bUseAltQuality ) {
					_eError.sMessage = Format( CPortableStrings::m_pcVrErrRange, std::string( CPortableStrings::m_pcVrQuality ), (*pvfdData).vqdQuality.i32Min, (*pvfdData).vqdQuality.i32Max );
					_eError.tField = LSN_T_QUALITY;
					return false;
				}
			}
			if ( (*pvfdData).vqdAltQuality.vqmMode != LSN_VQM_NONE ) {
				int32_t i32Value;
				if ( ReadRangedValue( LSN_T_ALT_QUALITY, (*pvfdData).vqdAltQuality.i32Min, (*pvfdData).vqdAltQuality.i32Max, i32Value ) ) {
					foTmp.i32AltQuality = i32Value;
				}
				else if ( bQualityUsed && foTmp.bUseAltQuality ) {
					_eError.sMessage = Format( CPortableStrings::m_pcVrErrRange, std::string( CPortableStrings::m_pcVrAltQuality ), (*pvfdData).vqdAltQuality.i32Min, (*pvfdData).vqdAltQuality.i32Max );
					_eError.tField = LSN_T_ALT_QUALITY;
					return false;
				}
			}

			if ( m_i32ComboSel[LSN_C_PIXEL_FORMAT] >= 0 && size_t( m_i32ComboSel[LSN_C_PIXEL_FORMAT] ) < m_vPixelFormats.size() ) {
				foTmp.vpfPixelFormat = m_vPixelFormats[size_t( m_i32ComboSel[LSN_C_PIXEL_FORMAT] )];
			}

			if ( m_bChecks[LSN_K_MATCH_CONSOLE] ) {
				foTmp.ui32FrameRateNum = 0;
				foTmp.ui32FrameRateDen = 1;
			}
			else {
				uint32_t ui32Num = 0, ui32Den = 0;
				if ( !ParseFrameRate( m_sTexts[LSN_T_FPS], ui32Num, ui32Den ) ) {
					_eError.sMessage = Format( CPortableStrings::m_pcVrErrFps, "60", "{60000,1001}", "59.94", uint32_t( LSN_VIDEO_EXPORT_OPTIONS::LSN_MAX_FPS ) );
					_eError.tField = LSN_T_FPS;
					return false;
				}
				foTmp.ui32FrameRateNum = ui32Num;
				foTmp.ui32FrameRateDen = ui32Den;
			}

			const LSN_VIDEO_AUDIO_CODEC vacCodec = SelectedCodec();
			const LSN_VIDEO_AUDIO_CODEC_DATA * pvacdData = CVideoFormat::AudioCodecData( vacCodec );
			if ( pvacdData ) {
				foTmp.vacAudioCodec = vacCodec;
				if ( !(*pvacdData).bLossless ) {
					int32_t i32Value;
					if ( !ReadRangedValue( LSN_T_BITRATE, int32_t( (*pvacdData).ui32MinBitrate ), int32_t( (*pvacdData).ui32MaxBitrate ), i32Value ) ) {
						_eError.sMessage = Format( CPortableStrings::m_pcVrErrRange, std::string( CPortableStrings::m_pcVrAudioBitrate ), (*pvacdData).ui32MinBitrate, (*pvacdData).ui32MaxBitrate );
						_eError.tField = LSN_T_BITRATE;
						return false;
					}
					foTmp.ui32AudioBitrate = uint32_t( i32Value );
				}
			}
		}
		catch ( ... ) {
			_eError.sMessage = CPortableStrings::m_pcOutOfMemory;
			return false;
		}
		foTmp.Validate( _vfFormat );
		m_veoWorking.foFormat[_vfFormat] = foTmp;
		return true;
	}

	/**
	 * Reads the settings shared by every video format (the output, the frame blending, and the conditions) into m_veoWorking.
	 *
	 * \param _eError Receives the error if an input is invalid.
	 * \return Returns true if every input is valid.
	 */
	bool CVideoRecordingModel::ReadGlobal( LSN_ERROR &_eError ) {
		try {
			LSN_VIDEO_EXPORT_OPTIONS veoTmp = m_veoWorking;

			veoTmp.wsOutputFolder = CFfmpegProcess::FromUtf8( Trim( m_sTexts[LSN_T_FOLDER] ) );
			veoTmp.wsFfmpegPath = CFfmpegProcess::FromUtf8( Trim( m_sTexts[LSN_T_FFMPEG] ) );
			if ( !veoTmp.wsFfmpegPath.empty() && CFfmpegProcess::ResolveFfmpeg( veoTmp.wsFfmpegPath ).empty() ) {
				_eError.sMessage = Format( CPortableStrings::m_pcVrErrFfmpeg, Trim( m_sTexts[LSN_T_FFMPEG] ) );
				_eError.tField = LSN_T_FFMPEG;
				return false;
			}
			veoTmp.bInterpolateFrames = m_bChecks[LSN_K_BLEND];

			if ( m_i32ComboSel[LSN_C_START_COND] >= 0 && m_i32ComboSel[LSN_C_START_COND] < LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_TOTAL ) {
				veoTmp.scStart = LSN_VIDEO_EXPORT_OPTIONS::LSN_START_CONDITION( m_i32ComboSel[LSN_C_START_COND] );
			}
			if ( m_i32ComboSel[LSN_C_END_COND] >= 0 && m_i32ComboSel[LSN_C_END_COND] < LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_TOTAL ) {
				veoTmp.ecEnd = LSN_VIDEO_EXPORT_OPTIONS::LSN_END_CONDITION( m_i32ComboSel[LSN_C_END_COND] );
			}

			if ( veoTmp.scStart == LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_START_AT_FRAME ) {
				uint64_t ui64Value;
				if ( !CPortableExpression::AsUInt64( m_sTexts[LSN_T_START], ui64Value ) ) {
					_eError.sMessage = Format( CPortableStrings::m_pcVrErrStartFrame, "60*60" );
					_eError.tField = LSN_T_START;
					return false;
				}
				veoTmp.ui64StartFrame = ui64Value;
				CUtilities::AddOrMove( veoTmp.vStartHistory, CFfmpegProcess::FromUtf8( m_sTexts[LSN_T_START] ) );
			}
			if ( veoTmp.ecEnd == LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_END_AT_FRAME ) {
				uint64_t ui64Value;
				if ( !CPortableExpression::AsUInt64( m_sTexts[LSN_T_END], ui64Value ) ) {
					_eError.sMessage = Format( CPortableStrings::m_pcVrErrEndFrame, "60*60*2" );
					_eError.tField = LSN_T_END;
					return false;
				}
				if ( veoTmp.scStart == LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_START_AT_FRAME && ui64Value <= veoTmp.ui64StartFrame ) {
					_eError.sMessage = CPortableStrings::m_pcVrErrEndBeforeStart;
					_eError.tField = LSN_T_END;
					return false;
				}
				veoTmp.ui64EndFrame = ui64Value;
				CUtilities::AddOrMove( veoTmp.vEndHistory, CFfmpegProcess::FromUtf8( m_sTexts[LSN_T_END] ) );
			}
			else if ( veoTmp.ecEnd == LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_DURATION ) {
				double dValue;
				if ( !CPortableExpression::AsDouble( m_sTexts[LSN_T_END], dValue ) || !(dValue > 0.0 && dValue < 1.0e9) ) {
					_eError.sMessage = Format( CPortableStrings::m_pcVrErrDuration, "60*2 + 30" );
					_eError.tField = LSN_T_END;
					return false;
				}
				veoTmp.dEndSeconds = dValue;
				CUtilities::AddOrMove( veoTmp.vEndHistory, CFfmpegProcess::FromUtf8( m_sTexts[LSN_T_END] ) );
			}

			m_veoWorking = std::move( veoTmp );
		}
		catch ( ... ) {
			_eError.sMessage = CPortableStrings::m_pcOutOfMemory;
			return false;
		}
		return true;
	}

	/**
	 * Shows the bitrate of an audio codec.
	 *
	 * \param _vacCodec The audio codec.
	 * \param _ui32Bitrate The bitrate to show.  It is replaced by the codec's best bitrate if the codec does not support it.
	 */
	void CVideoRecordingModel::LoadBitrate( LSN_VIDEO_AUDIO_CODEC _vacCodec, uint32_t _ui32Bitrate ) {
		const LSN_VIDEO_AUDIO_CODEC_DATA * pvacdData = CVideoFormat::AudioCodecData( _vacCodec );
		if ( !pvacdData ) { return; }
		if ( (*pvacdData).bLossless ) {
			m_i32SliderPos[LSN_S_BITRATE] = 0;
			m_sTexts[LSN_T_BITRATE].clear();
			return;
		}
		if ( _ui32Bitrate < (*pvacdData).ui32MinBitrate || _ui32Bitrate > (*pvacdData).ui32MaxBitrate ) { _ui32Bitrate = (*pvacdData).ui32BestBitrate; }
		SetUpSlider( LSN_S_BITRATE, int32_t( _ui32Bitrate ) );
	}

	/**
	 * Gets the selected audio codec.
	 *
	 * \return Returns the selected audio codec or LSN_VAC_TOTAL.
	 */
	LSN_VIDEO_AUDIO_CODEC CVideoRecordingModel::SelectedCodec() const {
		const int32_t i32Sel = m_i32ComboSel[LSN_C_CODEC];
		return (i32Sel >= 0 && size_t( i32Sel ) < m_vCodecs.size()) ? m_vCodecs[size_t( i32Sel )] : LSN_VAC_TOTAL;
	}

	/**
	 * Gets the range of a slider.
	 *
	 * \param _sSlider The slider.
	 * \param _i32Min Receives the minimum value.
	 * \param _i32Max Receives the maximum value.
	 * \param _i32Step Receives the step between positions.
	 * \return Returns false if the slider has no range.
	 */
	bool CVideoRecordingModel::SliderRange( LSN_SLIDERS _sSlider, int32_t &_i32Min, int32_t &_i32Max, int32_t &_i32Step ) const {
		switch ( _sSlider ) {
			case LSN_S_QUALITY : {}										LSN_FALLTHROUGH
			case LSN_S_ALT_QUALITY : {
				const LSN_VIDEO_FORMAT_DATA * pvfdData = CVideoFormat::Data( m_vfShown );
				if ( !pvfdData ) { return false; }
				const LSN_VIDEO_QUALITY_DATA & vqdData = _sSlider == LSN_S_QUALITY ? (*pvfdData).vqdQuality : (*pvfdData).vqdAltQuality;
				_i32Min = vqdData.i32Min;
				_i32Max = vqdData.i32Max;
				_i32Step = vqdData.i32Step;
				break;
			}
			case LSN_S_BITRATE : {
				const LSN_VIDEO_AUDIO_CODEC_DATA * pvacdData = CVideoFormat::AudioCodecData( SelectedCodec() );
				if ( !pvacdData || (*pvacdData).bLossless ) { return false; }
				_i32Min = int32_t( (*pvacdData).ui32MinBitrate );
				_i32Max = int32_t( (*pvacdData).ui32MaxBitrate );
				_i32Step = 1;
				break;
			}
			default : { return false; }
		}
		if ( _i32Step <= 0 ) { _i32Step = 1; }
		if ( _i32Max < _i32Min ) { _i32Max = _i32Min; }
		return true;
	}

	/**
	 * Sets a slider and its edit field to a value.
	 *
	 * \param _sSlider The slider.
	 * \param _i32Value The value.
	 */
	void CVideoRecordingModel::SetUpSlider( LSN_SLIDERS _sSlider, int32_t _i32Value ) {
		static const LSN_TEXTS tFields[LSN_S_TOTAL] = { LSN_T_QUALITY, LSN_T_ALT_QUALITY, LSN_T_BITRATE };
		int32_t i32Min, i32Max, i32Step;
		if ( SliderRange( _sSlider, i32Min, i32Max, i32Step ) ) {
			const int32_t i32Clamped = std::clamp( _i32Value, i32Min, i32Max );
			m_i32SliderPos[_sSlider] = (i32Clamped - i32Min + (i32Step >> 1)) / i32Step;
		}
		else { m_i32SliderPos[_sSlider] = 0; }
		try {
			m_sTexts[tFields[_sSlider]] = std::to_string( _i32Value );
		}
		catch ( ... ) {}
	}

	/**
	 * Reads a whole number in a range from an edit field.
	 *
	 * \param _tField The edit field.
	 * \param _i32Min The minimum value.
	 * \param _i32Max The maximum value.
	 * \param _i32Value Receives the value.
	 * \return Returns true if the field holds a whole number from _i32Min to _i32Max.
	 */
	bool CVideoRecordingModel::ReadRangedValue( LSN_TEXTS _tField, int32_t _i32Min, int32_t _i32Max, int32_t &_i32Value ) const {
		if ( _tField >= LSN_T_TOTAL ) { return false; }
		int64_t i64Value;
		if ( !CPortableExpression::AsInt64( m_sTexts[_tField], i64Value ) ) { return false; }
		if ( i64Value < _i32Min || i64Value > _i32Max ) { return false; }
		_i32Value = int32_t( i64Value );
		return true;
	}

	/**
	 * Gets the hint that describes a quality setting:  its name and range (or the name of its value).
	 *
	 * \param _vqdQuality The quality setting.
	 * \param _i32Value The current value.
	 * \return Returns the UTF-8 hint.
	 */
	std::string CVideoRecordingModel::QualityHint( const LSN_VIDEO_QUALITY_DATA &_vqdQuality, int32_t _i32Value ) {
		try {
			const std::string sMode = Utf8( CVideoFormat::ToStrPWStr( _vqdQuality.vqmMode ) );
			const bool bNamed = _vqdQuality.ppwcValueNames && _i32Value >= _vqdQuality.i32Min && _i32Value <= _vqdQuality.i32Max;
			switch ( _vqdQuality.vqmMode ) {
				case LSN_VQM_NONE : { return sMode; }
				case LSN_VQM_PROFILE : {}									LSN_FALLTHROUGH
				case LSN_VQM_BITRATE : {
					if ( bNamed ) {
						return Format( CPortableStrings::m_pcVrNamedValue, sMode, _i32Value, Utf8( _vqdQuality.ppwcValueNames[_i32Value - _vqdQuality.i32Min] ) );
					}
					return Format( CPortableStrings::m_pcVrRangeHigherBetter, sMode, _vqdQuality.i32Min, _vqdQuality.i32Max );
				}
				default : {
					if ( bNamed ) {
						return Format( CPortableStrings::m_pcVrNamedValue, sMode, _i32Value, Utf8( _vqdQuality.ppwcValueNames[_i32Value - _vqdQuality.i32Min] ) );
					}
					return Format( CPortableStrings::m_pcVrRangeLowerBetter, sMode, _vqdQuality.i32Min, _vqdQuality.i32Max );
				}
			}
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Removes the whitespace from the start and end of a string.
	 *
	 * \param _sText The string to trim.
	 * \return Returns the trimmed string.
	 */
	std::string CVideoRecordingModel::Trim( const std::string &_sText ) {
		const size_t sStart = _sText.find_first_not_of( " \t\r\n" );
		if ( sStart == std::string::npos ) { return std::string(); }
		const size_t sEnd = _sText.find_last_not_of( " \t\r\n" );
		return _sText.substr( sStart, sEnd - sStart + 1 );
	}

}	// namespace lsn
