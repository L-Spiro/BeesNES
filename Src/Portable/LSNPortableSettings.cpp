/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Settings for the macOS and Linux front ends, stored as JSON (via LSON).
 */

#include "LSNPortableSettings.h"
#include "../Options/LSNVideoSettingsIo.h"
#include "../Utilities/LSNStream.h"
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

		/**
		 * Reads audio options from a JSON object.
		 *
		 * \param _rRead The JSON reader.
		 * \param _pjvAudio The JSON object, or nullptr.
		 * \param _aoAudio Receives the options that are present.
		 */
		void											ReadAudio( const LSN_READER &_rRead, const lson::CJsonContainer::LSON_JSON_VALUE * _pjvAudio, LSN_AUDIO_OPTIONS &_aoAudio ) {
			if ( !_pjvAudio ) { return; }
			uint32_t ui32Format = uint32_t( _aoAudio.afFormat.sfFormat );
			_rRead.Number( _pjvAudio, "Format", ui32Format );
			if ( const LSN_AUDIO_FORMATS * pafFormat = LSN_AUDIO_OPTIONS::FormatByEnum( LSN_SAMPLE_FORMAT( ui32Format ) ) ) {
				_aoAudio.afFormat.sfFormat = pafFormat->sfFormat;
				_aoAudio.afFormat.ui16Channels = uint16_t( pafFormat->ui16Channels );
				_aoAudio.afFormat.ui16BitsPerChannel = pafFormat->ui16BitsPerChannel;
			}
			_rRead.Number( _pjvAudio, "OutputHz", _aoAudio.ui32OutputHz );
			_rRead.Bool( _pjvAudio, "Enabled", _aoAudio.bEnabled );
			_rRead.Bool( _pjvAudio, "Dither", _aoAudio.bDither );
			_rRead.Number( _pjvAudio, "Volume", _aoAudio.fVolume );
			_rRead.Number( _pjvAudio, "BackgroundVolume", _aoAudio.fBgVol );

			const auto * pjvChar = _rRead.Get( _pjvAudio, "Characteristics" );
			LSN_AUDIO_PROFILE & apProf = _aoAudio.apCharacteristics;
			_rRead.Bool( pjvChar, "LpfEnable", apProf.bLpfEnable );
			_rRead.Number( pjvChar, "Lpf", apProf.fLpf );
			_rRead.Number( pjvChar, "Zero", apProf.fZero );
			_rRead.Bool( pjvChar, "Hpf0Enable", apProf.bHpf0Enable );
			_rRead.Number( pjvChar, "Hpf0", apProf.fHpf0 );
			_rRead.Bool( pjvChar, "Hpf1Enable", apProf.bHpf1Enable );
			_rRead.Number( pjvChar, "Hpf1", apProf.fHpf1 );
			_rRead.Bool( pjvChar, "Hpf2Enable", apProf.bHpf2Enable );
			_rRead.Number( pjvChar, "Hpf2", apProf.fHpf2 );
			_rRead.Number( pjvChar, "Volume", apProf.fVolume );
			_rRead.Number( pjvChar, "Pulse1Volume", apProf.fP1Volume );
			_rRead.Number( pjvChar, "Pulse2Volume", apProf.fP2Volume );
			_rRead.Number( pjvChar, "TriangleVolume", apProf.fTVolume );
			_rRead.Number( pjvChar, "NoiseVolume", apProf.fNVolume );
			_rRead.Number( pjvChar, "DmcVolume", apProf.fDmcVolume );
			_rRead.Bool( pjvChar, "Noise", apProf.bNoise );
			_rRead.Bool( pjvChar, "Invert", apProf.bInvert );
			_rRead.Bool( pjvChar, "Rp2A02", apProf.bRp2A02 );
			uint32_t ui32Mode = uint32_t( apProf.fmFilterMode );
			_rRead.Number( pjvChar, "FilterMode", ui32Mode );
			if ( ui32Mode <= uint32_t( LSN_FM_RF_2 ) ) { apProf.fmFilterMode = LSN_FILTERING_MODE( ui32Mode ); }
			if ( _aoAudio.ui32OutputHz < 8000 || _aoAudio.ui32OutputHz > 384000 ) { _aoAudio.ui32OutputHz = LSN_AUDIO_OPTIONS().ui32OutputHz; }
		}

		/**
		 * Writes audio options to a JSON object.
		 *
		 * \param _eAudio The JSON object.
		 * \param _aoAudio The options to write.
		 */
		void											WriteAudio( lson::CJson::LSON_ELEMENT &_eAudio, const LSN_AUDIO_OPTIONS &_aoAudio ) {
			AddNumber( _eAudio, "Format", double( _aoAudio.afFormat.sfFormat ) );
			AddNumber( _eAudio, "OutputHz", _aoAudio.ui32OutputHz );
			AddBool( _eAudio, "Enabled", _aoAudio.bEnabled );
			AddBool( _eAudio, "Dither", _aoAudio.bDither );
			AddNumber( _eAudio, "Volume", _aoAudio.fVolume );
			AddNumber( _eAudio, "BackgroundVolume", _aoAudio.fBgVol );

			const LSN_AUDIO_PROFILE & apProf = _aoAudio.apCharacteristics;
			lson::CJson::LSON_ELEMENT & eChar = AddObject( _eAudio, "Characteristics" );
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
		}

		/**
		 * Converts a wide string to UTF-16.
		 *
		 * \param _wsText The string to convert.
		 * \return Returns the UTF-16 string, or an empty string on failure.
		 */
		std::u16string									WideToU16( const std::wstring &_wsText ) {
			try { return std::filesystem::path( _wsText ).u16string(); }
			catch ( ... ) { return std::u16string(); }
		}

		/**
		 * Converts a UTF-16 string to a wide string.
		 *
		 * \param _u16Text The string to convert.
		 * \return Returns the wide string, or an empty string on failure.
		 */
		std::wstring									U16ToWide( const std::u16string &_u16Text ) {
			try { return std::filesystem::path( _u16Text ).wstring(); }
			catch ( ... ) { return std::wstring(); }
		}

		/**
		 * Reads a JSON string into a wide string, if the value is a string.
		 *
		 * \param _rRead The JSON reader.
		 * \param _pjvVal The JSON value, or nullptr.
		 * \param _wsValue Receives the string.
		 */
		void											ReadWide( const LSN_READER &_rRead, const lson::CJsonContainer::LSON_JSON_VALUE * _pjvVal, std::wstring &_wsValue ) {
			std::u16string u16Tmp;
			if ( _pjvVal && _rRead.String( (*_pjvVal), u16Tmp ) ) { _wsValue = U16ToWide( u16Tmp ); }
		}

		/**
		 * Reads a JSON array of strings (up to 100) into a history list, if the value is an array.
		 *
		 * \param _rRead The JSON reader.
		 * \param _pjvVal The JSON value, or nullptr.
		 * \param _vValue Receives the strings.
		 */
		void											ReadHistory( const LSN_READER &_rRead, const lson::CJsonContainer::LSON_JSON_VALUE * _pjvVal, std::vector<std::wstring> &_vValue ) {
			if ( !_pjvVal || _pjvVal->vtType != lson::CJsonContainer::LSON_VT_ARRAY ) { return; }
			_vValue.clear();
			for ( size_t I = 0; I < _pjvVal->vArray.size() && I < 100; ++I ) {
				std::u16string u16Tmp;
				if ( _rRead.String( _rRead.jJson.GetContainer()->GetValue( _pjvVal->vArray[I] ), u16Tmp ) ) { _vValue.push_back( U16ToWide( u16Tmp ) ); }
			}
		}

		/**
		 * Writes a history list as a JSON array of strings.
		 *
		 * \param _eObj The JSON object to which to add the array.
		 * \param _pcName The name of the array.
		 * \param _vValue The strings to write.
		 */
		void											WriteHistory( lson::CJson::LSON_ELEMENT &_eObj, const char * _pcName, const std::vector<std::wstring> &_vValue ) {
			auto aArray = std::make_unique<lson::CJson::LSON_ELEMENT>();
			lson::CJson::CreateArrayElement( _pcName, (*aArray) );
			for ( const auto & wsThis : _vValue ) { AddString( (*aArray), "", WideToU16( wsThis ) ); }
			_eObj.vObjectMembers.push_back( std::move( aArray ) );
		}

		/**
		 * Reads stream-to-file options from a JSON object, keeping the current values of invalid or missing members.
		 *
		 * \param _rRead The JSON reader.
		 * \param _pjvStream The JSON object, or nullptr.
		 * \param _stfoStream Receives the options.
		 */
		void											ReadStream( const LSN_READER &_rRead, const lson::CJsonContainer::LSON_JSON_VALUE * _pjvStream, CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoStream ) {
			if ( !_pjvStream ) { return; }
			ReadWide( _rRead, _rRead.Get( _pjvStream, "Path" ), _stfoStream.wsPath );
			_rRead.Bool( _pjvStream, "Enabled", _stfoStream.bEnabled );
			_rRead.Bool( _pjvStream, "Dither", _stfoStream.bDither );
			uint32_t ui32Tmp = _stfoStream.fFormat;
			_rRead.Number( _pjvStream, "Format", ui32Tmp );
			_stfoStream.fFormat = (ui32Tmp == CWavFile::LSN_F_PCM) ? CWavFile::LSN_F_PCM : CWavFile::LSN_F_IEEE_FLOAT;
			_rRead.Number( _pjvStream, "Bits", _stfoStream.ui32Bits );
			if ( _stfoStream.ui32Bits != 8 && _stfoStream.ui32Bits != 16 && _stfoStream.ui32Bits != 24 ) { _stfoStream.ui32Bits = 16; }
			ui32Tmp = _stfoStream.scStartCondition;
			_rRead.Number( _pjvStream, "StartCondition", ui32Tmp );
			if ( ui32Tmp <= uint32_t( CWavFile::LSN_SC_ZERO_FOR_DURATION ) ) { _stfoStream.scStartCondition = static_cast<CWavFile::LSN_START_CONDITIONS>(ui32Tmp); }
			_rRead.Number( _pjvStream, "StartParm", _stfoStream.ui64StartParm );
			_rRead.Number( _pjvStream, "StartDuration", _stfoStream.dStartParm );
			ui32Tmp = _stfoStream.seEndCondition;
			_rRead.Number( _pjvStream, "EndCondition", ui32Tmp );
			if ( ui32Tmp <= uint32_t( CWavFile::LSN_EC_DURATION ) ) { _stfoStream.seEndCondition = static_cast<CWavFile::LSN_END_CONDITIONS>(ui32Tmp); }
			_rRead.Number( _pjvStream, "EndParm", _stfoStream.ui64EndParm );
			_rRead.Number( _pjvStream, "EndDuration", _stfoStream.dEndParm );
			_rRead.Number( _pjvStream, "MetaParm", _stfoStream.ui64MetaParm );
			_rRead.Number( _pjvStream, "MetaFormat", _stfoStream.i32MetaFormat );
			_rRead.Bool( _pjvStream, "MetaEnabled", _stfoStream.bMetaEnabled );
		}

		/**
		 * Writes stream-to-file options to a JSON object.
		 *
		 * \param _eStream The JSON object.
		 * \param _stfoStream The options to write.
		 */
		void											WriteStream( lson::CJson::LSON_ELEMENT &_eStream, const CWavFile::LSN_STREAM_TO_FILE_OPTIONS &_stfoStream ) {
			AddString( _eStream, "Path", WideToU16( _stfoStream.wsPath ) );
			AddBool( _eStream, "Enabled", _stfoStream.bEnabled );
			AddBool( _eStream, "Dither", _stfoStream.bDither );
			AddNumber( _eStream, "Format", double( _stfoStream.fFormat ) );
			AddNumber( _eStream, "Bits", double( _stfoStream.ui32Bits ) );
			AddNumber( _eStream, "StartCondition", double( _stfoStream.scStartCondition ) );
			AddNumber( _eStream, "StartParm", double( _stfoStream.ui64StartParm ) );
			AddNumber( _eStream, "StartDuration", _stfoStream.dStartParm );
			AddNumber( _eStream, "EndCondition", double( _stfoStream.seEndCondition ) );
			AddNumber( _eStream, "EndParm", double( _stfoStream.ui64EndParm ) );
			AddNumber( _eStream, "EndDuration", _stfoStream.dEndParm );
			AddNumber( _eStream, "MetaParm", double( _stfoStream.ui64MetaParm ) );
			AddNumber( _eStream, "MetaFormat", double( _stfoStream.i32MetaFormat ) );
			AddBool( _eStream, "MetaEnabled", _stfoStream.bMetaEnabled );
		}

		/**
		 * Reads video-recording options from a JSON object, keeping the current values of invalid or missing members.
		 *
		 * \param _rRead The JSON reader.
		 * \param _pjvRec The JSON object, or nullptr.
		 * \param _veoOptions Receives the options.
		 */
		void											ReadVideoExport( const LSN_READER &_rRead, const lson::CJsonContainer::LSON_JSON_VALUE * _pjvRec, LSN_VIDEO_EXPORT_OPTIONS &_veoOptions ) {
			if ( !_pjvRec ) { return; }
			ReadWide( _rRead, _rRead.Get( _pjvRec, "OutputFolder" ), _veoOptions.wsOutputFolder );
			ReadWide( _rRead, _rRead.Get( _pjvRec, "FfmpegPath" ), _veoOptions.wsFfmpegPath );
			ReadHistory( _rRead, _rRead.Get( _pjvRec, "StartHistory" ), _veoOptions.vStartHistory );
			ReadHistory( _rRead, _rRead.Get( _pjvRec, "EndHistory" ), _veoOptions.vEndHistory );
			_rRead.Number( _pjvRec, "StartFrame", _veoOptions.ui64StartFrame );
			_rRead.Number( _pjvRec, "EndFrame", _veoOptions.ui64EndFrame );
			_rRead.Number( _pjvRec, "EndSeconds", _veoOptions.dEndSeconds );
			if ( !(_veoOptions.dEndSeconds >= 0.0 && _veoOptions.dEndSeconds < 1.0e9) ) { _veoOptions.dEndSeconds = 0.0; }
			// The format is stored by name, so that the order of the formats can change.
			if ( const auto * pjvFormat = _rRead.Get( _pjvRec, "Format" ) ) {
				std::u16string u16Id;
				if ( _rRead.String( (*pjvFormat), u16Id ) ) {
					const LSN_VIDEO_FORMAT vfFormat = CVideoFormat::FromIdStr( ToUtf8( u16Id ).c_str() );
					if ( vfFormat < LSN_VF_TOTAL ) { _veoOptions.vfFormat = vfFormat; }
				}
			}
			uint32_t ui32Tmp = uint32_t( _veoOptions.scStart );
			_rRead.Number( _pjvRec, "StartCondition", ui32Tmp );
			if ( ui32Tmp < uint32_t( LSN_VIDEO_EXPORT_OPTIONS::LSN_VSC_TOTAL ) ) { _veoOptions.scStart = LSN_VIDEO_EXPORT_OPTIONS::LSN_START_CONDITION( ui32Tmp ); }
			ui32Tmp = uint32_t( _veoOptions.ecEnd );
			_rRead.Number( _pjvRec, "EndCondition", ui32Tmp );
			if ( ui32Tmp < uint32_t( LSN_VIDEO_EXPORT_OPTIONS::LSN_VEC_TOTAL ) ) { _veoOptions.ecEnd = LSN_VIDEO_EXPORT_OPTIONS::LSN_END_CONDITION( ui32Tmp ); }
			_rRead.Bool( _pjvRec, "InterpolateFrames", _veoOptions.bInterpolateFrames );

			// The settings of each format are stored by the format's name too.
			const auto * pjvFormats = _rRead.Get( _pjvRec, "Formats" );
			for ( uint16_t I = 0; I < LSN_VF_TOTAL && pjvFormats; ++I ) {
				const auto * pjvThis = _rRead.Get( pjvFormats, CVideoFormat::IdStr( LSN_VIDEO_FORMAT( I ) ) );
				if ( !pjvThis ) { continue; }
				LSN_VIDEO_EXPORT_OPTIONS::LSN_FORMAT_OPTIONS & foThis = _veoOptions.foFormat[I];
				_rRead.Number( pjvThis, "FrameRateNum", foThis.ui32FrameRateNum );
				_rRead.Number( pjvThis, "FrameRateDen", foThis.ui32FrameRateDen );
				_rRead.Number( pjvThis, "Quality", foThis.i32Quality );
				_rRead.Number( pjvThis, "AltQuality", foThis.i32AltQuality );
				_rRead.Number( pjvThis, "Preset", foThis.ui32Preset );
				_rRead.Number( pjvThis, "AudioBitrate", foThis.ui32AudioBitrate );
				ui32Tmp = uint32_t( foThis.vpfPixelFormat );
				_rRead.Number( pjvThis, "PixelFormat", ui32Tmp );
				if ( ui32Tmp < uint32_t( LSN_VPF_TOTAL ) ) { foThis.vpfPixelFormat = LSN_VIDEO_PIXEL_FORMAT( ui32Tmp ); }
				ui32Tmp = uint32_t( foThis.vacAudioCodec );
				_rRead.Number( pjvThis, "AudioCodec", ui32Tmp );
				if ( ui32Tmp < uint32_t( LSN_VAC_TOTAL ) ) { foThis.vacAudioCodec = LSN_VIDEO_AUDIO_CODEC( ui32Tmp ); }
				_rRead.Bool( pjvThis, "UseAltQuality", foThis.bUseAltQuality );
				_rRead.Bool( pjvThis, "Lossless", foThis.bLossless );
				foThis.Validate( LSN_VIDEO_FORMAT( I ) );
			}
		}

		/**
		 * Writes video-recording options to a JSON object.
		 *
		 * \param _eRec The JSON object.
		 * \param _veoOptions The options to write.
		 */
		void											WriteVideoExport( lson::CJson::LSON_ELEMENT &_eRec, const LSN_VIDEO_EXPORT_OPTIONS &_veoOptions ) {
			AddString( _eRec, "OutputFolder", WideToU16( _veoOptions.wsOutputFolder ) );
			AddString( _eRec, "FfmpegPath", WideToU16( _veoOptions.wsFfmpegPath ) );
			WriteHistory( _eRec, "StartHistory", _veoOptions.vStartHistory );
			WriteHistory( _eRec, "EndHistory", _veoOptions.vEndHistory );
			AddNumber( _eRec, "StartFrame", double( _veoOptions.ui64StartFrame ) );
			AddNumber( _eRec, "EndFrame", double( _veoOptions.ui64EndFrame ) );
			AddNumber( _eRec, "EndSeconds", _veoOptions.dEndSeconds );
			AddString( _eRec, "Format", ToUtf16( CVideoFormat::IdStr( _veoOptions.vfFormat ) ) );
			AddNumber( _eRec, "StartCondition", double( _veoOptions.scStart ) );
			AddNumber( _eRec, "EndCondition", double( _veoOptions.ecEnd ) );
			AddBool( _eRec, "InterpolateFrames", _veoOptions.bInterpolateFrames );
			lson::CJson::LSON_ELEMENT & eFormats = AddObject( _eRec, "Formats" );
			for ( uint16_t I = 0; I < LSN_VF_TOTAL; ++I ) {
				const LSN_VIDEO_EXPORT_OPTIONS::LSN_FORMAT_OPTIONS & foThis = _veoOptions.foFormat[I];
				lson::CJson::LSON_ELEMENT & eThis = AddObject( eFormats, CVideoFormat::IdStr( LSN_VIDEO_FORMAT( I ) ) );
				AddNumber( eThis, "FrameRateNum", double( foThis.ui32FrameRateNum ) );
				AddNumber( eThis, "FrameRateDen", double( foThis.ui32FrameRateDen ) );
				AddNumber( eThis, "Quality", double( foThis.i32Quality ) );
				AddNumber( eThis, "AltQuality", double( foThis.i32AltQuality ) );
				AddNumber( eThis, "Preset", double( foThis.ui32Preset ) );
				AddNumber( eThis, "AudioBitrate", double( foThis.ui32AudioBitrate ) );
				AddNumber( eThis, "PixelFormat", double( foThis.vpfPixelFormat ) );
				AddNumber( eThis, "AudioCodec", double( foThis.vacAudioCodec ) );
				AddBool( eThis, "UseAltQuality", foThis.bUseAltQuality );
				AddBool( eThis, "Lossless", foThis.bLossless );
			}
		}

		/**
		 * Writes a JSON document to a file through a temporary file, creating its folder if needed.
		 *
		 * \param _pPath The path of the file.
		 * \param _eRoot The root element of the document.
		 * \return Returns true if the file was written.
		 */
		bool											WriteJson( const std::filesystem::path &_pPath, const lson::CJson::LSON_ELEMENT &_eRoot ) {
			std::vector<uint8_t> vBuffer;
			if ( !lson::CJson::WriteElement( _eRoot, vBuffer, 0 ) ) { return false; }
			std::error_code ecError;
			std::filesystem::create_directories( _pPath.parent_path(), ecError );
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

	}	// namespace

	// == Functions.
	/**
	 * Loads settings from a JSON file.  Missing values keep their defaults.
	 *
	 * \param _pPath The file to load.
	 * \return Returns true if the file was loaded and parsed.
	 */
	bool CPortableSettings::Load( const std::filesystem::path &_pPath ) {
		LoadVideo( VideoPath( _pPath ), poPalettes, vfoFilters, &hdoHost );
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

			ReadAudio( rRead, rRead.Get( pjvRoot, "Audio" ), aoAudio );
			const auto * pjvRec = rRead.Get( pjvRoot, "Recording" );
			ReadStream( rRead, rRead.Get( pjvRec, "Raw" ), stfRaw );
			ReadStream( rRead, rRead.Get( pjvRec, "Out" ), stfOut );
			ReadWide( rRead, rRead.Get( pjvRec, "RawFolder" ), wsRawFolder );
			ReadWide( rRead, rRead.Get( pjvRec, "OutFolder" ), wsOutFolder );
			ReadHistory( rRead, rRead.Get( pjvRec, "RawStart" ), vRawStart );
			ReadHistory( rRead, rRead.Get( pjvRec, "RawEnd" ), vRawEnd );
			ReadHistory( rRead, rRead.Get( pjvRec, "OutStart" ), vOutStart );
			ReadHistory( rRead, rRead.Get( pjvRec, "OutEnd" ), vOutEnd );
			const auto * pjvPatch = rRead.Get( pjvRoot, "Patch" );
			ReadWide( rRead, rRead.Get( pjvPatch, "RomFolder" ), wsPatchRomFolder );
			ReadWide( rRead, rRead.Get( pjvPatch, "PatchFolder" ), wsPatchFolder );
			ReadWide( rRead, rRead.Get( pjvPatch, "OutFolder" ), wsPatchOutFolder );
			ReadVideoExport( rRead, rRead.Get( pjvRoot, "VideoRecording" ), veoVideoExport );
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

			WriteAudio( AddObject( eRoot, "Audio" ), aoAudio );
			lson::CJson::LSON_ELEMENT & eRec = AddObject( eRoot, "Recording" );
			WriteStream( AddObject( eRec, "Raw" ), stfRaw );
			WriteStream( AddObject( eRec, "Out" ), stfOut );
			AddString( eRec, "RawFolder", WideToU16( wsRawFolder ) );
			AddString( eRec, "OutFolder", WideToU16( wsOutFolder ) );
			WriteHistory( eRec, "RawStart", vRawStart );
			WriteHistory( eRec, "RawEnd", vRawEnd );
			WriteHistory( eRec, "OutStart", vOutStart );
			WriteHistory( eRec, "OutEnd", vOutEnd );
			lson::CJson::LSON_ELEMENT & ePatch = AddObject( eRoot, "Patch" );
			AddString( ePatch, "RomFolder", WideToU16( wsPatchRomFolder ) );
			AddString( ePatch, "PatchFolder", WideToU16( wsPatchFolder ) );
			AddString( ePatch, "OutFolder", WideToU16( wsPatchOutFolder ) );
			WriteVideoExport( AddObject( eRoot, "VideoRecording" ), veoVideoExport );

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
			const bool bVideo = SaveVideo( VideoPath( _pPath ), poPalettes, vfoFilters, &hdoHost );
			return !ecError && bVideo;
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

	/**
	 * Loads input options from a binary file.
	 *
	 * \param _pPath The path of the file.
	 * \param _ioOptions Receives the options.
	 * \return Returns true if the file was read.
	 */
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

	/**
	 * Saves input options to a binary file.
	 *
	 * \param _pPath The path of the file.
	 * \param _ioOptions The options to save.
	 * \return Returns true if the file was written.
	 */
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

namespace lsn {

	/**
	 * Loads audio options from a JSON file.
	 *
	 * \param _pPath The path of the file.
	 * \param _aoOptions Receives the options.
	 * \return Returns true if the file was read.
	 */
	bool CPortableSettings::LoadAudio( const std::filesystem::path &_pPath, LSN_AUDIO_OPTIONS &_aoOptions ) {
		try {
			std::vector<char> vText;
			{
				std::ifstream ifFile( _pPath, std::ios::binary );
				if ( !ifFile ) { return false; }
				vText.assign( std::istreambuf_iterator<char>( ifFile ), std::istreambuf_iterator<char>() );
			}
			vText.push_back( '\0' );
			vText.push_back( '\0' );
			lson::CJson jJson;
			if ( !jJson.SetJson( vText.data() ) || !jJson.GetContainer() ) { return false; }
			LSN_READER rRead = { jJson };
			const auto * pjvRoot = &jJson.GetContainer()->GetValue( jJson.GetContainer()->GetRoot() );
			rRead.Bool( pjvRoot, "UseGlobal", _aoOptions.bUseGlobal );
			ReadAudio( rRead, rRead.Get( pjvRoot, "Audio" ), _aoOptions );
			if ( _aoOptions.ui32OutputHz < 8000 || _aoOptions.ui32OutputHz > 384000 ) { _aoOptions.ui32OutputHz = LSN_AUDIO_OPTIONS().ui32OutputHz; }
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Saves audio options to a JSON file.
	 *
	 * \param _pPath The path of the file.
	 * \param _aoOptions The options to save.
	 * \return Returns true if the file was written.
	 */
	bool CPortableSettings::SaveAudio( const std::filesystem::path &_pPath, const LSN_AUDIO_OPTIONS &_aoOptions ) {
		try {
			lson::CJson::LSON_ELEMENT eRoot;
			lson::CJson::CreateObjectElement( "", eRoot );
			AddNumber( eRoot, "Version", LSN_PORTABLE_SETTINGS_VERSION );
			AddBool( eRoot, "UseGlobal", _aoOptions.bUseGlobal );
			WriteAudio( AddObject( eRoot, "Audio" ), _aoOptions );
			return WriteJson( _pPath, eRoot );
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Copies the settings that the emulator uses into its options.
	 *
	 * \param _oOptions The options to fill.
	 */
	void CPortableSettings::ToOptions( LSN_OPTIONS &_oOptions ) const {
		_oOptions.aoGlobalAudioOptions = aoAudio;
		_oOptions.stfStreamOptionsRaw = stfRaw;
		_oOptions.stfStreamOptionsOutCapture = stfOut;
		_oOptions.wsRawAudioPath = wsRawFolder;
		_oOptions.wsOutAudioPath = wsOutFolder;
		_oOptions.vRawStartHistory = vRawStart;
		_oOptions.vRawEndHistory = vRawEnd;
		_oOptions.vOutStartHistory = vOutStart;
		_oOptions.vOutEndHistory = vOutEnd;
		_oOptions.wsInRomInitPath = wsPatchRomFolder;
		_oOptions.wsPatchInitPath = wsPatchFolder;
		_oOptions.wsPatchOutFolder = wsPatchOutFolder;
		for ( size_t I = 0; I < LSN_PM_CONSOLE_TOTAL; ++I ) { _oOptions.poGlobalPalettes[I] = poPalettes[I]; }
		_oOptions.vfoGlobalFilters = vfoFilters;
		_oOptions.hdoHostDisplay = hdoHost;
		_oOptions.veoVideoExport = veoVideoExport;
	}

	/**
	 * Copies the settings that the emulator uses from its options.
	 *
	 * \param _oOptions The options from which to copy.
	 */
	void CPortableSettings::FromOptions( const LSN_OPTIONS &_oOptions ) {
		aoAudio = _oOptions.aoGlobalAudioOptions;
		stfRaw = _oOptions.stfStreamOptionsRaw;
		stfOut = _oOptions.stfStreamOptionsOutCapture;
		wsRawFolder = _oOptions.wsRawAudioPath;
		wsOutFolder = _oOptions.wsOutAudioPath;
		vRawStart = _oOptions.vRawStartHistory;
		vRawEnd = _oOptions.vRawEndHistory;
		vOutStart = _oOptions.vOutStartHistory;
		vOutEnd = _oOptions.vOutEndHistory;
		wsPatchRomFolder = _oOptions.wsInRomInitPath;
		wsPatchFolder = _oOptions.wsPatchInitPath;
		wsPatchOutFolder = _oOptions.wsPatchOutFolder;
		for ( size_t I = 0; I < LSN_PM_CONSOLE_TOTAL; ++I ) { poPalettes[I] = _oOptions.poGlobalPalettes[I]; }
		vfoFilters = _oOptions.vfoGlobalFilters;
		hdoHost = _oOptions.hdoHostDisplay;
		veoVideoExport = _oOptions.veoVideoExport;
	}

	/**
	 * Gets the path of the video settings file that goes with a settings file.
	 *
	 * \param _pSettings The path of the settings file.
	 * \return Returns the path of the video settings file.
	 */
	std::filesystem::path CPortableSettings::VideoPath( const std::filesystem::path &_pSettings ) {
		std::filesystem::path pRet = _pSettings;
		pRet.replace_extension( ".bnvideo" );
		return pRet;
	}

	/**
	 * Loads video options (palettes, filters, and optionally the host display) from a JSON file.
	 *
	 * \param _pPath The path of the file.
	 * \param _ppoPalettes Receives the palette options, one per region.
	 * \param _vfoFilters Receives the filter options.
	 * \param _phdoHost Receives the host display options, or nullptr for per-game files, which have none.
	 * \return Returns true if the file was read.
	 */
	bool CPortableSettings::LoadVideo( const std::filesystem::path &_pPath, LSN_PALETTE_OPTIONS * _ppoPalettes, LSN_VIDEO_FILTER_OPTIONS &_vfoFilters, LSN_HOST_DISPLAY_OPTIONS * _phdoHost ) {
		try {
			std::vector<uint8_t> vFile;
			{
				std::ifstream ifFile( _pPath, std::ios::binary );
				if ( !ifFile ) { return false; }
				vFile.assign( std::istreambuf_iterator<char>( ifFile ), std::istreambuf_iterator<char>() );
			}
			CStream sStream( vFile );
			uint32_t ui32Magic = 0, ui32Version = 0;
			if ( !sStream.ReadUi32( ui32Magic ) || ui32Magic != LSN_VIDEO_MAGIC ) { return false; }
			if ( !sStream.ReadUi32( ui32Version ) || ui32Version > LSN_BEESNES_SETTINGS_VERSION ) { return false; }
			std::unique_ptr<LSN_PALETTE_OPTIONS[]> ppoTmp = std::make_unique<LSN_PALETTE_OPTIONS[]>( LSN_PM_CONSOLE_TOTAL );
			if ( !CVideoSettingsIo::LoadRegionPaletteSettings( ui32Version, sStream, ppoTmp.get(), nullptr ) ) { return false; }
			std::unique_ptr<LSN_VIDEO_FILTER_OPTIONS> pvfoTmp = std::make_unique<LSN_VIDEO_FILTER_OPTIONS>( _vfoFilters );
			if ( !CVideoSettingsIo::LoadVideoFilterSettings( ui32Version, sStream, (*pvfoTmp) ) ) { return false; }
			LSN_HOST_DISPLAY_OPTIONS hdoTmp = _phdoHost ? (*_phdoHost) : LSN_HOST_DISPLAY_OPTIONS();
			if ( _phdoHost && !CVideoSettingsIo::LoadHostDisplaySettings( ui32Version, sStream, hdoTmp ) ) { return false; }
			for ( size_t I = 0; I < LSN_PM_CONSOLE_TOTAL; ++I ) { _ppoPalettes[I] = ppoTmp[I]; }
			_vfoFilters = (*pvfoTmp);
			if ( _phdoHost ) { (*_phdoHost) = hdoTmp; }
			return true;
		}
		catch ( ... ) { return false; }
	}

	/**
	 * Saves video options (palettes, filters, and optionally the host display) to a JSON file.
	 *
	 * \param _pPath The path of the file.
	 * \param _ppoPalettes The palette options, one per region.
	 * \param _vfoFilters The filter options.
	 * \param _phdoHost The host display options, or nullptr for per-game files, which have none.
	 * \return Returns true if the file was written.
	 */
	bool CPortableSettings::SaveVideo( const std::filesystem::path &_pPath, const LSN_PALETTE_OPTIONS * _ppoPalettes, const LSN_VIDEO_FILTER_OPTIONS &_vfoFilters, const LSN_HOST_DISPLAY_OPTIONS * _phdoHost ) {
		try {
			std::vector<uint8_t> vFile;
			CStream sStream( vFile );
			if ( !sStream.WriteUi32( LSN_VIDEO_MAGIC ) || !sStream.WriteUi32( LSN_BEESNES_SETTINGS_VERSION ) ) { return false; }
			for ( size_t I = 0; I < LSN_PM_CONSOLE_TOTAL; ++I ) {
				if ( !CVideoSettingsIo::SavePaletteSettings( sStream, _ppoPalettes[I] ) ) { return false; }
			}
			if ( !CVideoSettingsIo::SaveVideoFilterSettings( sStream, _vfoFilters ) ) { return false; }
			if ( _phdoHost && !CVideoSettingsIo::SaveHostDisplaySettings( sStream, (*_phdoHost) ) ) { return false; }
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

}
