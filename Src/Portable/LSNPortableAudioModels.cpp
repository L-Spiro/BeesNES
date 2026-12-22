#include "LSNPortableAudioModels.h"
#include "../Utilities/LSNExpression.h"
#include "LSNPortableStrings.h"
#include "../Apu/LSNApu2A0X.h"
#include "../Audio/LSNAudio.h"
#include "../Utilities/LSNUtilities.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <format>

namespace lsn {

	namespace {

		constexpr int											LSN_PREC = 1000;
		/** The track-bar steps per unit of the Signal Interference volume (its track bar covers 0 to 0.1). */
		constexpr int											LSN_PPU_PREC = 10000;
		constexpr int											LSN_VOL_MULT = 5;
		constexpr uint32_t										LSN_DEFAULT_FORMAT = (uint32_t( LSN_SF_MONO_16 ) << 24) | (44100 / 25);

		const uint64_t											s_ui64MetaBits[CAudioRecordingModel::LSN_M_TOTAL] = {
			LSN_RF_PULSE1, LSN_RF_PULSE2, LSN_RF_TRIANGLE, LSN_RF_NOISE, LSN_RF_DMC, LSN_RF_STATUS, LSN_RF_FRAME_COUNTER, LSN_RF_REDUNDANT
		};

		/**
		 * Removes the leading and trailing white space from a string.
		 *
		 * \param _sText The string to trim.
		 * \return Returns the trimmed string.
		 */
		std::string												Trim( const std::string &_sText ) {
			size_t sStart = _sText.find_first_not_of( " \t\r\n" );
			if ( sStart == std::string::npos ) { return std::string(); }
			size_t sEnd = _sText.find_last_not_of( " \t\r\n" );
			return _sText.substr( sStart, sEnd - sStart + 1 );
		}

	}

	/**
	 * Loads the audio options into the editable fields.
	 *
	 * \param _paoOptions The audio options to edit (global or per-game).  Can be nullptr.
	 */
	void CAudioPageModel::Init( LSN_AUDIO_OPTIONS * _paoOptions ) {
		m_paoOptions = _paoOptions;
		m_vFormats = CAudio::GetAudioFormatsAndHz();
		const LSN_AUDIO_OPTIONS & aoOptions = (*m_paoOptions);
		m_ui32Device = aoOptions.ui32Device;
		m_ui32FormatCode = (uint32_t( aoOptions.afFormat.sfFormat ) << 24) | (aoOptions.ui32OutputHz / 25);
		if ( std::find( m_vFormats.begin(), m_vFormats.end(), m_ui32FormatCode ) == m_vFormats.end() ) {
			m_ui32FormatCode = (std::find( m_vFormats.begin(), m_vFormats.end(), LSN_DEFAULT_FORMAT ) != m_vFormats.end() || m_vFormats.empty()) ? LSN_DEFAULT_FORMAT : m_vFormats[0];
		}
		SetTrack( LSN_TR_VOLUME, int( std::round( aoOptions.fVolume * 100.0f ) ) );
		SetTrack( LSN_TR_BG_VOL, int( std::round( aoOptions.fBgVol * 100.0f ) ) );
		m_bCheck[LSN_CH_ENABLED] = aoOptions.bEnabled;
		m_bCheck[LSN_CH_DITHER] = aoOptions.bDither;
		SetProfile( aoOptions.apCharacteristics );
	}

	/**
	 * Writes the valid fields back into the audio options passed to Init().
	 */
	void CAudioPageModel::Save() {
		LSN_AUDIO_OPTIONS & aoOptions = (*m_paoOptions);
		aoOptions.ui32Device = m_ui32Device;
		aoOptions.afFormat.sfFormat = static_cast<LSN_SAMPLE_FORMAT>((m_ui32FormatCode >> 24) & 0x0F);
		if ( const LSN_AUDIO_FORMATS * pafFormat = LSN_AUDIO_OPTIONS::FormatByEnum( aoOptions.afFormat.sfFormat ) ) {
			aoOptions.afFormat.ui16Channels = uint16_t( pafFormat->ui16Channels );
			aoOptions.afFormat.ui16BitsPerChannel = pafFormat->ui16BitsPerChannel;
		}
		aoOptions.ui32OutputHz = Hz();
		aoOptions.fVolume = m_iTrack[LSN_TR_VOLUME] / 100.0f;
		aoOptions.fBgVol = m_iTrack[LSN_TR_BG_VOL] / 100.0f;
		aoOptions.bEnabled = m_bCheck[LSN_CH_ENABLED];
		aoOptions.bDither = m_bCheck[LSN_CH_DITHER];
		LSN_AUDIO_PROFILE apProfile = aoOptions.apCharacteristics;
		apProfile.bLpfEnable = m_bCheck[LSN_CH_LPF];
		apProfile.bHpf0Enable = m_bCheck[LSN_CH_HPF0];
		apProfile.bHpf1Enable = m_bCheck[LSN_CH_HPF1];
		apProfile.bHpf2Enable = m_bCheck[LSN_CH_HPF2];
		apProfile.bInvert = m_bCheck[LSN_CH_INVERT];
		apProfile.bSignalInterference = m_bCheck[LSN_CH_SIGNAL_INTERFERENCE];
		apProfile.bRp2A02 = m_bCheck[LSN_CH_RP2A02];
		apProfile.fVolume = m_iTrack[LSN_TR_CHAR_VOLUME] / float( LSN_PREC );
		apProfile.fP1Volume = m_iTrack[LSN_TR_PULSE1] / float( LSN_PREC );
		apProfile.fP2Volume = m_iTrack[LSN_TR_PULSE2] / float( LSN_PREC );
		apProfile.fTVolume = m_iTrack[LSN_TR_TRIANGLE] / float( LSN_PREC );
		apProfile.fNVolume = m_iTrack[LSN_TR_NOISE] / float( LSN_PREC );
		apProfile.fDmcVolume = m_iTrack[LSN_TR_DMC] / float( LSN_PREC );
		apProfile.fSignalInterference = m_iTrack[LSN_TR_SIGNAL_INTERFERENCE] / float( LSN_PPU_PREC );
		ParseLpf( m_sFilter[LSN_FE_LPF], apProfile.fLpf, apProfile.fZero );
		double dTmp;
		if ( ParseDouble( m_sFilter[LSN_FE_HPF0], dTmp ) ) { apProfile.fHpf0 = float( dTmp ); }
		if ( ParseDouble( m_sFilter[LSN_FE_HPF1], dTmp ) ) { apProfile.fHpf1 = float( dTmp ); }
		if ( ParseDouble( m_sFilter[LSN_FE_HPF2], dTmp ) ) { apProfile.fHpf2 = float( dTmp ); }
		aoOptions.apCharacteristics = apProfile;
	}

	/**
	 * Gets the audio output devices that can be selected.
	 *
	 * \return Returns the device choices.
	 */
	std::vector<LSN_UI_CHOICE> CAudioPageModel::DeviceChoices() const {
		std::vector<LSN_UI_CHOICE> vRet;
		auto vDevices = CAudio::GetAudioDevices();
		for ( size_t I = 0; I < vDevices.size(); ++I ) {
			std::u8string u8Name = CUtilities::Utf16ToUtf8( vDevices[I].c_str() );
			vRet.push_back( { std::string( u8Name.begin(), u8Name.end() ), int64_t( I ) } );
		}
		return vRet;
	}

	/**
	 * Gets the sample formats and rates that can be selected.
	 *
	 * \return Returns the format choices.
	 */
	std::vector<LSN_UI_CHOICE> CAudioPageModel::FormatChoices() const {
		std::vector<LSN_UI_CHOICE> vRet;
		for ( auto ui32Code : m_vFormats ) {
			const size_t sIdx = ui32Code >> 24;
			if ( sIdx >= LSN_AUDIO_OPTIONS::FormatTotal() ) { continue; }
			vRet.push_back( { std::format( "{}, {} Hz", WideToUtf8( LSN_AUDIO_OPTIONS::s_afFormats[sIdx].pwcName ), (ui32Code & 0xFFFFFF) * 25 ), int64_t( ui32Code ) } );
		}
		return vRet;
	}

	/**
	 * Gets the filter presets that can be selected, followed by "Custom".
	 *
	 * \return Returns the preset choices.
	 */
	std::vector<LSN_UI_CHOICE> CAudioPageModel::PresetChoices() {
		std::vector<LSN_UI_CHOICE> vRet;
		for ( size_t I = 0; I < LSN_AUDIO_OPTIONS::PresetTotal(); ++I ) {
			vRet.push_back( { WideToUtf8( LSN_AUDIO_OPTIONS::s_apProfiles[I].wsName.c_str() ), int64_t( I ) } );
		}
		vRet.push_back( { CPortableStrings::m_pcAoCustom, -1 } );
		return vRet;
	}

	/**
	 * Gets the index of the selected device in DeviceChoices().
	 *
	 * \return Returns the index, or -1 if the device is not in the list.
	 */
	int CAudioPageModel::DeviceIndex() const {
		return CInputPageModel::IndexOf( DeviceChoices(), int64_t( m_ui32Device ) );
	}

	/**
	 * Gets the index of the selected format in FormatChoices().
	 *
	 * \return Returns the index, or -1 if the format is not in the list.
	 */
	int CAudioPageModel::FormatIndex() const {
		return CInputPageModel::IndexOf( FormatChoices(), int64_t( m_ui32FormatCode ) );
	}

	/**
	 * Gets the index in PresetChoices() of the preset that matches the filter fields.
	 *
	 * \return Returns the index of the matching preset, or that of "Custom" if none matches.
	 */
	int CAudioPageModel::PresetIndex() const {
		LSN_AUDIO_PROFILE apProfile;
		int64_t i64Sel = -1;
		if ( Profile( apProfile ) ) {
			for ( auto I = LSN_AUDIO_OPTIONS::PresetTotal(); I--; ) {
				const LSN_AUDIO_PROFILE & apThis = LSN_AUDIO_OPTIONS::s_apProfiles[I];
				if ( apThis.bLpfEnable == apProfile.bLpfEnable &&
					apThis.bHpf0Enable == apProfile.bHpf0Enable &&
					apThis.bHpf1Enable == apProfile.bHpf1Enable &&
					apThis.bHpf2Enable == apProfile.bHpf2Enable &&
					apThis.bInvert == apProfile.bInvert &&
					apThis.bSignalInterference == apProfile.bSignalInterference &&
					apThis.bRp2A02 == apProfile.bRp2A02 &&
					(!apProfile.bLpfEnable || apThis.fLpf == apProfile.fLpf) &&
					(!apProfile.bLpfEnable || apThis.fZero == apProfile.fZero) &&
					(!apProfile.bHpf0Enable || apThis.fHpf0 == apProfile.fHpf0) &&
					(!apProfile.bHpf1Enable || apThis.fHpf1 == apProfile.fHpf1) &&
					(!apProfile.bHpf2Enable || apThis.fHpf2 == apProfile.fHpf2) &&
					apThis.fVolume == apProfile.fVolume &&
					apThis.fP1Volume == apProfile.fP1Volume &&
					apThis.fP2Volume == apProfile.fP2Volume &&
					apThis.fTVolume == apProfile.fTVolume &&
					apThis.fNVolume == apProfile.fNVolume &&
					apThis.fDmcVolume == apProfile.fDmcVolume &&
					apThis.fSignalInterference == apProfile.fSignalInterference ) {
					i64Sel = int64_t( I );
					break;
				}
			}
		}
		return CInputPageModel::IndexOf( PresetChoices(), i64Sel );
	}

	/**
	 * Selects an output device.
	 *
	 * \param _iIdx The index in DeviceChoices().
	 */
	void CAudioPageModel::SetDevice( int _iIdx ) {
		auto vChoices = DeviceChoices();
		if ( _iIdx >= 0 && size_t( _iIdx ) < vChoices.size() ) { m_ui32Device = uint32_t( vChoices[size_t( _iIdx )].i64Value ); }
	}

	/**
	 * Selects a sample format and rate.
	 *
	 * \param _iIdx The index in FormatChoices().
	 */
	void CAudioPageModel::SetFormat( int _iIdx ) {
		auto vChoices = FormatChoices();
		if ( _iIdx >= 0 && size_t( _iIdx ) < vChoices.size() ) { m_ui32FormatCode = uint32_t( vChoices[size_t( _iIdx )].i64Value ); }
	}

	/**
	 * Fills the filter fields from a preset.  "Custom" changes nothing.
	 *
	 * \param _iIdx The index in PresetChoices().
	 */
	void CAudioPageModel::SetPreset( int _iIdx ) {
		auto vChoices = PresetChoices();
		if ( _iIdx < 0 || size_t( _iIdx ) >= vChoices.size() ) { return; }
		const int64_t i64Sel = vChoices[size_t( _iIdx )].i64Value;
		if ( i64Sel < 0 || size_t( i64Sel ) >= LSN_AUDIO_OPTIONS::PresetTotal() ) { return; }
		SetProfile( LSN_AUDIO_OPTIONS::s_apProfiles[size_t( i64Sel )] );
	}

	/**
	 * Gets the highest position of a slider.
	 *
	 * \param _tTrack The slider.
	 * \return Returns the highest position.
	 */
	int CAudioPageModel::TrackMax( LSN_TRACKS _tTrack ) {
		switch ( _tTrack ) {
			case LSN_TR_VOLUME : { return 1000; }
			case LSN_TR_BG_VOL : { return 100; }
			case LSN_TR_CHAR_VOLUME : { return LSN_PREC * LSN_VOL_MULT; }
			default : { return LSN_PREC; }
		}
	}

	/**
	 * Sets the position of a slider (clamped) and updates the text of its field.
	 *
	 * \param _tTrack The slider.
	 * \param _iPos The new position.
	 */
	void CAudioPageModel::SetTrack( LSN_TRACKS _tTrack, int _iPos ) {
		m_iTrack[_tTrack] = std::clamp( _iPos, 0, TrackMax( _tTrack ) );
		if ( _tTrack == LSN_TR_VOLUME || _tTrack == LSN_TR_BG_VOL ) {
			m_sTrackText[_tTrack] = std::to_string( m_iTrack[_tTrack] );
		}
		else {
			m_sTrackText[_tTrack] = std::to_string( m_iTrack[_tTrack] / float( (_tTrack == LSN_TR_SIGNAL_INTERFERENCE) ? LSN_PPU_PREC : LSN_PREC ) );
		}
	}

	/**
	 * Sets the text of the field beside a slider and moves the slider if the text is a valid number.
	 *
	 * \param _tTrack The slider.
	 * \param _sText The new text.
	 */
	void CAudioPageModel::SetTrackText( LSN_TRACKS _tTrack, const std::string &_sText ) {
		m_sTrackText[_tTrack] = _sText;
		if ( _tTrack == LSN_TR_VOLUME || _tTrack == LSN_TR_BG_VOL ) {
			uint64_t ui64Val;
			if ( ParseUInt64( _sText, ui64Val ) ) { m_iTrack[_tTrack] = int( std::min<uint64_t>( ui64Val, uint64_t( TrackMax( _tTrack ) ) ) ); }
		}
		else {
			double dVal;
			if ( ParseDouble( _sText, dVal ) ) {
				m_iTrack[_tTrack] = int( std::clamp<double>( std::round( dVal * ((_tTrack == LSN_TR_SIGNAL_INTERFERENCE) ? LSN_PPU_PREC : LSN_PREC) ), 0.0, double( TrackMax( _tTrack ) ) ) );
			}
		}
	}

	/**
	 * Determines whether dithering applies to the selected format (16-bit only).
	 *
	 * \return Returns true if dithering can be enabled.
	 */
	bool CAudioPageModel::DitherEnabled() const {
		const auto sfFormat = static_cast<LSN_SAMPLE_FORMAT>((m_ui32FormatCode >> 24) & 0x0F);
		return size_t( sfFormat ) < LSN_AUDIO_OPTIONS::FormatTotal() && LSN_AUDIO_OPTIONS::s_afFormats[sfFormat].ui16BitsPerChannel == 16;
	}

	/**
	 * Gets the sample rate of the selected format.
	 *
	 * \return Returns the sample rate, in Hz.
	 */
	uint32_t CAudioPageModel::Hz() const {
		return (m_ui32FormatCode & 0xFFFFFF) * 25;
	}

	/**
	 * Evaluates a string as an expression (such as "7*9") with a finite numeric result.
	 *
	 * \param _sText The text to evaluate.
	 * \param _dValue Receives the number.
	 * \return Returns true if the text is a valid expression with a finite numeric result.
	 */
	bool CAudioPageModel::ParseDouble( const std::string &_sText, double &_dValue ) {
		double dVal;
		if ( !CExpression::AsDouble( _sText, dVal ) || !std::isfinite( dVal ) ) { return false; }
		_dValue = dVal;
		return true;
	}

	/**
	 * Evaluates a string as an expression (such as "60*60") with a numeric result that is not negative, converted to an unsigned integer.
	 *
	 * \param _sText The text to evaluate.
	 * \param _ui64Value Receives the number.
	 * \return Returns true if the text is a valid expression with a result that is not negative.
	 */
	bool CAudioPageModel::ParseUInt64( const std::string &_sText, uint64_t &_ui64Value ) {
		// A negative result is rejected rather than converted.
		double dVal;
		if ( !CExpression::AsDouble( _sText, dVal ) || dVal < 0.0 ) { return false; }
		uint64_t ui64Val;
		if ( !CExpression::AsUInt64( _sText, ui64Val ) ) { return false; }
		_ui64Value = ui64Val;
		return true;
	}

	/**
	 * Converts a wide string to UTF-8.
	 *
	 * \param _pwcText The string to convert.
	 * \return Returns the UTF-8 string, or an empty string on failure.
	 */
	std::string CAudioPageModel::WideToUtf8( const wchar_t * _pwcText ) {
		std::string sRet;
		if ( !_pwcText ) { return sRet; }
		for ( size_t I = 0; _pwcText[I]; ++I ) {
			uint32_t ui32Cp = uint32_t( _pwcText[I] );
			if constexpr ( sizeof( wchar_t ) == 2 ) {
				if ( ui32Cp >= 0xD800 && ui32Cp <= 0xDBFF && _pwcText[I+1] ) {
					const uint32_t ui32Lo = uint32_t( _pwcText[I+1] );
					if ( ui32Lo >= 0xDC00 && ui32Lo <= 0xDFFF ) {
						ui32Cp = 0x10000 + ((ui32Cp - 0xD800) << 10) + (ui32Lo - 0xDC00);
						++I;
					}
				}
			}
			if ( ui32Cp < 0x80 ) {
				sRet.push_back( char( ui32Cp ) );
			}
			else if ( ui32Cp < 0x800 ) {
				sRet.push_back( char( 0xC0 | (ui32Cp >> 6) ) );
				sRet.push_back( char( 0x80 | (ui32Cp & 0x3F) ) );
			}
			else if ( ui32Cp < 0x10000 ) {
				sRet.push_back( char( 0xE0 | (ui32Cp >> 12) ) );
				sRet.push_back( char( 0x80 | ((ui32Cp >> 6) & 0x3F) ) );
				sRet.push_back( char( 0x80 | (ui32Cp & 0x3F) ) );
			}
			else {
				sRet.push_back( char( 0xF0 | (ui32Cp >> 18) ) );
				sRet.push_back( char( 0x80 | ((ui32Cp >> 12) & 0x3F) ) );
				sRet.push_back( char( 0x80 | ((ui32Cp >> 6) & 0x3F) ) );
				sRet.push_back( char( 0x80 | (ui32Cp & 0x3F) ) );
			}
		}
		return sRet;
	}

	/**
	 * Reads the filter fields into an audio profile.
	 *
	 * \param _apProfile Receives the profile.
	 * \return Returns false if a filter field is not a valid number.
	 */
	bool CAudioPageModel::Profile( LSN_AUDIO_PROFILE &_apProfile ) const {
		_apProfile.bLpfEnable = m_bCheck[LSN_CH_LPF];
		_apProfile.bHpf0Enable = m_bCheck[LSN_CH_HPF0];
		_apProfile.bHpf1Enable = m_bCheck[LSN_CH_HPF1];
		_apProfile.bHpf2Enable = m_bCheck[LSN_CH_HPF2];
		_apProfile.bInvert = m_bCheck[LSN_CH_INVERT];
		_apProfile.bSignalInterference = m_bCheck[LSN_CH_SIGNAL_INTERFERENCE];
		_apProfile.bRp2A02 = m_bCheck[LSN_CH_RP2A02];
		if ( !ParseLpf( m_sFilter[LSN_FE_LPF], _apProfile.fLpf, _apProfile.fZero ) ) { return false; }
		double dTmp;
		if ( !ParseDouble( m_sFilter[LSN_FE_HPF0], dTmp ) ) { return false; }
		_apProfile.fHpf0 = float( dTmp );
		if ( !ParseDouble( m_sFilter[LSN_FE_HPF1], dTmp ) ) { return false; }
		_apProfile.fHpf1 = float( dTmp );
		if ( !ParseDouble( m_sFilter[LSN_FE_HPF2], dTmp ) ) { return false; }
		_apProfile.fHpf2 = float( dTmp );
		_apProfile.fVolume = m_iTrack[LSN_TR_CHAR_VOLUME] / float( LSN_PREC );
		_apProfile.fP1Volume = m_iTrack[LSN_TR_PULSE1] / float( LSN_PREC );
		_apProfile.fP2Volume = m_iTrack[LSN_TR_PULSE2] / float( LSN_PREC );
		_apProfile.fTVolume = m_iTrack[LSN_TR_TRIANGLE] / float( LSN_PREC );
		_apProfile.fNVolume = m_iTrack[LSN_TR_NOISE] / float( LSN_PREC );
		_apProfile.fDmcVolume = m_iTrack[LSN_TR_DMC] / float( LSN_PREC );
		_apProfile.fSignalInterference = m_iTrack[LSN_TR_SIGNAL_INTERFERENCE] / float( LSN_PPU_PREC );
		return true;
	}

	/**
	 * Fills the filter fields from an audio profile.
	 *
	 * \param _apProfile The profile.
	 */
	void CAudioPageModel::SetProfile( const LSN_AUDIO_PROFILE &_apProfile ) {
		m_sFilter[LSN_FE_LPF] = LpfText( _apProfile.fLpf, _apProfile.fZero );
		m_sFilter[LSN_FE_HPF0] = FloatText( _apProfile.fHpf0 );
		m_sFilter[LSN_FE_HPF1] = FloatText( _apProfile.fHpf1 );
		m_sFilter[LSN_FE_HPF2] = FloatText( _apProfile.fHpf2 );
		m_bCheck[LSN_CH_LPF] = _apProfile.bLpfEnable;
		m_bCheck[LSN_CH_HPF0] = _apProfile.bHpf0Enable;
		m_bCheck[LSN_CH_HPF1] = _apProfile.bHpf1Enable;
		m_bCheck[LSN_CH_HPF2] = _apProfile.bHpf2Enable;
		m_bCheck[LSN_CH_INVERT] = _apProfile.bInvert;
		m_bCheck[LSN_CH_SIGNAL_INTERFERENCE] = _apProfile.bSignalInterference;
		m_bCheck[LSN_CH_RP2A02] = _apProfile.bRp2A02;
		SetTrack( LSN_TR_CHAR_VOLUME, int( std::round( _apProfile.fVolume * LSN_PREC ) ) );
		SetTrack( LSN_TR_PULSE1, int( std::round( _apProfile.fP1Volume * LSN_PREC ) ) );
		SetTrack( LSN_TR_PULSE2, int( std::round( _apProfile.fP2Volume * LSN_PREC ) ) );
		SetTrack( LSN_TR_TRIANGLE, int( std::round( _apProfile.fTVolume * LSN_PREC ) ) );
		SetTrack( LSN_TR_NOISE, int( std::round( _apProfile.fNVolume * LSN_PREC ) ) );
		SetTrack( LSN_TR_DMC, int( std::round( _apProfile.fDmcVolume * LSN_PREC ) ) );
		SetTrack( LSN_TR_SIGNAL_INTERFERENCE, int( std::round( _apProfile.fSignalInterference * LSN_PPU_PREC ) ) );
	}

	/**
	 * Converts a filter frequency to text.
	 *
	 * \param _fValue The value to convert.
	 * \return Returns the text.
	 */
	std::string CAudioPageModel::FloatText( float _fValue ) {
		return std::format( "{:.27}", _fValue );
	}

	/**
	 * Converts the low-pass filter pole and zero to the text of the LPF field.
	 *
	 * \param _fPole The pole frequency.
	 * \param _fZero The zero frequency.
	 * \return Returns the text.
	 */
	std::string CAudioPageModel::LpfText( float _fPole, float _fZero ) {
		if ( _fZero != 0.0f ) { return std::format( "{{{:.27},{:.27}}}", _fPole, _fZero ); }
		return FloatText( _fPole );
	}

	/**
	 * Reads the low-pass filter pole and optional zero from the text of the LPF field.
	 *
	 * \param _sText The text to read.
	 * \param _fPole Receives the pole frequency.
	 * \param _fZero Receives the zero frequency.
	 * \return Returns true if the text is valid.
	 */
	bool CAudioPageModel::ParseLpf( const std::string &_sText, float &_fPole, float &_fZero ) {
		// A frequency, or {pole,zero} (each an expression).
		std::vector<double> vValues;
		if ( !CExpression::AsDoubles( _sText, vValues ) || vValues.empty() || vValues.size() > 2 ) { return false; }
		for ( double dThis : vValues ) {
			if ( !std::isfinite( dThis ) ) { return false; }
		}
		_fPole = float( vValues[0] );
		_fZero = vValues.size() == 2 ? float( vValues[1] ) : 0.0f;
		return true;
	}

	/**
	 * Loads the two audio streams (raw and output) from the options into the editable fields.
	 *
	 * \param _poOptions The options holding the stream settings and histories.
	 * \param _dApuHz The APU clock rate, the sample rate of the raw stream.
	 */
	void CAudioRecordingModel::Init( LSN_OPTIONS * _poOptions, double _dApuHz ) {
		m_poOptions = _poOptions;
		m_dApuHz = _dApuHz;
		Load( m_poOptions->stfStreamOptionsRaw, m_poOptions->vRawStartHistory, m_poOptions->vRawEndHistory, m_sStreams[LSN_S_RAW] );
		Load( m_poOptions->stfStreamOptionsOutCapture, m_poOptions->vOutStartHistory, m_poOptions->vOutEndHistory, m_sStreams[LSN_S_OUT] );
	}

	/**
	 * Writes both streams back into the options passed to Init(), adding the start and end values to their histories.
	 */
	void CAudioRecordingModel::Save() {
		Store( m_sStreams[LSN_S_RAW], m_poOptions->stfStreamOptionsRaw, m_poOptions->vRawStartHistory, m_poOptions->vRawEndHistory );
		Store( m_sStreams[LSN_S_OUT], m_poOptions->stfStreamOptionsOutCapture, m_poOptions->vOutStartHistory, m_poOptions->vOutEndHistory );
	}

	/**
	 * Gets the sample formats a stream can use (PCM or floating point).
	 *
	 * \return Returns the format choices.
	 */
	std::vector<LSN_UI_CHOICE> CAudioRecordingModel::FormatChoices() {
		return {
			{ CPortableStrings::m_pcWavPcm, CWavFile::LSN_F_PCM },
			{ CPortableStrings::m_pcWavFloat, CWavFile::LSN_F_IEEE_FLOAT },
		};
	}

	/**
	 * Gets the PCM bit depths a stream can use.
	 *
	 * \return Returns the bit-depth choices.
	 */
	std::vector<LSN_UI_CHOICE> CAudioRecordingModel::BitsChoices() {
		return { { "8", 8 }, { "16", 16 }, { "24", 24 } };
	}

	/**
	 * Gets the conditions that can start a recording.
	 *
	 * \return Returns the start-condition choices.
	 */
	std::vector<LSN_UI_CHOICE> CAudioRecordingModel::StartChoices() {
		return {
			{ CPortableStrings::m_pcAoNone, CWavFile::LSN_SC_NONE },
			{ CPortableStrings::m_pcAoStartSample, CWavFile::LSN_SC_START_AT_SAMPLE },
			{ CPortableStrings::m_pcAoNonSilent, CWavFile::LSN_SC_FIRST_NON_ZERO },
			{ CPortableStrings::m_pcAoSilenceFor, CWavFile::LSN_SC_ZERO_FOR_DURATION },
		};
	}

	/**
	 * Gets the conditions that can end a recording.
	 *
	 * \return Returns the end-condition choices.
	 */
	std::vector<LSN_UI_CHOICE> CAudioRecordingModel::EndChoices() {
		return {
			{ CPortableStrings::m_pcAoNone, CWavFile::LSN_EC_NONE },
			{ CPortableStrings::m_pcAoEndSample, CWavFile::LSN_EC_END_AT_SAMPLE },
			{ CPortableStrings::m_pcAoSilenceFor, CWavFile::LSN_EC_ZERO_FOR_DURATION },
			{ CPortableStrings::m_pcAoDuration, CWavFile::LSN_EC_DURATION },
		};
	}

	/**
	 * Gets the formats of the register-log metadata file.
	 *
	 * \return Returns the metadata-format choices.
	 */
	std::vector<LSN_UI_CHOICE> CAudioRecordingModel::MetaFormatChoices() {
		return { { CPortableStrings::m_pcAudacityMeta, CWavFile::LSN_MF_AUDACITY } };
	}

	/**
	 * Gets the text that shows the sample rate of a stream.
	 *
	 * \param _sStream The stream.
	 * \return Returns the APU rate for the raw stream, or the "decided by the output" text for the output stream.
	 */
	std::string CAudioRecordingModel::HzText( LSN_STREAMS _sStream ) const {
		if ( _sStream == LSN_S_OUT ) { return CPortableStrings::m_pcAoDecided; }
		return std::to_string( m_dApuHz );
	}

	/**
	 * Checks or unchecks every metadata register group of a stream (except "redundant").
	 *
	 * \param _sStream The stream.
	 * \param _bSet True to check them all, false to uncheck them all.
	 */
	void CAudioRecordingModel::SetAllMeta( LSN_STREAMS _sStream, bool _bSet ) {
		for ( size_t I = 0; I < LSN_M_REDUNDANT; ++I ) { m_sStreams[_sStream].bMetaFlags[I] = _bSet; }
	}

	/**
	 * Checks the enabled streams for a missing path or an invalid start or end parameter.
	 *
	 * \param _sStream Receives the stream with the error.
	 * \param _sError Receives the error message.
	 * \return Returns LSN_V_OK if every enabled stream is valid, otherwise the field with the error.
	 */
	CAudioRecordingModel::LSN_VERIFY CAudioRecordingModel::Verify( LSN_STREAMS &_sStream, std::string &_sError ) const {
		std::filesystem::path pRawPath;
		for ( int S = 0; S < LSN_S_TOTAL; ++S ) {
			_sStream = LSN_STREAMS( S );
			const LSN_STREAM & sThis = m_sStreams[S];
			if ( !sThis.bEnabled ) { continue; }
			if ( Trim( sThis.sPath ).empty() ) {
				_sError = CPortableStrings::m_pcAoErrPath;
				return LSN_V_PATH;
			}
			try {
				std::filesystem::path pThis = std::filesystem::absolute( std::filesystem::path( std::u8string( sThis.sPath.begin(), sThis.sPath.end() ) ) ).lexically_normal();
				if ( S == LSN_S_RAW ) { pRawPath = pThis; }
				else if ( !pRawPath.empty() && pRawPath == pThis ) {
					_sError = CPortableStrings::m_pcAoErrSamePaths;
					return LSN_V_PATH;
				}
			}
			catch ( ... ) {
				_sError = CPortableStrings::m_pcAoErrPath;
				return LSN_V_PATH;
			}
			uint64_t ui64StartSample = 0;
			if ( StartParmEnabled( LSN_STREAMS( S ) ) ) {
				if ( sThis.i64Start == CWavFile::LSN_SC_START_AT_SAMPLE ) {
					if ( !CAudioPageModel::ParseUInt64( sThis.sStart, ui64StartSample ) ) {
						_sError = CPortableStrings::m_pcAoErrStart;
						return LSN_V_START;
					}
				}
				else {
					double dDur;
					if ( !CAudioPageModel::ParseDouble( sThis.sStart, dDur ) ) {
						_sError = CPortableStrings::m_pcAoErrStart;
						return LSN_V_START;
					}
					if ( dDur <= 0.0 ) {
						_sError = CPortableStrings::m_pcAoErrDuration;
						return LSN_V_START;
					}
				}
			}
			if ( EndParmEnabled( LSN_STREAMS( S ) ) ) {
				if ( sThis.i64End == CWavFile::LSN_EC_END_AT_SAMPLE ) {
					uint64_t ui64Stop;
					if ( !CAudioPageModel::ParseUInt64( sThis.sEnd, ui64Stop ) ) {
						_sError = CPortableStrings::m_pcAoErrStart;
						return LSN_V_END;
					}
					if ( ui64Stop <= ui64StartSample ) {
						_sError = CPortableStrings::m_pcAoErrStopSample;
						return LSN_V_END;
					}
				}
				else {
					double dDur;
					if ( !CAudioPageModel::ParseDouble( sThis.sEnd, dDur ) ) {
						_sError = CPortableStrings::m_pcAoErrEnd;
						return LSN_V_END;
					}
					if ( dDur <= 0.0 ) {
						_sError = CPortableStrings::m_pcAoErrDuration;
						return LSN_V_END;
					}
				}
			}
		}
		return LSN_V_OK;
	}

	/**
	 * Gets the folder in which to start browsing for the file of a stream.
	 *
	 * \param _sStream The stream.
	 * \return Returns the UTF-8 folder.
	 */
	std::string CAudioRecordingModel::BrowseFolder( LSN_STREAMS _sStream ) const {
		return ToUtf8( _sStream == LSN_S_RAW ? m_poOptions->wsRawAudioPath : m_poOptions->wsOutAudioPath );
	}

	/**
	 * Sets the file of a stream from a browse dialog (adding .wav if there is no extension) and remembers its folder.
	 *
	 * \param _sStream The stream.
	 * \param _sPath The UTF-8 path chosen.
	 */
	void CAudioRecordingModel::SetBrowsedPath( LSN_STREAMS _sStream, const std::string &_sPath ) {
		try {
			std::filesystem::path pPath( std::u8string( _sPath.begin(), _sPath.end() ) );
			(_sStream == LSN_S_RAW ? m_poOptions->wsRawAudioPath : m_poOptions->wsOutAudioPath) = pPath.parent_path().wstring();
			if ( !pPath.has_extension() ) { pPath += ".wav"; }
			std::u8string u8Path = pPath.generic_u8string();
			m_sStreams[_sStream].sPath = std::string( u8Path.begin(), u8Path.end() );
		}
		catch ( ... ) {}
	}

	/**
	 * Converts a wide string to UTF-8.
	 *
	 * \param _wsText The string to convert.
	 * \return Returns the UTF-8 string, or an empty string on failure.
	 */
	std::string CAudioRecordingModel::ToUtf8( const std::wstring &_wsText ) {
		try {
			std::u8string u8Tmp = std::filesystem::path( _wsText ).u8string();
			return std::string( u8Tmp.begin(), u8Tmp.end() );
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Converts a UTF-8 string to a wide string.
	 *
	 * \param _sText The string to convert.
	 * \return Returns the wide string, or an empty string on failure.
	 */
	std::wstring CAudioRecordingModel::ToWide( const std::string &_sText ) {
		try {
			return std::filesystem::path( std::u8string( _sText.begin(), _sText.end() ) ).wstring();
		}
		catch ( ... ) { return std::wstring(); }
	}

	/**
	 * Copies stream-to-file options into the editable fields of a stream.
	 *
	 * \param _stfoOptions The stream options.
	 * \param _vStart The history of start parameters (the first is shown).
	 * \param _vEnd The history of end parameters (the first is shown).
	 * \param _sStream Receives the fields.
	 */
	void CAudioRecordingModel::Load( const CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoOptions, const std::vector<std::wstring> &_vStart, const std::vector<std::wstring> &_vEnd, LSN_STREAM &_sStream ) {
		_sStream.sPath = ToUtf8( _stfoOptions.wsPath );
		_sStream.i64Format = _stfoOptions.fFormat;
		_sStream.i64Bits = _stfoOptions.ui32Bits;
		_sStream.i64Start = _stfoOptions.scStartCondition;
		_sStream.i64End = _stfoOptions.seEndCondition;
		_sStream.bEnabled = _stfoOptions.bEnabled;
		_sStream.bDither = _stfoOptions.bDither;
		_sStream.bMeta = _stfoOptions.bMetaEnabled;
		for ( size_t I = 0; I < LSN_M_TOTAL; ++I ) { _sStream.bMetaFlags[I] = (_stfoOptions.ui64MetaParm & s_ui64MetaBits[I]) != 0; }
		_sStream.sStart = _vStart.size() ? ToUtf8( _vStart[0] ) : std::string();
		_sStream.sEnd = _vEnd.size() ? ToUtf8( _vEnd[0] ) : std::string();
	}

	/**
	 * Copies the editable fields of a stream into stream-to-file options, adding valid start and end parameters to their histories.
	 *
	 * \param _sStream The fields.
	 * \param _stfoOptions Receives the stream options.
	 * \param _vStart The history of start parameters.
	 * \param _vEnd The history of end parameters.
	 */
	void CAudioRecordingModel::Store( const LSN_STREAM &_sStream, CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoOptions, std::vector<std::wstring> &_vStart, std::vector<std::wstring> &_vEnd ) {
		_stfoOptions.bEnabled = _sStream.bEnabled;
		_stfoOptions.bDither = _sStream.bDither;
		_stfoOptions.fFormat = static_cast<CWavFile::LSN_FORMAT>(_sStream.i64Format);
		_stfoOptions.ui32Bits = uint32_t( _sStream.i64Bits );
		_stfoOptions.scStartCondition = static_cast<CWavFile::LSN_START_CONDITIONS>(_sStream.i64Start);
		_stfoOptions.seEndCondition = static_cast<CWavFile::LSN_END_CONDITIONS>(_sStream.i64End);
		_stfoOptions.bMetaEnabled = _sStream.bMeta;
		_stfoOptions.ui64MetaParm = 0;
		for ( size_t I = 0; I < LSN_M_TOTAL; ++I ) {
			if ( _sStream.bMetaFlags[I] ) { _stfoOptions.ui64MetaParm |= s_ui64MetaBits[I]; }
		}
		std::string sPath = Trim( _sStream.sPath );
		if ( sPath.size() ) {
			try {
				std::filesystem::path pPath( std::u8string( sPath.begin(), sPath.end() ) );
				if ( !pPath.has_extension() ) { pPath += ".wav"; }
				std::u8string u8Path = pPath.generic_u8string();
				sPath = std::string( u8Path.begin(), u8Path.end() );
			}
			catch ( ... ) {}
		}
		_stfoOptions.wsPath = ToWide( sPath );
		if ( _sStream.sStart.size() ) { CUtilities::AddOrMove( _vStart, ToWide( _sStream.sStart ) ); }
		if ( _sStream.sEnd.size() ) { CUtilities::AddOrMove( _vEnd, ToWide( _sStream.sEnd ) ); }
		uint64_t ui64Tmp;
		double dTmp;
		switch ( _stfoOptions.scStartCondition ) {
			case CWavFile::LSN_SC_START_AT_SAMPLE : {
				if ( CAudioPageModel::ParseUInt64( _sStream.sStart, ui64Tmp ) ) { _stfoOptions.ui64StartParm = ui64Tmp; }
				break;
			}
			case CWavFile::LSN_SC_ZERO_FOR_DURATION : {
				if ( CAudioPageModel::ParseDouble( _sStream.sStart, dTmp ) ) { _stfoOptions.dStartParm = dTmp; }
				break;
			}
			default : {}
		}
		switch ( _stfoOptions.seEndCondition ) {
			case CWavFile::LSN_EC_END_AT_SAMPLE : {
				if ( CAudioPageModel::ParseUInt64( _sStream.sEnd, ui64Tmp ) ) { _stfoOptions.ui64EndParm = ui64Tmp; }
				break;
			}
			case CWavFile::LSN_EC_ZERO_FOR_DURATION : {}	LSN_FALLTHROUGH
			case CWavFile::LSN_EC_DURATION : {
				if ( CAudioPageModel::ParseDouble( _sStream.sEnd, dTmp ) ) { _stfoOptions.dEndParm = dTmp; }
				break;
			}
			default : {}
		}
	}

}
