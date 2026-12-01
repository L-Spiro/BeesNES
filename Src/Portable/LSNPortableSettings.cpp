/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Settings for the macOS and Linux front ends, stored as JSON (via LSON).
 */

#include "LSNPortableSettings.h"
#include "../Utilities/LSNUtilities.h"

#include <LSONJson.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>

namespace lsn {

	namespace {

		/**
		 * Escapes a UTF-8 string for JSON (LSON writes strings verbatim).
		 *
		 * \param _sText The text to escape.
		 * \return Returns the escaped text.
		 */
		std::string										Escape( const std::string &_sText ) {
			std::string sRet;
			sRet.reserve( _sText.size() + 8 );
			for ( char cThis : _sText ) {
				switch ( cThis ) {
					case '"' : { sRet += "\\\""; break; }
					case '\\' : { sRet += "\\\\"; break; }
					case '\n' : { sRet += "\\n"; break; }
					case '\r' : { sRet += "\\r"; break; }
					case '\t' : { sRet += "\\t"; break; }
					default : {
						if ( static_cast<unsigned char>(cThis) < 0x20 ) {
							static const char szHex[] = "0123456789ABCDEF";
							sRet += "\\u00";
							sRet += szHex[(cThis>>4)&0xF];
							sRet += szHex[cThis&0xF];
						}
						else { sRet += cThis; }
					}
				}
			}
			return sRet;
		}

		/**
		 * Unescapes a JSON string (LSON returns strings verbatim).
		 *
		 * \param _svText The text to unescape.
		 * \return Returns the unescaped UTF-8 text.
		 */
		std::string										Unescape( std::string_view _svText ) {
			std::string sRet;
			sRet.reserve( _svText.size() );
			for ( size_t I = 0; I < _svText.size(); ++I ) {
				if ( _svText[I] != '\\' || I + 1 >= _svText.size() ) {
					sRet += _svText[I];
					continue;
				}
				char cEsc = _svText[++I];
				switch ( cEsc ) {
					case 'n' : { sRet += '\n'; break; }
					case 'r' : { sRet += '\r'; break; }
					case 't' : { sRet += '\t'; break; }
					case 'b' : { sRet += '\b'; break; }
					case 'f' : { sRet += '\f'; break; }
					case 'u' : {
						if ( I + 4 < _svText.size() ) {
							uint32_t ui32Code = uint32_t( std::stoul( std::string( _svText.substr( I + 1, 4 ) ), nullptr, 16 ) );
							I += 4;
							// Surrogate pair.
							if ( ui32Code >= 0xD800 && ui32Code < 0xDC00 && I + 6 < _svText.size() && _svText[I+1] == '\\' && _svText[I+2] == 'u' ) {
								uint32_t ui32Low = uint32_t( std::stoul( std::string( _svText.substr( I + 3, 4 ) ), nullptr, 16 ) );
								if ( ui32Low >= 0xDC00 && ui32Low < 0xE000 ) {
									ui32Code = 0x10000 + ((ui32Code - 0xD800) << 10) + (ui32Low - 0xDC00);
									I += 6;
								}
							}
							if ( ui32Code < 0x80 ) { sRet += char( ui32Code ); }
							else if ( ui32Code < 0x800 ) {
								sRet += char( 0xC0 | (ui32Code >> 6) );
								sRet += char( 0x80 | (ui32Code & 0x3F) );
							}
							else if ( ui32Code < 0x10000 ) {
								sRet += char( 0xE0 | (ui32Code >> 12) );
								sRet += char( 0x80 | ((ui32Code >> 6) & 0x3F) );
								sRet += char( 0x80 | (ui32Code & 0x3F) );
							}
							else {
								sRet += char( 0xF0 | (ui32Code >> 18) );
								sRet += char( 0x80 | ((ui32Code >> 12) & 0x3F) );
								sRet += char( 0x80 | ((ui32Code >> 6) & 0x3F) );
								sRet += char( 0x80 | (ui32Code & 0x3F) );
							}
						}
						break;
					}
					default : { sRet += cEsc; }		// \" \\ \/
				}
			}
			return sRet;
		}

		/**
		 * Converts UTF-16 to UTF-8.
		 *
		 * \param _u16Text The text to convert.
		 * \return Returns the UTF-8 text.
		 */
		std::string										ToUtf8( const std::u16string &_u16Text ) {
			std::u8string u8Tmp = CUtilities::Utf16ToUtf8( _u16Text.c_str() );
			return std::string( u8Tmp.begin(), u8Tmp.end() );
		}

		/**
		 * Converts UTF-8 to UTF-16.
		 *
		 * \param _sText The text to convert.
		 * \return Returns the UTF-16 text.
		 */
		std::u16string									ToUtf16( const std::string &_sText ) {
			return std::filesystem::path( std::u8string( _sText.begin(), _sText.end() ) ).u16string();
		}

		/**
		 * Adds a number member to an object element.
		 *
		 * \param _eObj The object.
		 * \param _pcName The member name.
		 * \param _dValue The value.
		 */
		void											AddNumber( lson::CJson::LSON_ELEMENT &_eObj, const char * _pcName, double _dValue ) {
			auto aElem = std::make_unique<lson::CJson::LSON_ELEMENT>();
			lson::CJson::CreateNumberElement( _pcName, _dValue, (*aElem) );
			_eObj.vObjectMembers.push_back( std::move( aElem ) );
		}

		/**
		 * Adds a Boolean member to an object element.
		 *
		 * \param _eObj The object.
		 * \param _pcName The member name.
		 * \param _bValue The value.
		 */
		void											AddBool( lson::CJson::LSON_ELEMENT &_eObj, const char * _pcName, bool _bValue ) {
			auto aElem = std::make_unique<lson::CJson::LSON_ELEMENT>();
			if ( _bValue ) { lson::CJson::CreateTrueElement( _pcName, (*aElem) ); }
			else { lson::CJson::CreateFalseElement( _pcName, (*aElem) ); }
			_eObj.vObjectMembers.push_back( std::move( aElem ) );
		}

		/**
		 * Adds a string member (or array value if _pcName is empty) to an element.
		 *
		 * \param _eObj The object or array.
		 * \param _pcName The member name.
		 * \param _u16Value The value.
		 */
		void											AddString( lson::CJson::LSON_ELEMENT &_eObj, const char * _pcName, const std::u16string &_u16Value ) {
			auto aElem = std::make_unique<lson::CJson::LSON_ELEMENT>();
			lson::CJson::CreateStringElement( _pcName, Escape( ToUtf8( _u16Value ) ), (*aElem) );
			_eObj.vObjectMembers.push_back( std::move( aElem ) );
		}

		/**
		 * Adds an object member to an object element.
		 *
		 * \param _eObj The parent object.
		 * \param _pcName The member name.
		 * \return Returns the new object.
		 */
		lson::CJson::LSON_ELEMENT &						AddObject( lson::CJson::LSON_ELEMENT &_eObj, const char * _pcName ) {
			auto aElem = std::make_unique<lson::CJson::LSON_ELEMENT>();
			lson::CJson::CreateObjectElement( _pcName, (*aElem) );
			_eObj.vObjectMembers.push_back( std::move( aElem ) );
			return (*_eObj.vObjectMembers.back());
		}

		/**
		 * Reads JSON values from an object.
		 */
		struct LSN_READER {
			/** The parser. */
			lson::CJson &								jJson;

			/**
			 * Gets a member.
			 *
			 * \param _pjvObj The object, or nullptr.
			 * \param _pcName The member name.
			 * \return Returns the member or nullptr.
			 */
			const lson::CJsonContainer::LSON_JSON_VALUE *
														Get( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvObj, const char * _pcName ) const {
				if ( !_pjvObj || _pjvObj->vtType != lson::CJsonContainer::LSON_VT_OBJECT ) { return nullptr; }
				return jJson.GetContainer()->GetMemberByName( (*_pjvObj), _pcName );
			}

			/**
			 * Reads a number if present.
			 *
			 * \param _pjvObj The object.
			 * \param _pcName The member name.
			 * \param _tValue Receives the value.
			 */
			template <typename _tType>
			void										Number( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvObj, const char * _pcName, _tType &_tValue ) const {
				const auto * pjvVal = Get( _pjvObj, _pcName );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_DECIMAL && std::isfinite( pjvVal->u.dDecimal ) ) {
					_tValue = static_cast<_tType>(pjvVal->u.dDecimal);
				}
			}

			/**
			 * Reads a Boolean if present.
			 *
			 * \param _pjvObj The object.
			 * \param _pcName The member name.
			 * \param _bValue Receives the value.
			 */
			void										Bool( const lson::CJsonContainer::LSON_JSON_VALUE * _pjvObj, const char * _pcName, bool &_bValue ) const {
				const auto * pjvVal = Get( _pjvObj, _pcName );
				if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_TRUE ) { _bValue = true; }
				else if ( pjvVal && pjvVal->vtType == lson::CJsonContainer::LSON_VT_FALSE ) { _bValue = false; }
			}

			/**
			 * Converts a string value to UTF-16.
			 *
			 * \param _jvVal The value.
			 * \param _u16Value Receives the value.
			 * \return Returns true if the value is a string.
			 */
			bool										String( const lson::CJsonContainer::LSON_JSON_VALUE &_jvVal, std::u16string &_u16Value ) const {
				if ( _jvVal.vtType != lson::CJsonContainer::LSON_VT_STRING ) { return false; }
				_u16Value = ToUtf16( Unescape( jJson.GetContainer()->GetString( _jvVal.u.stString ) ) );
				return true;
			}
		};

	}	// namespace

	// == Functions.
	/**
	 * Loads settings from a JSON file.  Missing values keep their defaults.
	 *
	 * \param _pPath The file to load.
	 * \return Returns true if the file was loaded and parsed.
	 */
	bool CPortableSettings::Load( const std::filesystem::path &_pPath ) {
		try {
			std::vector<char> vText;
			{
				std::ifstream ifFile( _pPath, std::ios::binary );
				if ( !ifFile ) { return false; }
				vText.assign( std::istreambuf_iterator<char>( ifFile ), std::istreambuf_iterator<char>() );
			}
			// The lexer needs 2 terminating NULs.
			vText.push_back( '\0' );
			vText.push_back( '\0' );

			lson::CJson jJson;
			if ( !jJson.SetJson( vText.data() ) || !jJson.GetContainer() ) { return false; }
			LSN_READER rRead = { jJson };
			const auto * pjvRoot = &jJson.GetContainer()->GetValue( jJson.GetContainer()->GetRoot() );

			const auto * pjvWindow = rRead.Get( pjvRoot, "Window" );
			rRead.Number( pjvWindow, "Scale", dScale );
			dScale = SnapScale( dScale );

			const auto * pjvVideo = rRead.Get( pjvRoot, "Video" );
			uint32_t ui32Filter = uint32_t( fFilter );
			rRead.Number( pjvVideo, "Filter", ui32Filter );
			if ( ui32Filter <= uint32_t( CFilterBase::LSN_F_DENDY_CRT_FULL ) ) { fFilter = CFilterBase::LSN_FILTERS( ui32Filter ); }
#ifdef LSN_VULKAN1
			else if ( ui32Filter >= uint32_t( CFilterBase::LSN_F_INDEXED_VULKAN1 ) && ui32Filter <= uint32_t( CFilterBase::LSN_F_DENDY_CRT_FULL_VULKAN1 ) ) { fFilter = CFilterBase::LSN_FILTERS( ui32Filter ); }
#endif

			const auto * pjvOptions = rRead.Get( pjvRoot, "Options" );
			uint32_t ui32Region = uint32_t( pmRegion );
			rRead.Number( pjvOptions, "Region", ui32Region );
			pmRegion = ui32Region < uint32_t( LSN_PM_CONSOLE_TOTAL ) ? LSN_PPU_METRICS( ui32Region ) : LSN_PM_UNKNOWN;

			const auto * pjvFiles = rRead.Get( pjvRoot, "Files" );
			if ( const auto * pjvVal = rRead.Get( pjvFiles, "DefaultRomPath" ) ) { rRead.String( (*pjvVal), u16DefaultRomPath ); }
			if ( const auto * pjvRecent = rRead.Get( pjvFiles, "Recent" ) ) {
				if ( pjvRecent->vtType == lson::CJsonContainer::LSON_VT_ARRAY ) {
					vRecentFiles.clear();
					for ( size_t I = 0; I < pjvRecent->vArray.size() && vRecentFiles.size() < LSN_PORTABLE_RECENT_LIMIT; ++I ) {
						std::u16string u16Tmp;
						if ( rRead.String( jJson.GetContainer()->GetValue( pjvRecent->vArray[I] ), u16Tmp ) && u16Tmp.size() ) {
							vRecentFiles.push_back( u16Tmp );
						}
					}
				}
			}

			// The same fields CBeesNes::SaveAudioSettings() writes.
			const auto * pjvAudio = rRead.Get( pjvRoot, "Audio" );
			if ( pjvAudio ) {
				uint32_t ui32Format = uint32_t( aoAudio.afFormat.sfFormat );
				rRead.Number( pjvAudio, "Format", ui32Format );
				if ( const LSN_AUDIO_FORMATS * pafFormat = LSN_AUDIO_OPTIONS::FormatByEnum( LSN_SAMPLE_FORMAT( ui32Format ) ) ) {
					aoAudio.afFormat.sfFormat = pafFormat->sfFormat;
					aoAudio.afFormat.ui16Channels = uint16_t( pafFormat->ui16Channels );
					aoAudio.afFormat.ui16BitsPerChannel = pafFormat->ui16BitsPerChannel;
				}
				rRead.Number( pjvAudio, "OutputHz", aoAudio.ui32OutputHz );
				rRead.Bool( pjvAudio, "Enabled", aoAudio.bEnabled );
				rRead.Bool( pjvAudio, "Dither", aoAudio.bDither );
				rRead.Number( pjvAudio, "Volume", aoAudio.fVolume );
				rRead.Number( pjvAudio, "BackgroundVolume", aoAudio.fBgVol );

				const auto * pjvChar = rRead.Get( pjvAudio, "Characteristics" );
				LSN_AUDIO_PROFILE & apProf = aoAudio.apCharacteristics;
				rRead.Bool( pjvChar, "LpfEnable", apProf.bLpfEnable );
				rRead.Number( pjvChar, "Lpf", apProf.fLpf );
				rRead.Number( pjvChar, "Zero", apProf.fZero );
				rRead.Bool( pjvChar, "Hpf0Enable", apProf.bHpf0Enable );
				rRead.Number( pjvChar, "Hpf0", apProf.fHpf0 );
				rRead.Bool( pjvChar, "Hpf1Enable", apProf.bHpf1Enable );
				rRead.Number( pjvChar, "Hpf1", apProf.fHpf1 );
				rRead.Bool( pjvChar, "Hpf2Enable", apProf.bHpf2Enable );
				rRead.Number( pjvChar, "Hpf2", apProf.fHpf2 );
				rRead.Number( pjvChar, "Volume", apProf.fVolume );
				rRead.Number( pjvChar, "Pulse1Volume", apProf.fP1Volume );
				rRead.Number( pjvChar, "Pulse2Volume", apProf.fP2Volume );
				rRead.Number( pjvChar, "TriangleVolume", apProf.fTVolume );
				rRead.Number( pjvChar, "NoiseVolume", apProf.fNVolume );
				rRead.Number( pjvChar, "DmcVolume", apProf.fDmcVolume );
				rRead.Bool( pjvChar, "Noise", apProf.bNoise );
				rRead.Bool( pjvChar, "Invert", apProf.bInvert );
				rRead.Bool( pjvChar, "Rp2A02", apProf.bRp2A02 );
				uint32_t ui32Mode = uint32_t( apProf.fmFilterMode );
				rRead.Number( pjvChar, "FilterMode", ui32Mode );
				if ( ui32Mode <= uint32_t( LSN_FM_RF_2 ) ) { apProf.fmFilterMode = LSN_FILTERING_MODE( ui32Mode ); }
			}
			if ( aoAudio.ui32OutputHz < 8000 || aoAudio.ui32OutputHz > 384000 ) { aoAudio.ui32OutputHz = LSN_AUDIO_OPTIONS().ui32OutputHz; }
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Saves settings to a JSON file.
	 *
	 * \param _pPath The file to write.
	 * \return Returns true if the file was written.
	 */
	bool CPortableSettings::Save( const std::filesystem::path &_pPath ) const {
		try {
			lson::CJson::LSON_ELEMENT eRoot;
			lson::CJson::CreateObjectElement( "", eRoot );
			AddNumber( eRoot, "Version", LSN_PORTABLE_SETTINGS_VERSION );

			lson::CJson::LSON_ELEMENT & eWindow = AddObject( eRoot, "Window" );
			AddNumber( eWindow, "Scale", dScale );

			lson::CJson::LSON_ELEMENT & eVideo = AddObject( eRoot, "Video" );
			AddNumber( eVideo, "Filter", double( fFilter ) );

			lson::CJson::LSON_ELEMENT & eOptions = AddObject( eRoot, "Options" );
			AddNumber( eOptions, "Region", double( pmRegion ) );

			lson::CJson::LSON_ELEMENT & eFiles = AddObject( eRoot, "Files" );
			AddString( eFiles, "DefaultRomPath", u16DefaultRomPath );
			{
				auto aRecent = std::make_unique<lson::CJson::LSON_ELEMENT>();
				lson::CJson::CreateArrayElement( "Recent", (*aRecent) );
				for ( const auto & aThis : vRecentFiles ) { AddString( (*aRecent), "", aThis ); }
				eFiles.vObjectMembers.push_back( std::move( aRecent ) );
			}

			// The same fields CBeesNes::SaveAudioSettings() writes.
			lson::CJson::LSON_ELEMENT & eAudio = AddObject( eRoot, "Audio" );
			AddNumber( eAudio, "Format", double( aoAudio.afFormat.sfFormat ) );
			AddNumber( eAudio, "OutputHz", aoAudio.ui32OutputHz );
			AddBool( eAudio, "Enabled", aoAudio.bEnabled );
			AddBool( eAudio, "Dither", aoAudio.bDither );
			AddNumber( eAudio, "Volume", aoAudio.fVolume );
			AddNumber( eAudio, "BackgroundVolume", aoAudio.fBgVol );

			const LSN_AUDIO_PROFILE & apProf = aoAudio.apCharacteristics;
			lson::CJson::LSON_ELEMENT & eChar = AddObject( eAudio, "Characteristics" );
			AddBool( eChar, "LpfEnable", apProf.bLpfEnable );
			AddNumber( eChar, "Lpf", apProf.fLpf );
			AddNumber( eChar, "Zero", apProf.fZero );
			AddBool( eChar, "Hpf0Enable", apProf.bHpf0Enable );
			AddNumber( eChar, "Hpf0", apProf.fHpf0 );
			AddBool( eChar, "Hpf1Enable", apProf.bHpf1Enable );
			AddNumber( eChar, "Hpf1", apProf.fHpf1 );
			AddBool( eChar, "Hpf2Enable", apProf.bHpf2Enable );
			AddNumber( eChar, "Hpf2", apProf.fHpf2 );
			AddNumber( eChar, "Volume", apProf.fVolume );
			AddNumber( eChar, "Pulse1Volume", apProf.fP1Volume );
			AddNumber( eChar, "Pulse2Volume", apProf.fP2Volume );
			AddNumber( eChar, "TriangleVolume", apProf.fTVolume );
			AddNumber( eChar, "NoiseVolume", apProf.fNVolume );
			AddNumber( eChar, "DmcVolume", apProf.fDmcVolume );
			AddBool( eChar, "Noise", apProf.bNoise );
			AddBool( eChar, "Invert", apProf.bInvert );
			AddBool( eChar, "Rp2A02", apProf.bRp2A02 );
			AddNumber( eChar, "FilterMode", double( apProf.fmFilterMode ) );

			std::vector<uint8_t> vBuffer;
			if ( !lson::CJson::WriteElement( eRoot, vBuffer, 0 ) ) { return false; }

			std::error_code ecError;
			std::filesystem::create_directories( _pPath.parent_path(), ecError );
			// Write to a temporary file, then rename, so a crash cannot leave a half-written file.
			std::filesystem::path pTmp = _pPath;
			pTmp += ".tmp";
			{
				std::ofstream ofFile( pTmp, std::ios::binary | std::ios::trunc );
				if ( !ofFile ) { return false; }
				ofFile.write( reinterpret_cast<const char *>(vBuffer.data()), std::streamsize( vBuffer.size() ) );
				if ( !ofFile ) { return false; }
			}
			std::filesystem::rename( pTmp, _pPath, ecError );
			return !ecError;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Adds a file to the top of the recent-files list, removing any duplicate.
	 *
	 * \param _u16Path The path to add.
	 */
	void CPortableSettings::AddRecent( const std::u16string &_u16Path ) {
		if ( _u16Path.empty() ) { return; }
		vRecentFiles.erase( std::remove( vRecentFiles.begin(), vRecentFiles.end(), _u16Path ), vRecentFiles.end() );
		vRecentFiles.insert( vRecentFiles.begin(), _u16Path );
		if ( vRecentFiles.size() > LSN_PORTABLE_RECENT_LIMIT ) { vRecentFiles.resize( LSN_PORTABLE_RECENT_LIMIT ); }
	}

	/**
	 * Snaps a scale to the step size used by the window (1/8, as on Windows).
	 *
	 * \param _dScale The scale to snap.
	 * \return Returns the snapped scale (never below one step).
	 */
	double CPortableSettings::SnapScale( double _dScale ) {
		if ( !std::isfinite( _dScale ) ) { return 3.0; }
		double dRet = std::round( _dScale * LSN_PORTABLE_SCALE_STEPS ) / LSN_PORTABLE_SCALE_STEPS;
		return std::clamp( dRet, 1.0 / LSN_PORTABLE_SCALE_STEPS, 64.0 );
	}

	bool CPortableSettings::LoadInput( const std::filesystem::path &_pPath, LSN_INPUT_OPTIONS &_ioOptions ) {
		try {
			std::vector<uint8_t> vFile;
			{
				std::ifstream ifFile( _pPath, std::ios::binary );
				if ( !ifFile ) { return false; }
				vFile.assign( std::istreambuf_iterator<char>( ifFile ), std::istreambuf_iterator<char>() );
			}
			size_t sPos = 0;
			auto aRead = [&]( void * _pvDst, size_t _sSize ) {
				if ( sPos + _sSize > vFile.size() ) { return false; }
				std::memcpy( _pvDst, vFile.data() + sPos, _sSize );
				sPos += _sSize;
				return true;
			};
			uint32_t ui32Magic = 0, ui32Version = 0, ui32EventSize = 0;
			if ( !aRead( &ui32Magic, sizeof( ui32Magic ) ) || ui32Magic != LSN_INPUT_MAGIC ) { return false; }
			if ( !aRead( &ui32Version, sizeof( ui32Version ) ) || ui32Version != LSN_INPUT_VERSION ) { return false; }
			if ( !aRead( &ui32EventSize, sizeof( ui32EventSize ) ) || ui32EventSize != sizeof( LSN_INPUT_EVENT ) ) { return false; }
			LSN_INPUT_OPTIONS ioTmp;
			ioTmp.bUseGlobal = true;
			uint8_t ui8Flags = 0;
			if ( !aRead( &ioTmp.ui8ConsoleType, 1 ) || !aRead( &ioTmp.ui8Expansion, 1 ) || !aRead( ioTmp.ui8Player, sizeof( ioTmp.ui8Player ) ) ||
				!aRead( &ui8Flags, 1 ) || !aRead( &ioTmp.ui8TurboSpeed, 1 ) ) { return false; }
			if ( !aRead( ioTmp.ieButtonMap, sizeof( ioTmp.ieButtonMap ) ) || !aRead( ioTmp.ieTurboButtonMap, sizeof( ioTmp.ieTurboButtonMap ) ) ||
				!aRead( ioTmp.u16TurboPattern, sizeof( ioTmp.u16TurboPattern ) ) ) { return false; }
			if ( ioTmp.ui8ConsoleType >= LSN_CT_TOTAL ) { ioTmp.ui8ConsoleType = LSN_CT_NES; }
			ioTmp.bUseGlobal = (ui8Flags & 1) != 0;
			ioTmp.bUseFourScore = (ui8Flags & 2) != 0;
			ioTmp.ui8TurboSpeed = uint8_t( ioTmp.TurboSpeed() );
			_ioOptions = ioTmp;
			return true;
		}
		catch ( ... ) { return false; }
	}

	bool CPortableSettings::SaveInput( const std::filesystem::path &_pPath, const LSN_INPUT_OPTIONS &_ioOptions ) {
		try {
			std::vector<uint8_t> vFile;
			auto aWrite = [&]( const void * _pvSrc, size_t _sSize ) {
				const uint8_t * pui8Src = static_cast<const uint8_t *>(_pvSrc);
				vFile.insert( vFile.end(), pui8Src, pui8Src + _sSize );
			};
			const uint32_t ui32Magic = LSN_INPUT_MAGIC, ui32Version = LSN_INPUT_VERSION, ui32EventSize = sizeof( LSN_INPUT_EVENT );
			aWrite( &ui32Magic, sizeof( ui32Magic ) );
			aWrite( &ui32Version, sizeof( ui32Version ) );
			aWrite( &ui32EventSize, sizeof( ui32EventSize ) );
			const uint8_t ui8Flags = uint8_t( (_ioOptions.bUseGlobal ? 1 : 0) | (_ioOptions.bUseFourScore ? 2 : 0) );
			aWrite( &_ioOptions.ui8ConsoleType, 1 );
			aWrite( &_ioOptions.ui8Expansion, 1 );
			aWrite( _ioOptions.ui8Player, sizeof( _ioOptions.ui8Player ) );
			aWrite( &ui8Flags, 1 );
			aWrite( &_ioOptions.ui8TurboSpeed, 1 );
			aWrite( _ioOptions.ieButtonMap, sizeof( _ioOptions.ieButtonMap ) );
			aWrite( _ioOptions.ieTurboButtonMap, sizeof( _ioOptions.ieTurboButtonMap ) );
			aWrite( _ioOptions.u16TurboPattern, sizeof( _ioOptions.u16TurboPattern ) );

			std::error_code ecError;
			std::filesystem::create_directories( _pPath.parent_path(), ecError );
			std::filesystem::path pTmp = _pPath;
			pTmp += ".tmp";
			{
				std::ofstream ofFile( pTmp, std::ios::binary | std::ios::trunc );
				if ( !ofFile ) { return false; }
				ofFile.write( reinterpret_cast<const char *>(vFile.data()), std::streamsize( vFile.size() ) );
				if ( !ofFile ) { return false; }
			}
			std::filesystem::rename( pTmp, _pPath, ecError );
			return !ecError;
		}
		catch ( ... ) { return false; }
	}

}	// namespace lsn
