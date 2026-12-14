/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Turns the dots of a PPU frame (CPpuBase::LSN_DOT_FRAME) into the composite video signal of the whole frame (sync, blanking,
 *	color burst, borders, and picture), using the look-up tables of CPpuSignalTables, and saves it for external decoders such as cvbs-decode
 *	(vhs-decode) or for other signal processing.
 */

#include "LSNPpuSignalExport.h"
#include "LSNPpuSignalTables.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace lsn {

	// == Functions.
	/**
	 * Makes the composite signal of a frame, starting at the scanline before vertical sync so that the signal holds 1 complete field.
	 *	The scanlines before the picture come from the end of the previous frame.
	 *
	 * \param _pmRegion The region of the PPU.
	 * \param _dfPrevious The frame before _dfLast.
	 * \param _dfLast The frame whose picture is made.
	 * \param _sSignal Receives the signal.
	 * \return Returns false if the region is unknown, the frames do not match the region, or memory could not be allocated.
	 */
	bool CPpuSignalExport::Generate( LSN_PPU_METRICS _pmRegion, const CPpuBase::LSN_DOT_FRAME &_dfPrevious, const CPpuBase::LSN_DOT_FRAME &_dfLast,
		LSN_SIGNAL &_sSignal ) {
		LSN_TIMING tTiming;
		if ( !Timing( _pmRegion, tTiming ) ) { return false; }
		constexpr uint32_t ui32Width = 341;
		constexpr uint32_t ui32SyncDot = 277;
		const size_t sDots = size_t( ui32Width ) * tTiming.ui32Lines;
		if ( _dfPrevious.vDots.size() != sDots || _dfLast.vDots.size() != sDots ) { return false; }

		_sSignal.pmRegion = _pmRegion;
		_sSignal.dSampleRate = double( tTiming.ui64Master ) * 2.0 / double( tTiming.ui64MasterDiv );
		_sSignal.ui32SamplesPerDot = tTiming.ui32SamplesPerDot;
		_sSignal.ui32DotsPerLine = ui32Width;
		_sSignal.ui32Lines = tTiming.ui32Lines;
		_sSignal.ui32FirstLine = tTiming.ui32VsyncRow - 1;
		_sSignal.ui32FirstDot = ui32SyncDot;
		_sSignal.ui64Frame = _dfLast.ui64Frame;
		_sSignal.bSkippedDot = _dfLast.bSkippedDot;
		_sSignal.fSync = tTiming.bPal ? CPpuSignalTables::m_fPalSync : CPpuSignalTables::m_fNtscSync;
		_sSignal.fBlank = tTiming.bPal ? CPpuSignalTables::m_fPalBlank : CPpuSignalTables::m_fNtscBlank;
		_sSignal.fPeak = 1.1f;

		const size_t sSignalDots = sDots - (_dfLast.bSkippedDot ? 1 : 0);
		const size_t sSpd = tTiming.ui32SamplesPerDot;
		try {
			_sSignal.vSamples.resize( sSignalDots * sSpd + 16 );
		}
		catch ( ... ) { return false; }

		const uint64_t ui64FirstCycle = _dfPrevious.ui64FirstCycle + uint64_t( _sSignal.ui32FirstLine ) * ui32Width + ui32SyncDot - (_dfPrevious.bSkippedDot ? 1 : 0);
		uint32_t ui32Phase = uint32_t( ((ui64FirstCycle + 1) * sSpd) % CPpuSignalTables::LSN_PHASES );
		_sSignal.ui32FirstPhase = ui32Phase;
		const uint32_t ui32Step = uint32_t( sSpd % CPpuSignalTables::LSN_PHASES );
		const uint32_t ui32Delay = tTiming.b2C07 ? 2 : 0;

		float * pfOut = _sSignal.vSamples.data();
		auto aDot = [&]( const CPpuBase::LSN_DOT_FRAME &_dfFrame, uint32_t _ui32Y, uint32_t _ui32X ) {
			uint32_t ui32Row = (_ui32X >= ui32SyncDot) ? _ui32Y + 1 : _ui32Y;
			if ( ui32Row == tTiming.ui32Lines ) { ui32Row = 0; }
			const uint32_t ui32Pos = (_ui32X >= ui32SyncDot) ? (_ui32X - ui32SyncDot) : (_ui32X + (ui32Width - ui32SyncDot));
			const size_t sThis = size_t( _ui32Y ) * ui32Width + _ui32X;
			size_t sIndex;
			switch ( DotKind( tTiming, ui32Row, ui32Pos ) ) {
				case LSN_DK_SYNC : { sIndex = CPpuSignalTables::LSN_SYNC; break; }
				case LSN_DK_BURST : { sIndex = CPpuSignalTables::LSN_BURST; break; }
				case LSN_DK_PULSE : { sIndex = _dfFrame.vDots[sThis] & 0x1F0; break; }
				case LSN_DK_BORDER : { sIndex = _dfFrame.vDots[sThis] & 0x1FF; break; }
				case LSN_DK_PICTURE : { sIndex = _dfFrame.vDots[sThis-ui32Delay] & 0x1FF; break; }
				default : { sIndex = CPpuSignalTables::LSN_BLANK; }
			}
			const float * pfTable = tTiming.bPal ? CPpuSignalTables::Pal( ui32Row ) : CPpuSignalTables::Ntsc();
			CPpuSignalTables::CopyRun( pfOut, CPpuSignalTables::Entry( pfTable, sIndex ), ui32Phase, sSpd );
			pfOut += sSpd;
			ui32Phase = CPpuSignalTables::AdvancePhase( ui32Phase, ui32Step );
		};

		for ( uint32_t Y = _sSignal.ui32FirstLine; Y < tTiming.ui32Lines; ++Y ) {
			for ( uint32_t X = (Y == _sSignal.ui32FirstLine) ? ui32SyncDot : 0; X < ui32Width; ++X ) {
				aDot( _dfPrevious, Y, X );
			}
		}
		for ( uint32_t Y = 0; Y <= _sSignal.ui32FirstLine; ++Y ) {
			const uint32_t ui32End = (Y == _sSignal.ui32FirstLine) ? ui32SyncDot : ui32Width;
			for ( uint32_t X = (Y == 0 && _dfLast.bSkippedDot) ? 1 : 0; X < ui32End; ++X ) {
				aDot( _dfLast, Y, X );
			}
		}
		_sSignal.vSamples.resize( sSignalDots * sSpd );
		return true;
	}

	/**
	 * Saves a signal as 3 files:  _wsName.u16 (unsigned 16-bit little-endian samples, for cvbs-decode), _wsName.f32 (32-bit float
	 *	little-endian samples, the exact levels), and _wsName.json (the sample rate, levels, timing, and a cvbs-decode command line).
	 *
	 * \param _pFolder The folder in which to save the files (created if needed).
	 * \param _wsName The name of the files, without an extension.
	 * \param _sSignal The signal to save.
	 * \return Returns false if any file could not be written.
	 */
	bool CPpuSignalExport::Save( const std::filesystem::path &_pFolder, const std::wstring &_wsName, const LSN_SIGNAL &_sSignal ) {
		try {
			std::error_code ecErr;
			std::filesystem::create_directories( _pFolder, ecErr );
			if ( !std::filesystem::is_directory( _pFolder, ecErr ) ) { return false; }

			const std::filesystem::path pU16 = _pFolder / (_wsName + L".u16");
			const std::filesystem::path pF32 = _pFolder / (_wsName + L".f32");
			const std::filesystem::path pJson = _pFolder / (_wsName + L".json");

			std::vector<uint16_t> vU16( _sSignal.vSamples.size() );
			for ( size_t I = 0; I < vU16.size(); ++I ) { vU16[I] = ToU16( _sSignal.vSamples[I], _sSignal ); }

			auto aWrite = []( const std::filesystem::path &_pPath, const void * _pvData, size_t _sSize ) {
				std::ofstream ofFile( _pPath, std::ios::binary | std::ios::trunc );
				if ( !ofFile ) { return false; }
				ofFile.write( static_cast<const char *>(_pvData), std::streamsize( _sSize ) );
				ofFile.close();
				return bool( ofFile );
			};
			if ( !aWrite( pU16, vU16.data(), vU16.size() * sizeof( uint16_t ) ) ) { return false; }
			if ( !aWrite( pF32, _sSignal.vSamples.data(), _sSignal.vSamples.size() * sizeof( float ) ) ) { return false; }

			const char * pcSystem = "-n";
			switch ( _sSignal.pmRegion ) {
				case LSN_PM_NTSC_J : { pcSystem = "--NTSCJ"; break; }
				case LSN_PM_PALM : { pcSystem = "--pm"; break; }
				case LSN_PM_PAL : {}							LSN_FALLTHROUGH
				case LSN_PM_DENDY : {}							LSN_FALLTHROUGH
				case LSN_PM_PALN : { pcSystem = "-p"; break; }
				default : {}
			}
			const std::u8string u8U16 = pU16.filename().u8string();
			const std::u8string u8F32 = pF32.filename().u8string();
			const std::u8string u8Base = std::filesystem::path( _wsName ).u8string();
			const std::string sU16( u8U16.begin(), u8U16.end() );
			const std::string sF32( u8F32.begin(), u8F32.end() );
			const std::string sBase( u8Base.begin(), u8Base.end() );
			const bool bPal = _sSignal.pmRegion != LSN_PM_NTSC_M && _sSignal.pmRegion != LSN_PM_NTSC_J;
			const double dSubcarrier = _sSignal.dSampleRate / 12.0;
			const unsigned long long ullRate = static_cast<unsigned long long>(std::llround( _sSignal.dSampleRate ));

			char szJson[4096];
			std::snprintf( szJson, sizeof( szJson ),
				"{\n"
				"\t\"format\": \"BeesNES PPU composite signal\",\n"
				"\t\"region\": \"%s\",\n"
				"\t\"sample_rate_hz\": %.6f,\n"
				"\t\"color_subcarrier_hz\": %.6f,\n"
				"\t\"samples_per_subcarrier_cycle\": 12,\n"
				"\t\"samples_per_dot\": %u,\n"
				"\t\"dots_per_line\": %u,\n"
				"\t\"lines\": %u,\n"
				"\t\"samples\": %llu,\n"
				"\t\"first_line\": %u,\n"
				"\t\"first_dot\": %u,\n"
				"\t\"first_sample_phase\": %u,\n"
				"\t\"ppu_frame\": %llu,\n"
				"\t\"skipped_dot\": %s,\n"
				"\t\"units\": \"%s\",\n"
				"\t\"levels\": { \"sync\": %.6f, \"blank\": %.6f, \"peak\": %.6f },\n"
				"\t\"u16\": { \"file\": \"%s\", \"encoding\": \"unsigned 16-bit little-endian\", \"sync_value\": 4096, \"peak_value\": 61440 },\n"
				"\t\"f32\": { \"file\": \"%s\", \"encoding\": \"32-bit float little-endian\" },\n"
				"\t\"cvbs_decode\": \"cvbs-decode -f %llu %s -A \\\"%s\\\" \\\"%s\\\"\"\n"
				"}\n",
				RegionName( _sSignal.pmRegion ),
				_sSignal.dSampleRate, dSubcarrier,
				_sSignal.ui32SamplesPerDot, _sSignal.ui32DotsPerLine, _sSignal.ui32Lines,
				static_cast<unsigned long long>(_sSignal.vSamples.size()),
				_sSignal.ui32FirstLine, _sSignal.ui32FirstDot, _sSignal.ui32FirstPhase,
				static_cast<unsigned long long>(_sSignal.ui64Frame),
				_sSignal.bSkippedDot ? "true" : "false",
				bPal ? "relative (blank = 0; CUtilities::m_fPalLevels)" : "volts (2C02, 75-ohm terminated)",
				_sSignal.fSync, _sSignal.fBlank, _sSignal.fPeak,
				sU16.c_str(), sF32.c_str(),
				ullRate, pcSystem, sU16.c_str(), sBase.c_str() );
			if ( !aWrite( pJson, szJson, std::strlen( szJson ) ) ) { return false; }
		}
		catch ( ... ) { return false; }
		return true;
	}

	/**
	 * Gets the name of a region, as used in file names.
	 *
	 * \param _pmRegion The region.
	 * \return Returns the name ("NTSC-M", "NTSC-J", "PAL", "Dendy", "PAL-M", or "PAL-N"), or "Unknown".
	 */
	const char * CPpuSignalExport::RegionName( LSN_PPU_METRICS _pmRegion ) {
		switch ( _pmRegion ) {
			case LSN_PM_NTSC_M : { return "NTSC-M"; }
			case LSN_PM_NTSC_J : { return "NTSC-J"; }
			case LSN_PM_PAL : { return "PAL"; }
			case LSN_PM_DENDY : { return "Dendy"; }
			case LSN_PM_PALM : { return "PAL-M"; }
			case LSN_PM_PALN : { return "PAL-N"; }
			default : { return "Unknown"; }
		}
	}

	/**
	 * Converts a sample to its unsigned 16-bit value in the .u16 file:  the sync level is 4096 and the peak level is 61440.
	 *
	 * \param _fSample The sample.
	 * \param _sSignal The signal (for its sync and peak levels).
	 * \return Returns the 16-bit value.
	 */
	uint16_t CPpuSignalExport::ToU16( float _fSample, const LSN_SIGNAL &_sSignal ) {
		const double dNorm = (double( _fSample ) - _sSignal.fSync) / (double( _sSignal.fPeak ) - _sSignal.fSync);
		const double dVal = std::round( 4096.0 + dNorm * (61440.0 - 4096.0) );
		return uint16_t( std::clamp( dVal, 0.0, 65535.0 ) );
	}

	/**
	 * Gets the video timing of a region.
	 *
	 * \param _pmRegion The region.
	 * \param _tTiming Receives the timing.
	 * \return Returns false if the region is unknown.
	 */
	bool CPpuSignalExport::Timing( LSN_PPU_METRICS _pmRegion, LSN_TIMING &_tTiming ) {
		switch ( _pmRegion ) {
			case LSN_PM_NTSC_M : {}								LSN_FALLTHROUGH
			case LSN_PM_NTSC_J : {
				_tTiming = { 262, 2 * LSN_CS_NTSC_PPU_DIVISOR, LSN_CS_NTSC_MASTER, LSN_CS_NTSC_MASTER_DIVISOR, false, false, 245 };
				return true;
			}
			case LSN_PM_PAL : {
				_tTiming = { 312, 2 * LSN_CS_PAL_PPU_DIVISOR, LSN_CS_PAL_MASTER, LSN_CS_PAL_MASTER_DIVISOR, true, true, 270 };
				return true;
			}
			case LSN_PM_DENDY : {
				_tTiming = { 312, 2 * LSN_CS_DENDY_PPU_DIVISOR, LSN_CS_DENDY_MASTER, LSN_CS_DENDY_MASTER_DIVISOR, true, true, 270 };
				return true;
			}
			case LSN_PM_PALM : {
				_tTiming = { 262, 2 * LSN_CS_PALM_PPU_DIVISOR, LSN_CS_PALM_MASTER, LSN_CS_PALM_MASTER_DIVISOR, true, false, 245 };
				return true;
			}
			case LSN_PM_PALN : {
				_tTiming = { 312, 2 * LSN_CS_PALN_PPU_DIVISOR, LSN_CS_PALN_MASTER, LSN_CS_PALN_MASTER_DIVISOR, true, true, 270 };
				return true;
			}
			default : { return false; }
		}
	}

	/**
	 * Gets what a dot of the signal shows.
	 *
	 * \param _tTiming The timing of the region.
	 * \param _ui32Row The scanline of the signal (0-239 hold the picture).
	 * \param _ui32Pos The dot within the scanline of the signal (0 is the start of horizontal sync).
	 * \return Returns what the dot shows.
	 */
	CPpuSignalExport::LSN_DOT_KIND CPpuSignalExport::DotKind( const LSN_TIMING &_tTiming, uint32_t _ui32Row, uint32_t _ui32Pos ) {
		if ( _ui32Row >= _tTiming.ui32VsyncRow && _ui32Row < _tTiming.ui32VsyncRow + 3 ) {
			return _ui32Pos < (_tTiming.b2C07 ? 320U : 318U) ? LSN_DK_SYNC : LSN_DK_BLANK;
		}
		if ( _ui32Pos < 25 ) { return LSN_DK_SYNC; }
		if ( _ui32Pos < 29 ) { return LSN_DK_BLANK; }
		if ( _ui32Pos < 44 ) { return LSN_DK_BURST; }
		if ( _tTiming.b2C07 ) {
			return (_ui32Row < 240 && _ui32Pos >= 67 && _ui32Pos < 323) ? LSN_DK_PICTURE : LSN_DK_BLANK;
		}
		if ( _ui32Pos < 49 || _ui32Row >= 242 ) { return LSN_DK_BLANK; }
		if ( _ui32Pos == 49 ) { return LSN_DK_PULSE; }
		if ( _ui32Pos >= 332 ) { return LSN_DK_BLANK; }
		if ( _ui32Row < 240 && _ui32Pos >= 65 && _ui32Pos < 321 ) { return LSN_DK_PICTURE; }
		return LSN_DK_BORDER;
	}

}	// namespace lsn
