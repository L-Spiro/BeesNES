/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: An input-playback file (a "movie" of controller input, such as a TAS):  FCEUX (.fm2), FCE Ultra (.fcm), BizHawk (.bk2), and
 *	Mesen (.mmo).
 */

#include "LSNInputMovie.h"
#include "../File/LSNStdFile.h"
#include "../File/LSNZipFile.h"
#include "../Input/LSNInputPoller.h"
#include "../Localization/LSNLocalization.h"
#include "../Utilities/LSNUtilities.h"

#include <cctype>
#include <cmath>
#include <format>
#include <random>


namespace lsn {

	// == Functions.
	/**
	 * Loads a movie file.
	 *
	 * \param _u16Path The path of the file.
	 * \return Returns LSN_E_NONE if the file was loaded.
	 */
	CInputMovie::LSN_ERRORS CInputMovie::LoadFromFile( const std::u16string &_u16Path ) {
		Clear();
		try {
			std::vector<uint8_t> vData;
			CStdFile sfFile;
			if ( !sfFile.Open( _u16Path.c_str() ) || !sfFile.LoadToMemory( vData ) ) { return LSN_E_OPEN; }
			return LoadFromMemory( vData );
		}
		catch ( ... ) {
			Clear();
			return LSN_E_OUT_OF_MEMORY;
		}
	}

	/**
	 * Loads a movie from memory.  The format is decided by the contents (a ZIP file is BK2 or MMO by the files it holds).
	 *
	 * \param _vData The contents of the file.
	 * \return Returns LSN_E_NONE if the file was loaded.
	 */
	CInputMovie::LSN_ERRORS CInputMovie::LoadFromMemory( const std::vector<uint8_t> &_vData ) {
		Clear();
		LSN_ERRORS eRet = LSN_E_UNKNOWN_FORMAT;
		try {
			if ( _vData.size() >= 4 && _vData[0] == 'P' && _vData[1] == 'K' ) {
				CZipFile zfZip;
				if ( !zfZip.OpenMemory( _vData.data(), _vData.size() ) ) { return LSN_E_BAD_FILE; }
				std::vector<std::u16string> vFiles;
				if ( !zfZip.GatherArchiveFiles( vFiles ) ) { return LSN_E_BAD_FILE; }
				auto aFind = [&]( const char16_t * _pcName ) -> const std::u16string * {
					const std::u16string u16Name = CUtilities::ToLower( std::u16string( _pcName ) );
					for ( const auto & u16This : vFiles ) {
						if ( CUtilities::ToLower( u16This ) == u16Name ) { return &u16This; }
					}
					return nullptr;
				};
				auto aExtract = [&]( const std::u16string * _pu16Name, std::string &_sText ) {
					_sText.clear();
					if ( !_pu16Name ) { return false; }
					std::vector<uint8_t> vFile;
					if ( !zfZip.ExtractToMemory( (*_pu16Name), vFile ) ) { return false; }
					_sText.assign( vFile.begin(), vFile.end() );
					return true;
				};
				std::string sA, sB, sC;
				if ( aFind( u"Input Log.txt" ) ) {
					if ( aFind( u"Core.bin" ) ) { return LSN_E_SAVESTATE; }
					if ( !aExtract( aFind( u"Header.txt" ), sA ) || !aExtract( aFind( u"Input Log.txt" ), sB ) ) { return LSN_E_BAD_FILE; }
					aExtract( aFind( u"SyncSettings.json" ), sC );
					eRet = LoadBk2( sA, sB, sC );
				}
				else if ( aFind( u"Input.txt" ) ) {
					if ( aFind( u"SaveState.mss" ) ) { return LSN_E_SAVESTATE; }
					if ( !aExtract( aFind( u"GameSettings.txt" ), sA ) || !aExtract( aFind( u"Input.txt" ), sB ) ) { return LSN_E_BAD_FILE; }
					eRet = LoadMmo( sA, sB );
				}
			}
			else if ( _vData.size() >= 4 && _vData[0] == 'F' && _vData[1] == 'C' && _vData[2] == 'M' && _vData[3] == 0x1A ) {
				eRet = LoadFcm( _vData );
			}
			else {
				std::string sText( _vData.begin(), _vData.end() );
				if ( sText.find( "\nversion " ) != std::string::npos || sText.rfind( "version ", 0 ) == 0 ) {
					eRet = LoadFm2( sText );
				}
			}
		}
		catch ( ... ) {
			eRet = LSN_E_OUT_OF_MEMORY;
		}
		if ( eRet == LSN_E_NONE && !m_vFrames.size() ) { eRet = LSN_E_NO_FRAMES; }
		if ( eRet != LSN_E_NONE ) { Clear(); }
		return eRet;
	}

	/**
	 * Gets the name of a format.
	 *
	 * \param _fFormat The format.
	 * \return Returns the UTF-8 name of the format.
	 */
	const char * CInputMovie::FormatName( LSN_FORMAT _fFormat ) {
		switch ( _fFormat ) {
			case LSN_F_FM2 : { return "FCEUX (.fm2)"; }
			case LSN_F_BK2 : { return "BizHawk (.bk2)"; }
			case LSN_F_MMO : { return "Mesen (.mmo)"; }
			case LSN_F_FCM : { return "FCE Ultra (.fcm)"; }
			default : { return ""; }
		}
	}

	/**
	 * Parses a custom RAM pattern:  hexadecimal bytes separated by spaces or commas (an optional "$" or "0x" may precede each).
	 *
	 * \param _sText The text to parse.
	 * \param _vPattern Receives the bytes.
	 * \return Returns true if the text holds 1 to 2048 bytes and nothing else.
	 */
	bool CInputMovie::ParseRamPattern( const std::string &_sText, std::vector<uint8_t> &_vPattern ) {
		_vPattern.clear();
		size_t sPos = 0;
		while ( sPos < _sText.size() ) {
			char cThis = _sText[sPos];
			if ( cThis == ' ' || cThis == ',' || cThis == '\t' ) {
				++sPos;
				continue;
			}
			if ( cThis == '$' ) { ++sPos; }
			else if ( cThis == '0' && sPos + 1 < _sText.size() && (_sText[sPos + 1] == 'x' || _sText[sPos + 1] == 'X') ) { sPos += 2; }
			uint32_t ui32Val = 0;
			size_t sDigits = 0;
			while ( sPos < _sText.size() && std::isxdigit( uint8_t( _sText[sPos] ) ) ) {
				const char cDigit = char( std::tolower( uint8_t( _sText[sPos] ) ) );
				ui32Val = (ui32Val << 4) | uint32_t( (cDigit <= '9') ? (cDigit - '0') : (cDigit - 'a' + 10) );
				++sDigits;
				++sPos;
			}
			if ( sDigits == 0 || sDigits > 2 ) {
				_vPattern.clear();
				return false;
			}
			_vPattern.push_back( uint8_t( ui32Val ) );
			if ( _vPattern.size() > 2048 ) {
				_vPattern.clear();
				return false;
			}
		}
		return _vPattern.size() != 0;
	}

	/**
	 * Fills RAM with a pattern.  LSN_RP_EMULATOR leaves the RAM unchanged.
	 *
	 * \param _pui8Ram The RAM to fill.
	 * \param _sSize The size of the RAM.
	 * \param _rpPattern The pattern.
	 * \param _vCustom The bytes of LSN_RP_CUSTOM.
	 */
	void CInputMovie::FillRam( uint8_t * _pui8Ram, size_t _sSize, LSN_RAM_PATTERN _rpPattern, const std::vector<uint8_t> &_vCustom ) {
		switch ( _rpPattern ) {
			case LSN_RP_FCEUX : {
				for ( size_t I = 0; I < _sSize; ++I ) { _pui8Ram[I] = (I & 4) ? 0xFF : 0x00; }
				break;
			}
			case LSN_RP_FCEUX_INVERTED : {
				for ( size_t I = 0; I < _sSize; ++I ) { _pui8Ram[I] = (I & 4) ? 0x00 : 0xFF; }
				break;
			}
			case LSN_RP_ZEROS : {
				for ( size_t I = 0; I < _sSize; ++I ) { _pui8Ram[I] = 0x00; }
				break;
			}
			case LSN_RP_ONES : {
				for ( size_t I = 0; I < _sSize; ++I ) { _pui8Ram[I] = 0xFF; }
				break;
			}
			case LSN_RP_RANDOM : {
				std::random_device rdDev;
				std::mt19937 mGen( rdDev() );
				std::uniform_int_distribution<uint32_t> uidDist( 0, 255 );
				for ( size_t I = 0; I < _sSize; ++I ) { _pui8Ram[I] = uint8_t( uidDist( mGen ) ); }
				break;
			}
			case LSN_RP_CUSTOM : {
				if ( !_vCustom.size() ) { break; }
				for ( size_t I = 0; I < _sSize; ++I ) { _pui8Ram[I] = _vCustom[I % _vCustom.size()]; }
				break;
			}
			default : { break; }
		}
	}

	/**
	 * Describes the movie for the Play Input Movie dialogs:  its format, length, ROM, author, emulator, rerecords, region, and any
	 *	resets or power cycles, one per line (separated by '\n').
	 *
	 * \return Returns the UTF-8 description.
	 */
	std::string CInputMovie::InfoText() const {
		try {
			const double dFps = m_bPal ? (1662607.03125 / (341.0 * 312.0 / 3.2)) : (1789772.7272727272 / (341.0 * 262.0 - 0.5) * 3.0);
			std::string sRet = std::string( LSN_STR( LSN_IM_INFO_FORMAT ) ) + " " + FormatName( m_fFormat ) + "\n";
			sRet += std::string( LSN_STR( LSN_IM_INFO_LENGTH ) ) + " " + std::format( LSN_STR( LSN_IM_INFO_FRAMES ),
				m_vFrames.size(), TimeString( double( m_vFrames.size() ) / dFps ) ) + "\n";
			if ( m_sRomName.size() ) { sRet += std::string( LSN_STR( LSN_IM_INFO_ROM ) ) + " " + m_sRomName + "\n"; }
			if ( m_sAuthor.size() ) { sRet += std::string( LSN_STR( LSN_IM_INFO_AUTHOR ) ) + " " + m_sAuthor + "\n"; }
			if ( m_sEmulator.size() ) { sRet += std::string( LSN_STR( LSN_IM_INFO_EMULATOR ) ) + " " + m_sEmulator + "\n"; }
			sRet += std::string( LSN_STR( LSN_IM_INFO_RERECORDS ) ) + " " + std::to_string( m_ui64Rerecords ) + "\n";
			sRet += std::string( LSN_STR( LSN_IM_INFO_REGION ) ) + (m_bPal ? " PAL" : " NTSC");
			size_t sResets = 0, sPowers = 0;
			for ( const auto & fFrame : m_vFrames ) {
				if ( fFrame.ui8Commands & LSN_C_RESET ) { ++sResets; }
				if ( fFrame.ui8Commands & LSN_C_POWER ) { ++sPowers; }
			}
			if ( sResets || sPowers ) {
				sRet += "\n" + std::string( LSN_STR( LSN_IM_INFO_RESETS ) ) + " " + std::to_string( sResets ) + "/" + std::to_string( sPowers );
			}
			return sRet;
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Formats a length of time as [H:]MM:SS.ss.
	 *
	 * \param _dSeconds The length in seconds.
	 * \return Returns the formatted time.
	 */
	std::string CInputMovie::TimeString( double _dSeconds ) {
		uint64_t ui64Hundredths = uint64_t( std::round( std::max( _dSeconds, 0.0 ) * 100.0 ) );
		const uint64_t ui64Hours = ui64Hundredths / 360000;
		const uint64_t ui64Minutes = (ui64Hundredths / 6000) % 60;
		const double dSeconds = double( ui64Hundredths % 6000 ) / 100.0;
		if ( ui64Hours ) { return std::format( "{}:{:02}:{:05.2f}", ui64Hours, ui64Minutes, dSeconds ); }
		return std::format( "{:02}:{:05.2f}", ui64Minutes, dSeconds );
	}

	/**
	 * Clears the movie.
	 */
	void CInputMovie::Clear() {
		m_vFrames.clear();
		m_vRamPattern.clear();
		m_sRomName.clear();
		m_sAuthor.clear();
		m_sEmulator.clear();
		m_ui64Rerecords = 0;
		m_fFormat = LSN_F_UNKNOWN;
		m_rpRamPattern = LSN_RP_FCEUX;
		m_bPal = false;
		m_bRowPerLatch = false;
		m_poaAlignment = LSN_POA_DEFAULT;
	}

	/**
	 * Loads an FCEUX movie.
	 *
	 * \param _sText The contents of the file.
	 * \return Returns LSN_E_NONE if the movie was loaded.
	 */
	CInputMovie::LSN_ERRORS CInputMovie::LoadFm2( const std::string &_sText ) {
		static const uint8_t ui8Bits[8] = { LSN_IB_RIGHT, LSN_IB_LEFT, LSN_IB_DOWN, LSN_IB_UP, LSN_IB_START, LSN_IB_SELECT, LSN_IB_B, LSN_IB_A };
		uint32_t ui32Ports[2] = { 1, 1 };
		bool bVersion = false;
		const std::vector<std::string> vLines = Lines( _sText );
		for ( const auto & sLine : vLines ) {
			if ( !sLine.size() ) { continue; }
			if ( sLine[0] == '|' ) {
				const std::vector<std::string> vParts = Split( sLine, '|' );
				if ( vParts.size() < 4 ) { return LSN_E_BAD_FILE; }
				LSN_FRAME fFrame;
				const uint32_t ui32Cmd = uint32_t( std::strtoul( vParts[1].c_str(), nullptr, 10 ) );
				if ( ui32Cmd & 1 ) { fFrame.ui8Commands |= LSN_C_RESET; }
				if ( ui32Cmd & 2 ) { fFrame.ui8Commands |= LSN_C_POWER; }
				if ( ui32Cmd & (4 | 8) ) { return LSN_E_FDS; }
				for ( size_t P = 0; P < 2; ++P ) {
					if ( ui32Ports[P] != 1 ) { continue; }
					const std::string & sPad = vParts[2 + P];
					for ( size_t B = 0; B < 8 && B < sPad.size(); ++B ) {
						if ( sPad[B] != '.' && sPad[B] != ' ' ) { fFrame.ui8Ports[P] |= ui8Bits[B]; }
					}
				}
				m_vFrames.push_back( fFrame );
				continue;
			}
			std::string sKey, sValue;
			if ( !KeyValue( sLine, sKey, sValue ) ) { continue; }
			if ( sKey == "version" ) { bVersion = true; }
			else if ( sKey == "emuVersion" ) {
				m_sEmulator = FceuVersion( uint32_t( std::strtoul( sValue.c_str(), nullptr, 10 ) ) );
			}
			else if ( sKey == "rerecordCount" ) { m_ui64Rerecords = std::strtoull( sValue.c_str(), nullptr, 10 ); }
			else if ( sKey == "palFlag" ) { m_bPal = sValue == "1"; }
			else if ( sKey == "romFilename" ) { m_sRomName = sValue; }
			else if ( sKey == "comment" ) {
				if ( sValue.rfind( "author ", 0 ) == 0 ) { m_sAuthor = sValue.substr( 7 ); }
			}
			else if ( sKey == "fourscore" ) {
				if ( sValue == "1" ) { return LSN_E_DEVICE; }
			}
			else if ( sKey == "port0" || sKey == "port1" ) {
				const uint32_t ui32Type = uint32_t( std::strtoul( sValue.c_str(), nullptr, 10 ) );
				if ( ui32Type > 1 ) { return LSN_E_DEVICE; }
				ui32Ports[(sKey == "port0") ? 0 : 1] = ui32Type;
			}
			else if ( sKey == "port2" ) {
				if ( std::strtoul( sValue.c_str(), nullptr, 10 ) != 0 ) { return LSN_E_DEVICE; }
			}
			else if ( sKey == "binary" ) {
				if ( sValue == "1" ) { return LSN_E_BINARY; }
			}
			else if ( sKey == "FDS" ) {
				if ( sValue == "1" ) { return LSN_E_FDS; }
			}
			else if ( sKey == "savestate" ) {
				if ( sValue.size() ) { return LSN_E_SAVESTATE; }
			}
			else if ( sKey == "RAMInitOption" ) {
				switch ( std::strtoul( sValue.c_str(), nullptr, 10 ) ) {
					case 1 : {
						m_rpRamPattern = LSN_RP_ONES;
						break;
					}
					case 2 : {
						m_rpRamPattern = LSN_RP_ZEROS;
						break;
					}
					case 3 : {
						m_rpRamPattern = LSN_RP_RANDOM;
						break;
					}
					default : {
						m_rpRamPattern = LSN_RP_FCEUX;
						break;
					}
				}
			}
		}
		if ( !bVersion ) { return LSN_E_UNKNOWN_FORMAT; }
		if ( !m_sEmulator.size() ) { m_sEmulator = "FCEUX"; }
		m_fFormat = LSN_F_FM2;
		return LSN_E_NONE;
	}

	/**
	 * Loads an FCE Ultra movie (FCM version 2).  The input is stored as a stream of button toggles, each with the number of frames since
	 *	the previous one.
	 *
	 * \param _vData The contents of the file.
	 * \return Returns LSN_E_NONE if the movie was loaded.
	 */
	CInputMovie::LSN_ERRORS CInputMovie::LoadFcm( const std::vector<uint8_t> &_vData ) {
		static const uint8_t ui8Bits[8] = { LSN_IB_A, LSN_IB_B, LSN_IB_SELECT, LSN_IB_START, LSN_IB_UP, LSN_IB_DOWN, LSN_IB_LEFT, LSN_IB_RIGHT };
		auto aRead32 = [&]( size_t _sOffset ) -> uint32_t {
			return uint32_t( _vData[_sOffset] ) | (uint32_t( _vData[_sOffset + 1] ) << 8) | (uint32_t( _vData[_sOffset + 2] ) << 16) | (uint32_t( _vData[_sOffset + 3] ) << 24);
		};
		auto aString = [&]( size_t &_sOffset ) -> std::string {
			std::string sRet;
			while ( _sOffset < _vData.size() && _vData[_sOffset] ) { sRet.push_back( char( _vData[_sOffset++] ) ); }
			++_sOffset;
			return sRet;
		};
		if ( _vData.size() < 52 ) { return LSN_E_BAD_FILE; }
		const uint32_t ui32Version = aRead32( 4 );
		if ( ui32Version == 1 ) { return LSN_E_FCM_VERSION; }
		if ( ui32Version != 2 ) { return LSN_E_UNKNOWN_FORMAT; }
		const uint8_t ui8Flags = _vData[8];
		const uint32_t ui32Frames = aRead32( 12 );
		m_ui64Rerecords = aRead32( 16 );
		const uint32_t ui32DataSize = aRead32( 20 );
		const uint32_t ui32DataOffset = aRead32( 28 );
		m_sEmulator = FceuVersion( aRead32( 48 ) );
		size_t sPos = 52;
		m_sRomName = aString( sPos );
		m_sAuthor = aString( sPos );
		m_bPal = (ui8Flags & (1 << 2)) != 0;
		const bool bFromReset = !(ui8Flags & (1 << 3)) && (ui8Flags & (1 << 1));
		if ( !(ui8Flags & (1 << 3)) && !bFromReset ) { return LSN_E_SAVESTATE; }
		if ( size_t( ui32DataOffset ) + ui32DataSize > _vData.size() ) { return LSN_E_BAD_FILE; }
		if ( ui32Frames > 0x10000000 ) { return LSN_E_BAD_FILE; }

		const uint8_t * pui8Data = _vData.data() + ui32DataOffset;
		uint32_t ui32Ptr = 0;
		auto aReadChar = [&]() -> int32_t {
			if ( ui32Ptr >= ui32DataSize ) { return -1; }
			return int32_t( pui8Data[ui32Ptr++] );
		};
		uint8_t ui8Joy[4] = {};
		uint8_t ui8Cmd = 0;
		uint8_t ui8Used = 0;
		uint32_t ui32FrameTs = 0, ui32NextTs = 0;
		int32_t i32NextD = -1;
		m_vFrames.resize( ui32Frames );
		for ( uint32_t F = 0; F < ui32Frames; ++F ) {
			ui8Cmd = (F == 0 && bFromReset) ? uint8_t( LSN_C_RESET ) : uint8_t( 0 );
			while ( ui32NextTs == ui32FrameTs || i32NextD == -1 ) {
				if ( i32NextD != -1 ) {
					if ( i32NextD & 0x80 ) {
						const int32_t i32Command = i32NextD & 0x1F;
						if ( i32Command == 0x01 ) { ui8Cmd = LSN_C_RESET; }
						else if ( i32Command == 0x02 ) { ui8Cmd = LSN_C_POWER; }
					}
					else {
						ui8Joy[(i32NextD >> 3) & 0x3] ^= uint8_t( 1 << (i32NextD & 0x7) );
					}
				}
				int32_t i32Tmp = aReadChar();
				if ( i32Tmp < 0 ) { break; }
				const uint8_t ui8D = uint8_t( i32Tmp );
				ui32NextTs = 0;
				int32_t i32Bytes = (i32Tmp >> 5) & 0x3;
				const int32_t i32Fix = i32Bytes;
				for ( uint32_t I = 0; i32Bytes--; ++I ) {
					const int32_t i32Byte = aReadChar();
					ui32NextTs |= uint32_t( std::max( i32Byte, 0 ) ) << (I * 8);
				}
				if ( i32Fix == 1 && !ui32NextTs ) { ui32NextTs |= uint32_t( std::max( aReadChar(), 0 ) ) << 8; }
				else if ( i32Fix == 2 && !ui32NextTs ) { ui32NextTs |= uint32_t( std::max( aReadChar(), 0 ) ) << 16; }
				if ( i32NextD != -1 ) { ui32FrameTs = 0; }
				i32NextD = ui8D;
			}
			++ui32FrameTs;
			LSN_FRAME & fFrame = m_vFrames[F];
			fFrame.ui8Commands = ui8Cmd;
			for ( size_t P = 0; P < 2; ++P ) {
				for ( size_t B = 0; B < 8; ++B ) {
					if ( ui8Joy[P] & (1 << B) ) { fFrame.ui8Ports[P] |= ui8Bits[B]; }
				}
			}
			ui8Used |= ui8Joy[2] | ui8Joy[3];
		}
		if ( ui8Used ) { return LSN_E_DEVICE; }
		m_fFormat = LSN_F_FCM;
		return LSN_E_NONE;
	}

	/**
	 * Gets the power-on alignment of a BizHawk version.
	 *
	 * \param _sVersion The value of the emuVersion key (such as "Version 2.11.1").  If empty or unreadable, the newest alignment is returned.
	 * \return Returns the power-on alignment of the given BizHawk version.
	 */
	LSN_POWER_ON_ALIGNMENT CInputMovie::BizHawkAlignment( const std::string &_sVersion ) {
		size_t sPos = 0;
		while ( sPos < _sVersion.size() && !std::isdigit( uint8_t( _sVersion[sPos] ) ) ) { ++sPos; }
		if ( sPos == _sVersion.size() ) { return LSN_POA_BIZHAWK_2_6_3; }
		uint32_t ui32Parts[3] = { 0, 0, 0 };
		for ( size_t I = 0; I < 3 && sPos < _sVersion.size() && std::isdigit( uint8_t( _sVersion[sPos] ) ); ++I ) {
			while ( sPos < _sVersion.size() && std::isdigit( uint8_t( _sVersion[sPos] ) ) ) {
				ui32Parts[I] = ui32Parts[I] * 10 + uint32_t( _sVersion[sPos] - '0' );
				++sPos;
			}
			if ( sPos < _sVersion.size() && _sVersion[sPos] == '.' ) { ++sPos; }
			else { break; }
		}
		const uint32_t ui32Version = ui32Parts[0] * 1000000 + ui32Parts[1] * 1000 + ui32Parts[2];
		return (ui32Version >= 2006003) ? LSN_POA_BIZHAWK_2_6_3 : LSN_POA_BIZHAWK;
	}

	/**
	 * Gets the name of an FCE Ultra or FCEUX version from its number.
	 *
	 * \param _ui32Version The version number (such as 9828 for 0.98.28 or 20605 for 2.6.5).
	 * \return Returns the name and version of the emulator.
	 */
	std::string CInputMovie::FceuVersion( uint32_t _ui32Version ) {
		if ( !_ui32Version ) { return "FCEUX"; }
		if ( _ui32Version < 10000 ) {
			return "FCE Ultra " + std::to_string( _ui32Version / 10000 ) + "." + std::to_string( (_ui32Version / 100) % 100 ) + "." + std::to_string( _ui32Version % 100 );
		}
		if ( (_ui32Version / 100) % 100 > 9 ) {
			return "FCEUX " + std::to_string( _ui32Version / 10000 ) + "." + std::to_string( (_ui32Version / 1000) % 10 ) + "." + std::to_string( (_ui32Version / 10) % 100 );
		}
		return "FCEUX " + std::to_string( _ui32Version / 10000 ) + "." + std::to_string( (_ui32Version / 100) % 100 ) + "." + std::to_string( _ui32Version % 100 );
	}

	/**
	 * Loads a BizHawk movie.
	 *
	 * \param _sHeader The contents of Header.txt.
	 * \param _sInput The contents of Input Log.txt.
	 * \param _sSync The contents of SyncSettings.json (may be empty).
	 * \return Returns LSN_E_NONE if the movie was loaded.
	 */
	CInputMovie::LSN_ERRORS CInputMovie::LoadBk2( const std::string &_sHeader, const std::string &_sInput, const std::string &_sSync ) {
		std::string sCore, sVersion, sEmuVersion;
		for ( const auto & sLine : Lines( _sHeader ) ) {
			std::string sKey, sValue;
			if ( !KeyValue( sLine, sKey, sValue ) ) { continue; }
			if ( EqualNoCase( sKey, "Platform" ) ) {
				if ( !EqualNoCase( sValue, "NES" ) ) { return LSN_E_CONSOLE; }
			}
			else if ( EqualNoCase( sKey, "GameName" ) ) { m_sRomName = sValue; }
			else if ( EqualNoCase( sKey, "Author" ) ) { m_sAuthor = sValue; }
			else if ( EqualNoCase( sKey, "rerecordCount" ) ) { m_ui64Rerecords = std::strtoull( sValue.c_str(), nullptr, 10 ); }
			else if ( EqualNoCase( sKey, "Core" ) ) { sCore = sValue; }
			else if ( EqualNoCase( sKey, "MovieVersion" ) ) { sVersion = sValue; }
			else if ( EqualNoCase( sKey, "emuVersion" ) ) { sEmuVersion = sValue; }
			else if ( EqualNoCase( sKey, "PAL" ) ) { m_bPal = EqualNoCase( sValue, "True" ); }
			else if ( EqualNoCase( sKey, "StartsFromSavestate" ) || EqualNoCase( sKey, "StartsFromSaveRam" ) ) {
				if ( EqualNoCase( sValue, "True" ) ) { return LSN_E_SAVESTATE; }
			}
		}
		m_sEmulator = sCore.size() ? ("BizHawk (" + sCore + ")") : std::string( "BizHawk" );
		m_bRowPerLatch = EqualNoCase( sCore, "SubNESHawk" );
		m_poaAlignment = BizHawkAlignment( sEmuVersion );

		const size_t sPatternPos = _sSync.find( "\"InitialWRamStatePattern\"" );
		if ( sPatternPos != std::string::npos ) {
			size_t sPos = _sSync.find( ':', sPatternPos );
			while ( sPos != std::string::npos && ++sPos < _sSync.size() && std::isspace( uint8_t( _sSync[sPos] ) ) ) {}
			if ( sPos != std::string::npos && sPos < _sSync.size() && _sSync[sPos] == '[' ) {
				const size_t sEnd = _sSync.find( ']', sPos );
				if ( sEnd != std::string::npos ) {
					for ( const auto & sNum : Split( _sSync.substr( sPos + 1, sEnd - sPos - 1 ), ',' ) ) {
						const char * pcStart = sNum.c_str();
						while ( (*pcStart) && std::isspace( uint8_t( (*pcStart) ) ) ) { ++pcStart; }
						if ( (*pcStart) ) { m_vRamPattern.push_back( uint8_t( std::strtoul( pcStart, nullptr, 10 ) ) ); }
					}
					if ( m_vRamPattern.size() ) { m_rpRamPattern = LSN_RP_CUSTOM; }
				}
			}
		}

		struct LSN_COLUMN {
			uint8_t												ui8Port;
			uint8_t												ui8Bit;
			uint8_t												ui8Command;
			bool												bAxis;
		};
		std::vector<std::vector<LSN_COLUMN>> vGroups;
		bool bKey = false;
		for ( const auto & sLine : Lines( _sInput ) ) {
			if ( sLine.rfind( "LogKey:", 0 ) == 0 ) {
				bKey = true;
				for ( const auto & sGroup : Split( sLine.substr( 7 ), '#' ) ) {
					if ( !sGroup.size() ) { continue; }
					std::vector<LSN_COLUMN> vColumns;
					for ( const auto & sName : Split( sGroup, '|' ) ) {
						if ( !sName.size() ) { continue; }
						LSN_COLUMN cColumn = { 0xFF, 0, 0, false };
						if ( sName == "Reset" ) { cColumn.ui8Command = LSN_C_RESET; }
						else if ( sName == "Reset Cycle" ) { cColumn.bAxis = true; }
						else if ( sName == "Power" ) { cColumn.ui8Command = LSN_C_POWER; }
						else if ( sName.rfind( "FDS ", 0 ) == 0 ) { return LSN_E_FDS; }
						else if ( sName.size() > 3 && sName[0] == 'P' && sName[2] == ' ' && (sName[1] == '1' || sName[1] == '2') ) {
							cColumn.ui8Bit = ButtonBit( sName.substr( 3 ) );
							if ( !cColumn.ui8Bit ) { return LSN_E_DEVICE; }
							cColumn.ui8Port = uint8_t( sName[1] - '1' );
						}
						else if ( sName.size() > 2 && sName[0] == 'P' && std::isdigit( uint8_t( sName[1] ) ) ) { return LSN_E_DEVICE; }
						vColumns.push_back( cColumn );
					}
					vGroups.push_back( std::move( vColumns ) );
				}
				continue;
			}
			if ( !sLine.size() || sLine[0] != '|' ) { continue; }
			if ( !bKey ) { return LSN_E_BAD_FILE; }
			const std::vector<std::string> vParts = Split( sLine, '|' );
			LSN_FRAME fFrame;
			for ( size_t G = 0; G < vGroups.size(); ++G ) {
				if ( G + 1 >= vParts.size() ) { return LSN_E_BAD_FILE; }
				const std::string & sGroup = vParts[G + 1];
				size_t sPos = 0;
				for ( const auto & cColumn : vGroups[G] ) {
					if ( cColumn.bAxis ) {
						const size_t sComma = sGroup.find( ',', sPos );
						if ( sComma == std::string::npos ) { return LSN_E_BAD_FILE; }
						sPos = sComma + 1;
						continue;
					}
					if ( sPos >= sGroup.size() ) { return LSN_E_DEVICE; }
					const char cButton = sGroup[sPos++];
					if ( cButton == '.' || cButton == ' ' ) { continue; }
					fFrame.ui8Commands |= cColumn.ui8Command;
					if ( cColumn.ui8Port < 2 ) { fFrame.ui8Ports[cColumn.ui8Port] |= cColumn.ui8Bit; }
				}
				if ( sPos != sGroup.size() ) { return LSN_E_DEVICE; }
			}
			m_vFrames.push_back( fFrame );
		}
		if ( !bKey ) { return LSN_E_BAD_FILE; }
		m_fFormat = LSN_F_BK2;
		return LSN_E_NONE;
	}

	/**
	 * Loads a Mesen movie.
	 *
	 * \param _sSettings The contents of GameSettings.txt.
	 * \param _sInput The contents of Input.txt.
	 * \return Returns LSN_E_NONE if the movie was loaded.
	 */
	CInputMovie::LSN_ERRORS CInputMovie::LoadMmo( const std::string &_sSettings, const std::string &_sInput ) {
		static const uint8_t ui8Bits[8] = { LSN_IB_UP, LSN_IB_DOWN, LSN_IB_LEFT, LSN_IB_RIGHT, LSN_IB_START, LSN_IB_SELECT, LSN_IB_B, LSN_IB_A };
		bool bPorts[2] = { true, true };
		m_rpRamPattern = LSN_RP_RANDOM;
		for ( const auto & sLine : Lines( _sSettings ) ) {
			std::string sKey, sValue;
			if ( !KeyValue( sLine, sKey, sValue ) ) { continue; }
			if ( EqualNoCase( sKey, "MesenVersion" ) ) { m_sEmulator = "Mesen " + sValue; }
			else if ( EndsWithNoCase( sKey, "consoleType" ) && sKey.find( "nes." ) == std::string::npos ) {
				if ( !EqualNoCase( sValue, "Nes" ) && sValue != "0" ) { return LSN_E_CONSOLE; }
			}
			else if ( EndsWithNoCase( sKey, "ramPowerOnState" ) ) {
				if ( EqualNoCase( sValue, "AllZeros" ) || sValue == "1" ) { m_rpRamPattern = LSN_RP_ZEROS; }
				else if ( EqualNoCase( sValue, "AllOnes" ) || sValue == "2" ) { m_rpRamPattern = LSN_RP_ONES; }
				else { m_rpRamPattern = LSN_RP_RANDOM; }
			}
			else if ( EndsWithNoCase( sKey, "region" ) && sKey.find( "nes." ) != std::string::npos ) {
				m_bPal = EqualNoCase( sValue, "Pal" ) || EqualNoCase( sValue, "Dendy" );
			}
			else if ( EndsWithNoCase( sKey, "port1.type" ) || EndsWithNoCase( sKey, "port2.type" ) ) {
				const size_t sPort = EndsWithNoCase( sKey, "port1.type" ) ? 0 : 1;
				if ( EqualNoCase( sValue, "None" ) ) { bPorts[sPort] = false; }
				else if ( !EqualNoCase( sValue, "NesController" ) && !EqualNoCase( sValue, "FamicomController" ) && !EqualNoCase( sValue, "FamicomControllerP2" ) ) {
					return LSN_E_DEVICE;
				}
			}
			else if ( EndsWithNoCase( sKey, "expPort.type" ) ) {
				if ( !EqualNoCase( sValue, "None" ) ) { return LSN_E_DEVICE; }
			}
		}
		for ( const auto & sLine : Lines( _sInput ) ) {
			if ( !sLine.size() || sLine[0] != '|' ) { continue; }
			std::vector<std::string> vParts = Split( sLine, '|' );
			LSN_FRAME fFrame;
			size_t sNext = 1;
			if ( sNext < vParts.size() && vParts[sNext].size() == 2 ) {
				if ( vParts[sNext][0] != '.' ) { fFrame.ui8Commands |= LSN_C_RESET; }
				if ( vParts[sNext][1] != '.' ) { fFrame.ui8Commands |= LSN_C_POWER; }
				++sNext;
			}
			for ( size_t P = 0; P < 2; ++P ) {
				if ( !bPorts[P] ) { continue; }
				if ( sNext >= vParts.size() ) { break; }
				const std::string & sPad = vParts[sNext++];
				if ( sPad.size() != 8 ) { return LSN_E_DEVICE; }
				for ( size_t B = 0; B < 8; ++B ) {
					if ( sPad[B] != '.' ) { fFrame.ui8Ports[P] |= ui8Bits[B]; }
				}
			}
			m_vFrames.push_back( fFrame );
		}
		if ( !m_sEmulator.size() ) { m_sEmulator = "Mesen"; }
		m_fFormat = LSN_F_MMO;
		return LSN_E_NONE;
	}

	/**
	 * Splits text into lines, removing carriage returns.
	 *
	 * \param _sText The text to split.
	 * \return Returns the lines.
	 */
	std::vector<std::string> CInputMovie::Lines( const std::string &_sText ) {
		std::vector<std::string> vRet = Split( _sText, '\n' );
		for ( auto & sLine : vRet ) {
			while ( sLine.size() && (sLine.back() == '\r' || sLine.back() == '\0') ) { sLine.pop_back(); }
		}
		if ( vRet.size() && vRet[0].size() >= 3 && uint8_t( vRet[0][0] ) == 0xEF && uint8_t( vRet[0][1] ) == 0xBB && uint8_t( vRet[0][2] ) == 0xBF ) {
			vRet[0].erase( 0, 3 );
		}
		return vRet;
	}

	/**
	 * Splits a "key value" line at its first space.
	 *
	 * \param _sLine The line.
	 * \param _sKey Receives the key.
	 * \param _sValue Receives the value (with surrounding white space removed).
	 * \return Returns true if the line has a key.
	 */
	bool CInputMovie::KeyValue( const std::string &_sLine, std::string &_sKey, std::string &_sValue ) {
		const size_t sSpace = _sLine.find( ' ' );
		_sKey = _sLine.substr( 0, sSpace );
		_sValue = (sSpace == std::string::npos) ? std::string() : _sLine.substr( sSpace + 1 );
		while ( _sValue.size() && std::isspace( uint8_t( _sValue.back() ) ) ) { _sValue.pop_back(); }
		size_t sStart = 0;
		while ( sStart < _sValue.size() && std::isspace( uint8_t( _sValue[sStart] ) ) ) { ++sStart; }
		_sValue.erase( 0, sStart );
		return _sKey.size() != 0;
	}

	/**
	 * Splits text at a character.
	 *
	 * \param _sText The text to split.
	 * \param _cSep The separator.
	 * \return Returns the parts.
	 */
	std::vector<std::string> CInputMovie::Split( const std::string &_sText, char _cSep ) {
		std::vector<std::string> vRet;
		size_t sStart = 0;
		while ( true ) {
			const size_t sEnd = _sText.find( _cSep, sStart );
			if ( sEnd == std::string::npos ) {
				vRet.push_back( _sText.substr( sStart ) );
				break;
			}
			vRet.push_back( _sText.substr( sStart, sEnd - sStart ) );
			sStart = sEnd + 1;
		}
		return vRet;
	}

	/**
	 * Compares two strings without regard to case.
	 *
	 * \param _sA The first string.
	 * \param _sB The second string.
	 * \return Returns true if the strings are equal without regard to case.
	 */
	bool CInputMovie::EqualNoCase( const std::string &_sA, const std::string &_sB ) {
		if ( _sA.size() != _sB.size() ) { return false; }
		for ( size_t I = 0; I < _sA.size(); ++I ) {
			if ( std::tolower( uint8_t( _sA[I] ) ) != std::tolower( uint8_t( _sB[I] ) ) ) { return false; }
		}
		return true;
	}

	/**
	 * Determines whether a string ends with another without regard to case.
	 *
	 * \param _sText The string to check.
	 * \param _sEnd The ending.
	 * \return Returns true if _sText ends with _sEnd.
	 */
	bool CInputMovie::EndsWithNoCase( const std::string &_sText, const std::string &_sEnd ) {
		if ( _sText.size() < _sEnd.size() ) { return false; }
		return EqualNoCase( _sText.substr( _sText.size() - _sEnd.size() ), _sEnd );
	}

	/**
	 * Converts a button name ("Up", "Select", etc.) to its LSN_INPUT_BITS bit.
	 *
	 * \param _sName The name.
	 * \return Returns the bit or 0 if the name is not a button of a standard controller.
	 */
	uint8_t CInputMovie::ButtonBit( const std::string &_sName ) {
		if ( _sName == "Up" ) { return LSN_IB_UP; }
		if ( _sName == "Down" ) { return LSN_IB_DOWN; }
		if ( _sName == "Left" ) { return LSN_IB_LEFT; }
		if ( _sName == "Right" ) { return LSN_IB_RIGHT; }
		if ( _sName == "Start" ) { return LSN_IB_START; }
		if ( _sName == "Select" ) { return LSN_IB_SELECT; }
		if ( _sName == "B" ) { return LSN_IB_B; }
		if ( _sName == "A" ) { return LSN_IB_A; }
		return 0;
	}

}	// namespace lsn
