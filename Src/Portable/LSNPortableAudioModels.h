#pragma once

#include "LSNPortableInputModels.h"
#include "../Audio/LSNAudioOptions.h"
#include "../Options/LSNOptions.h"
#include "../Wav/LSNWavFile.h"

#include <string>
#include <vector>

namespace lsn {

	/**
	 * Class CAudioPageModel
	 * \brief The platform-independent logic of the General page of the Audio Options dialog.
	 *
	 * Description: The platform-independent logic of the General page of the Audio Options dialog.
	 */
	class CAudioPageModel {
	public :
		/** The track bars of the General page. */
		enum LSN_TRACKS {
			LSN_TR_VOLUME,				/**< The master volume. */
			LSN_TR_BG_VOL,				/**< The volume while in the background. */
			LSN_TR_CHAR_VOLUME,			/**< The volume of the characteristics (the output filters). */
			LSN_TR_PULSE1,				/**< The volume of pulse 1. */
			LSN_TR_PULSE2,				/**< The volume of pulse 2. */
			LSN_TR_TRIANGLE,			/**< The volume of the triangle. */
			LSN_TR_NOISE,				/**< The volume of the noise. */
			LSN_TR_DMC,					/**< The volume of the DMC. */
			LSN_TR_SIGNAL_INTERFERENCE,	/**< The volume of the signal interference. */
			LSN_TR_TOTAL				/**< The number of track bars. */
		};

		/** The filter fields of the General page. */
		enum LSN_FILTERS {
			LSN_FE_LPF,		/**< The low-pass filter. */
			LSN_FE_HPF0,	/**< The first high-pass filter. */
			LSN_FE_HPF1,	/**< The second high-pass filter. */
			LSN_FE_HPF2,	/**< The third high-pass filter. */
			LSN_FE_TOTAL	/**< The number of filter fields. */
		};

		/** The check boxes of the General page. */
		enum LSN_CHECKS {
			LSN_CH_ENABLED,				/**< Enabled. */
			LSN_CH_DITHER,				/**< Dither. */
			LSN_CH_LPF,					/**< The low-pass filter. */
			LSN_CH_HPF0,				/**< The first high-pass filter. */
			LSN_CH_HPF1,				/**< The second high-pass filter. */
			LSN_CH_HPF2,				/**< The third high-pass filter. */
			LSN_CH_INVERT,				/**< Invert. */
			LSN_CH_SIGNAL_INTERFERENCE,	/**< Signal Interference. */
			LSN_CH_RP2A02,				/**< The RP2A02/RP2A03 setting. */
			LSN_CH_TOTAL				/**< The number of check boxes. */
		};

		/**
		 * Loads the audio options into the editable fields.
		 *
		 * \param _paoOptions The audio options to edit (global or per-game).  Can be nullptr.
		 */
		void													Init( LSN_AUDIO_OPTIONS * _paoOptions );

		/**
		 * Writes the valid fields back into the audio options passed to Init().
		 */
		void													Save();

		/**
		 * Gets the audio output devices that can be selected.
		 *
		 * \return Returns the device choices.
		 */
		std::vector<LSN_UI_CHOICE>								DeviceChoices() const;

		/**
		 * Gets the sample formats and rates that can be selected.
		 *
		 * \return Returns the format choices.
		 */
		std::vector<LSN_UI_CHOICE>								FormatChoices() const;

		/**
		 * Gets the filter presets that can be selected, followed by "Custom".
		 *
		 * \return Returns the preset choices.
		 */
		static std::vector<LSN_UI_CHOICE>						PresetChoices();

		/**
		 * Gets the index of the selected device in DeviceChoices().
		 *
		 * \return Returns the index, or -1 if the device is not in the list.
		 */
		int														DeviceIndex() const;

		/**
		 * Gets the index of the selected format in FormatChoices().
		 *
		 * \return Returns the index, or -1 if the format is not in the list.
		 */
		int														FormatIndex() const;

		/**
		 * Gets the index in PresetChoices() of the preset that matches the filter fields.
		 *
		 * \return Returns the index of the matching preset, or that of "Custom" if none matches.
		 */
		int														PresetIndex() const;

		/**
		 * Selects an output device.
		 *
		 * \param _iIdx The index in DeviceChoices().
		 */
		void													SetDevice( int _iIdx );

		/**
		 * Selects a sample format and rate.
		 *
		 * \param _iIdx The index in FormatChoices().
		 */
		void													SetFormat( int _iIdx );

		/**
		 * Fills the filter fields from a preset.  "Custom" changes nothing.
		 *
		 * \param _iIdx The index in PresetChoices().
		 */
		void													SetPreset( int _iIdx );

		/**
		 * Gets the highest position of a slider.
		 *
		 * \param _tTrack The slider.
		 * \return Returns the highest position.
		 */
		static int												TrackMax( LSN_TRACKS _tTrack );

		/**
		 * Gets the position of a slider.
		 *
		 * \param _tTrack The slider.
		 * \return Returns the position.
		 */
		inline int												Track( LSN_TRACKS _tTrack ) const { return m_iTrack[_tTrack]; }

		/**
		 * Gets the text of the field beside a slider.
		 *
		 * \param _tTrack The slider.
		 * \return Returns the text.
		 */
		inline const std::string &								TrackText( LSN_TRACKS _tTrack ) const { return m_sTrackText[_tTrack]; }

		/**
		 * Sets the position of a slider (clamped) and updates the text of its field.
		 *
		 * \param _tTrack The slider.
		 * \param _iPos The new position.
		 */
		void													SetTrack( LSN_TRACKS _tTrack, int _iPos );

		/**
		 * Sets the text of the field beside a slider and moves the slider if the text is a valid number.
		 *
		 * \param _tTrack The slider.
		 * \param _sText The new text.
		 */
		void													SetTrackText( LSN_TRACKS _tTrack, const std::string &_sText );

		/**
		 * Gets the text of a filter field.
		 *
		 * \param _fFilter The filter field.
		 * \return Returns the text.
		 */
		inline const std::string &								FilterText( LSN_FILTERS _fFilter ) const { return m_sFilter[_fFilter]; }

		/**
		 * Sets the text of a filter field.
		 *
		 * \param _fFilter The filter field.
		 * \param _sText The new text.
		 */
		inline void												SetFilterText( LSN_FILTERS _fFilter, const std::string &_sText ) { m_sFilter[_fFilter] = _sText; }

		/**
		 * Gets the state of a check box.
		 *
		 * \param _cCheck The check box.
		 * \return Returns true if the check box is checked.
		 */
		inline bool												Checked( LSN_CHECKS _cCheck ) const { return m_bCheck[_cCheck]; }

		/**
		 * Sets the state of a check box.
		 *
		 * \param _cCheck The check box.
		 * \param _bChecked True to check the check box.
		 */
		inline void												SetChecked( LSN_CHECKS _cCheck, bool _bChecked ) { m_bCheck[_cCheck] = _bChecked; }

		/**
		 * Determines whether dithering applies to the selected format (16-bit only).
		 *
		 * \return Returns true if dithering can be enabled.
		 */
		bool													DitherEnabled() const;

		/**
		 * Gets the sample rate of the selected format.
		 *
		 * \return Returns the sample rate, in Hz.
		 */
		uint32_t												Hz() const;

		/**
		 * Evaluates a string as an expression (such as "7*9") with a finite numeric result.
		 *
		 * \param _sText The text to evaluate.
		 * \param _dValue Receives the number.
		 * \return Returns true if the text is a valid expression with a finite numeric result.
		 */
		static bool												ParseDouble( const std::string &_sText, double &_dValue );

		/**
		 * Evaluates a string as an expression (such as "60*60") with a numeric result that is not negative, converted to an unsigned integer.
		 *
		 * \param _sText The text to evaluate.
		 * \param _ui64Value Receives the number.
		 * \return Returns true if the text is a valid expression with a result that is not negative.
		 */
		static bool												ParseUInt64( const std::string &_sText, uint64_t &_ui64Value );

		/**
		 * Converts a wide string to UTF-8.
		 *
		 * \param _pwcText The string to convert.
		 * \return Returns the UTF-8 string, or an empty string on failure.
		 */
		static std::string										WideToUtf8( const wchar_t * _pwcText );

	protected :
		LSN_AUDIO_OPTIONS *										m_paoOptions = nullptr;			/**< The audio options being edited. */
		uint32_t												m_ui32Device = 0;				/**< The index of the output device. */
		uint32_t												m_ui32FormatCode = 0;			/**< The output format and rate:  the sample format in the top 8 bits and the rate / 25 in the low 24 bits. */
		int														m_iTrack[LSN_TR_TOTAL] = {};	/**< The positions of the track bars. */
		std::string												m_sTrackText[LSN_TR_TOTAL];		/**< The texts of the fields beside the track bars. */
		std::string												m_sFilter[LSN_FE_TOTAL];		/**< The texts of the filter fields. */
		bool													m_bCheck[LSN_CH_TOTAL] = {};	/**< The states of the check boxes. */
		std::vector<uint32_t>									m_vFormats;						/**< The format codes the device supports (see m_ui32FormatCode). */

		/**
		 * Reads the filter fields into an audio profile.
		 *
		 * \param _apProfile Receives the profile.
		 * \return Returns false if a filter field is not a valid number.
		 */
		bool													Profile( LSN_AUDIO_PROFILE &_apProfile ) const;

		/**
		 * Fills the filter fields from an audio profile.
		 *
		 * \param _apProfile The profile.
		 */
		void													SetProfile( const LSN_AUDIO_PROFILE &_apProfile );

		/**
		 * Converts a filter frequency to text.
		 *
		 * \param _fValue The value to convert.
		 * \return Returns the text.
		 */
		static std::string										FloatText( float _fValue );

		/**
		 * Converts the low-pass filter pole and zero to the text of the LPF field.
		 *
		 * \param _fPole The pole frequency.
		 * \param _fZero The zero frequency.
		 * \return Returns the text.
		 */
		static std::string										LpfText( float _fPole, float _fZero );

		/**
		 * Reads the low-pass filter pole and optional zero from the text of the LPF field.
		 *
		 * \param _sText The text to read.
		 * \param _fPole Receives the pole frequency.
		 * \param _fZero Receives the zero frequency.
		 * \return Returns true if the text is valid.
		 */
		static bool												ParseLpf( const std::string &_sText, float &_fPole, float &_fZero );
	};

	/**
	 * Class CAudioRecordingModel
	 * \brief The platform-independent logic of the Recording page of the Audio Options dialog.
	 *
	 * Description: The platform-independent logic of the Recording page of the Audio Options dialog.
	 */
	class CAudioRecordingModel {
	public :
		/** The streams that can be recorded. */
		enum LSN_STREAMS {
			LSN_S_RAW,		/**< The raw APU output. */
			LSN_S_OUT,		/**< The final (filtered) output. */
			LSN_S_TOTAL		/**< The number of streams. */
		};

		/** The metadata check boxes. */
		enum LSN_META {
			LSN_M_PULSE1,		/**< Pulse 1. */
			LSN_M_PULSE2,		/**< Pulse 2. */
			LSN_M_TRIANGLE,		/**< The triangle. */
			LSN_M_NOISE,		/**< The noise. */
			LSN_M_DMC,			/**< The DMC. */
			LSN_M_STATUS,		/**< The status register. */
			LSN_M_FRAME,		/**< The frame counter. */
			LSN_M_REDUNDANT,	/**< Redundant writes. */
			LSN_M_TOTAL			/**< The number of metadata check boxes. */
		};

		/** The results of verifying the page. */
		enum LSN_VERIFY {
			LSN_V_OK,		/**< The page is valid. */
			LSN_V_PATH,		/**< A path is invalid. */
			LSN_V_START,	/**< A start condition is invalid. */
			LSN_V_END,		/**< An end condition is invalid. */
		};

		/**
		 * Struct LSN_STREAM
		 * \brief The settings of one recording stream.
		 *
		 * Description: The settings of one recording stream.
		 */
		struct LSN_STREAM {
			std::string											sPath;							/**< The UTF-8 path of the file. */
			std::string											sStart;							/**< The text of the start-condition parameter. */
			std::string											sEnd;							/**< The text of the end-condition parameter. */
			int64_t												i64Format = 0;					/**< The format of the file. */
			int64_t												i64Bits = 16;					/**< The bits per sample. */
			int64_t												i64Start = 0;					/**< The start condition. */
			int64_t												i64End = 0;						/**< The end condition. */
			bool												bEnabled = false;				/**< Whether the stream is recorded. */
			bool												bDither = false;				/**< Whether dithering is applied. */
			bool												bMeta = false;					/**< Whether metadata is written. */
			bool												bMetaFlags[LSN_M_TOTAL] = {};	/**< Which metadata is written (indexed by LSN_META). */
		};

		/**
		 * Loads the two audio streams (raw and output) from the options into the editable fields.
		 *
		 * \param _poOptions The options holding the stream settings and histories.
		 * \param _dApuHz The APU clock rate, the sample rate of the raw stream.
		 */
		void													Init( LSN_OPTIONS * _poOptions, double _dApuHz );

		/**
		 * Writes both streams back into the options passed to Init(), adding the start and end values to their histories.
		 */
		void													Save();

		/**
		 * Gets the editable fields of a stream.
		 *
		 * \param _sStream The stream.
		 * \return Returns the fields of the stream.
		 */
		inline LSN_STREAM &										Stream( LSN_STREAMS _sStream ) { return m_sStreams[_sStream]; }

		/**
		 * Gets the editable fields of a stream.
		 *
		 * \param _sStream The stream.
		 * \return Returns the fields of the stream.
		 */
		inline const LSN_STREAM &								Stream( LSN_STREAMS _sStream ) const { return m_sStreams[_sStream]; }

		/**
		 * Gets the sample formats a stream can use (PCM or floating point).
		 *
		 * \return Returns the format choices.
		 */
		static std::vector<LSN_UI_CHOICE>						FormatChoices();

		/**
		 * Gets the PCM bit depths a stream can use.
		 *
		 * \return Returns the bit-depth choices.
		 */
		static std::vector<LSN_UI_CHOICE>						BitsChoices();

		/**
		 * Gets the conditions that can start a recording.
		 *
		 * \return Returns the start-condition choices.
		 */
		static std::vector<LSN_UI_CHOICE>						StartChoices();

		/**
		 * Gets the conditions that can end a recording.
		 *
		 * \return Returns the end-condition choices.
		 */
		static std::vector<LSN_UI_CHOICE>						EndChoices();

		/**
		 * Gets the formats of the register-log metadata file.
		 *
		 * \return Returns the metadata-format choices.
		 */
		static std::vector<LSN_UI_CHOICE>						MetaFormatChoices();

		/**
		 * Gets the text that shows the sample rate of a stream.
		 *
		 * \param _sStream The stream.
		 * \return Returns the APU rate for the raw stream, or the "decided by the output" text for the output stream.
		 */
		std::string												HzText( LSN_STREAMS _sStream ) const;

		/**
		 * Determines whether a stream is enabled.
		 *
		 * \param _sStream The stream.
		 * \return Returns true if the stream is enabled.
		 */
		inline bool												Enabled( LSN_STREAMS _sStream ) const { return m_sStreams[_sStream].bEnabled; }

		/**
		 * Determines whether the bit depth of a stream applies (an enabled PCM stream).
		 *
		 * \param _sStream The stream.
		 * \return Returns true if the bit depth can be changed.
		 */
		inline bool												BitsEnabled( LSN_STREAMS _sStream ) const { return Enabled( _sStream ) && m_sStreams[_sStream].i64Format == CWavFile::LSN_F_PCM; }

		/**
		 * Determines whether dithering applies to a stream (an enabled 16-bit PCM stream).
		 *
		 * \param _sStream The stream.
		 * \return Returns true if dithering can be enabled.
		 */
		inline bool												DitherEnabled( LSN_STREAMS _sStream ) const { return BitsEnabled( _sStream ) && m_sStreams[_sStream].i64Bits == 16; }

		/**
		 * Determines whether the start condition of a stream takes a parameter.
		 *
		 * \param _sStream The stream.
		 * \return Returns true if the start parameter can be edited.
		 */
		inline bool												StartParmEnabled( LSN_STREAMS _sStream ) const {
			return Enabled( _sStream ) && m_sStreams[_sStream].i64Start != CWavFile::LSN_SC_NONE && m_sStreams[_sStream].i64Start != CWavFile::LSN_SC_FIRST_NON_ZERO;
		}

		/**
		 * Determines whether the end condition of a stream takes a parameter.
		 *
		 * \param _sStream The stream.
		 * \return Returns true if the end parameter can be edited.
		 */
		inline bool												EndParmEnabled( LSN_STREAMS _sStream ) const { return Enabled( _sStream ) && m_sStreams[_sStream].i64End != CWavFile::LSN_EC_NONE; }

		/**
		 * Determines whether the metadata options of a stream apply (an enabled stream with metadata).
		 *
		 * \param _sStream The stream.
		 * \return Returns true if the metadata options can be changed.
		 */
		inline bool												MetaEnabled( LSN_STREAMS _sStream ) const { return Enabled( _sStream ) && m_sStreams[_sStream].bMeta; }

		/**
		 * Checks or unchecks every metadata register group of a stream (except "redundant").
		 *
		 * \param _sStream The stream.
		 * \param _bSet True to check them all, false to uncheck them all.
		 */
		void													SetAllMeta( LSN_STREAMS _sStream, bool _bSet );

		/**
		 * Checks the enabled streams for a missing path or an invalid start or end parameter.
		 *
		 * \param _sStream Receives the stream with the error.
		 * \param _sError Receives the error message.
		 * \return Returns LSN_V_OK if every enabled stream is valid, otherwise the field with the error.
		 */
		LSN_VERIFY												Verify( LSN_STREAMS &_sStream, std::string &_sError ) const;

		/**
		 * Gets the folder in which to start browsing for the file of a stream.
		 *
		 * \param _sStream The stream.
		 * \return Returns the UTF-8 folder.
		 */
		std::string												BrowseFolder( LSN_STREAMS _sStream ) const;

		/**
		 * Sets the file of a stream from a browse dialog (adding .wav if there is no extension) and remembers its folder.
		 *
		 * \param _sStream The stream.
		 * \param _sPath The UTF-8 path chosen.
		 */
		void													SetBrowsedPath( LSN_STREAMS _sStream, const std::string &_sPath );

		/**
		 * Converts a wide string to UTF-8.
		 *
		 * \param _wsText The string to convert.
		 * \return Returns the UTF-8 string, or an empty string on failure.
		 */
		static std::string										ToUtf8( const std::wstring &_wsText );

		/**
		 * Converts a UTF-8 string to a wide string.
		 *
		 * \param _sText The string to convert.
		 * \return Returns the wide string, or an empty string on failure.
		 */
		static std::wstring										ToWide( const std::string &_sText );

	protected :
		LSN_OPTIONS *											m_poOptions = nullptr;		/**< The options being edited. */
		double													m_dApuHz = 0.0;				/**< The rate of the APU, in Hz. */
		LSN_STREAM												m_sStreams[LSN_S_TOTAL];	/**< The streams being edited. */

		/**
		 * Copies stream-to-file options into the editable fields of a stream.
		 *
		 * \param _stfoOptions The stream options.
		 * \param _vStart The history of start parameters (the first is shown).
		 * \param _vEnd The history of end parameters (the first is shown).
		 * \param _sStream Receives the fields.
		 */
		static void												Load( const CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoOptions, const std::vector<std::wstring> &_vStart, const std::vector<std::wstring> &_vEnd, LSN_STREAM &_sStream );

		/**
		 * Copies the editable fields of a stream into stream-to-file options, adding valid start and end parameters to their histories.
		 *
		 * \param _sStream The fields.
		 * \param _stfoOptions Receives the stream options.
		 * \param _vStart The history of start parameters.
		 * \param _vEnd The history of end parameters.
		 */
		static void												Store( const LSN_STREAM &_sStream, CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoOptions, std::vector<std::wstring> &_vStart, std::vector<std::wstring> &_vEnd );
	};

}
