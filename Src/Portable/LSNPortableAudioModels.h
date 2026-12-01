#pragma once

#include "LSNPortableInputModels.h"
#include "../Audio/LSNAudioOptions.h"
#include "../Options/LSNOptions.h"
#include "../Wav/LSNWavFile.h"

#include <string>
#include <vector>

namespace lsn {

	class CAudioPageModel {
	public :
		enum LSN_TRACKS {
			LSN_TR_VOLUME,
			LSN_TR_BG_VOL,
			LSN_TR_CHAR_VOLUME,
			LSN_TR_PULSE1,
			LSN_TR_PULSE2,
			LSN_TR_TRIANGLE,
			LSN_TR_NOISE,
			LSN_TR_DMC,
			LSN_TR_TOTAL
		};

		enum LSN_FILTERS {
			LSN_FE_LPF,
			LSN_FE_HPF0,
			LSN_FE_HPF1,
			LSN_FE_HPF2,
			LSN_FE_TOTAL
		};

		enum LSN_CHECKS {
			LSN_CH_ENABLED,
			LSN_CH_DITHER,
			LSN_CH_LPF,
			LSN_CH_HPF0,
			LSN_CH_HPF1,
			LSN_CH_HPF2,
			LSN_CH_INVERT,
			LSN_CH_NOISE,
			LSN_CH_RP2A02,
			LSN_CH_TOTAL
		};

		void													Init( LSN_AUDIO_OPTIONS * _paoOptions );

		void													Save();

		std::vector<LSN_UI_CHOICE>								DeviceChoices() const;

		std::vector<LSN_UI_CHOICE>								FormatChoices() const;

		static std::vector<LSN_UI_CHOICE>						PresetChoices();

		int														DeviceIndex() const;

		int														FormatIndex() const;

		int														PresetIndex() const;

		void													SetDevice( int _iIdx );

		void													SetFormat( int _iIdx );

		void													SetPreset( int _iIdx );

		static int												TrackMax( LSN_TRACKS _tTrack );

		inline int												Track( LSN_TRACKS _tTrack ) const { return m_iTrack[_tTrack]; }

		inline const std::string &								TrackText( LSN_TRACKS _tTrack ) const { return m_sTrackText[_tTrack]; }

		void													SetTrack( LSN_TRACKS _tTrack, int _iPos );

		void													SetTrackText( LSN_TRACKS _tTrack, const std::string &_sText );

		inline const std::string &								FilterText( LSN_FILTERS _fFilter ) const { return m_sFilter[_fFilter]; }

		inline void												SetFilterText( LSN_FILTERS _fFilter, const std::string &_sText ) { m_sFilter[_fFilter] = _sText; }

		inline bool												Checked( LSN_CHECKS _cCheck ) const { return m_bCheck[_cCheck]; }

		inline void												SetChecked( LSN_CHECKS _cCheck, bool _bChecked ) { m_bCheck[_cCheck] = _bChecked; }

		bool													DitherEnabled() const;

		uint32_t												Hz() const;

		static bool												ParseDouble( const std::string &_sText, double &_dValue );

		static bool												ParseUInt64( const std::string &_sText, uint64_t &_ui64Value );

		static std::string										WideToUtf8( const wchar_t * _pwcText );

	protected :
		LSN_AUDIO_OPTIONS *										m_paoOptions = nullptr;
		uint32_t												m_ui32Device = 0;
		uint32_t												m_ui32FormatCode = 0;
		int														m_iTrack[LSN_TR_TOTAL] = {};
		std::string												m_sTrackText[LSN_TR_TOTAL];
		std::string												m_sFilter[LSN_FE_TOTAL];
		bool													m_bCheck[LSN_CH_TOTAL] = {};
		std::vector<uint32_t>									m_vFormats;

		bool													Profile( LSN_AUDIO_PROFILE &_apProfile ) const;

		void													SetProfile( const LSN_AUDIO_PROFILE &_apProfile );

		static std::string										FloatText( float _fValue );

		static std::string										LpfText( float _fPole, float _fZero );

		static bool												ParseLpf( const std::string &_sText, float &_fPole, float &_fZero );
	};

	class CAudioRecordingModel {
	public :
		enum LSN_STREAMS {
			LSN_S_RAW,
			LSN_S_OUT,
			LSN_S_TOTAL
		};

		enum LSN_META {
			LSN_M_PULSE1,
			LSN_M_PULSE2,
			LSN_M_TRIANGLE,
			LSN_M_NOISE,
			LSN_M_DMC,
			LSN_M_STATUS,
			LSN_M_FRAME,
			LSN_M_REDUNDANT,
			LSN_M_TOTAL
		};

		enum LSN_VERIFY {
			LSN_V_OK,
			LSN_V_PATH,
			LSN_V_START,
			LSN_V_END,
		};

		struct LSN_STREAM {
			std::string											sPath;
			std::string											sStart;
			std::string											sEnd;
			int64_t												i64Format = 0;
			int64_t												i64Bits = 16;
			int64_t												i64Start = 0;
			int64_t												i64End = 0;
			bool												bEnabled = false;
			bool												bDither = false;
			bool												bMeta = false;
			bool												bMetaFlags[LSN_M_TOTAL] = {};
		};

		void													Init( LSN_OPTIONS * _poOptions, double _dApuHz );

		void													Save();

		inline LSN_STREAM &										Stream( LSN_STREAMS _sStream ) { return m_sStreams[_sStream]; }

		inline const LSN_STREAM &								Stream( LSN_STREAMS _sStream ) const { return m_sStreams[_sStream]; }

		static std::vector<LSN_UI_CHOICE>						FormatChoices();

		static std::vector<LSN_UI_CHOICE>						BitsChoices();

		static std::vector<LSN_UI_CHOICE>						StartChoices();

		static std::vector<LSN_UI_CHOICE>						EndChoices();

		static std::vector<LSN_UI_CHOICE>						MetaFormatChoices();

		std::string												HzText( LSN_STREAMS _sStream ) const;

		inline bool												Enabled( LSN_STREAMS _sStream ) const { return m_sStreams[_sStream].bEnabled; }

		inline bool												BitsEnabled( LSN_STREAMS _sStream ) const { return Enabled( _sStream ) && m_sStreams[_sStream].i64Format == CWavFile::LSN_F_PCM; }

		inline bool												DitherEnabled( LSN_STREAMS _sStream ) const { return BitsEnabled( _sStream ) && m_sStreams[_sStream].i64Bits == 16; }

		inline bool												StartParmEnabled( LSN_STREAMS _sStream ) const {
			return Enabled( _sStream ) && m_sStreams[_sStream].i64Start != CWavFile::LSN_SC_NONE && m_sStreams[_sStream].i64Start != CWavFile::LSN_SC_FIRST_NON_ZERO;
		}

		inline bool												EndParmEnabled( LSN_STREAMS _sStream ) const { return Enabled( _sStream ) && m_sStreams[_sStream].i64End != CWavFile::LSN_EC_NONE; }

		inline bool												MetaEnabled( LSN_STREAMS _sStream ) const { return Enabled( _sStream ) && m_sStreams[_sStream].bMeta; }

		void													SetAllMeta( LSN_STREAMS _sStream, bool _bSet );

		LSN_VERIFY												Verify( LSN_STREAMS &_sStream, std::string &_sError ) const;

		std::string												BrowseFolder( LSN_STREAMS _sStream ) const;

		void													SetBrowsedPath( LSN_STREAMS _sStream, const std::string &_sPath );

		static std::string										ToUtf8( const std::wstring &_wsText );

		static std::wstring										ToWide( const std::string &_sText );

	protected :
		LSN_OPTIONS *											m_poOptions = nullptr;
		double													m_dApuHz = 0.0;
		LSN_STREAM												m_sStreams[LSN_S_TOTAL];

		static void												Load( const CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoOptions, const std::vector<std::wstring> &_vStart, const std::vector<std::wstring> &_vEnd, LSN_STREAM &_sStream );

		static void												Store( const LSN_STREAM &_sStream, CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoOptions, std::vector<std::wstring> &_vStart, std::vector<std::wstring> &_vEnd );
	};

}
