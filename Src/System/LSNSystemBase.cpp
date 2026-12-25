/**
 * Copyright L. Spiro 2022
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: System base class.  Provides the interface for all regional systems.
 */

#include "LSNSystemBase.h"
#include "../Crc/LSNCrc.h"
#include "../Database/LSNDatabase.h"
#include "../Roms/LSNNesHeader.h"
#include "../Roms/LSNNsfHeader.h"
#include "../Utilities/LSNUtilities.h"


namespace lsn {

	// == Members.
	CCpuBus CSystemBase::m_bBus;								/**< The bus. */


	// == Functions.
	/**
	 * Loads a ROM into the given LSN_ROM object.
	 *
	 * \param _vRom The in-memory ROM fille.
	 * \param _rRom The LSN_ROM target object.
	 * \param _s16Path The ROM file path.
	 * \return Returns true if the ROM was loaded.
	 */
	bool CSystemBase::LoadRom( const std::vector<uint8_t> &_vRom, LSN_ROM &_rRom, const std::u16string &_s16Path ) {
		_rRom = LSN_ROM();
		_rRom.riInfo.s16File = _s16Path;
		_rRom.riInfo.s16RomName = CUtilities::GetFileName( _s16Path );
		_rRom.riInfo.ui16Chip = static_cast<uint16_t>(CDatabase::LSN_C_UNKNOWN);
		_rRom.riInfo.ui16PcbClass = static_cast<uint16_t>(CDatabase::LSN_PC_UNKNOWN);
		_rRom.riInfo.bBusConficts = true;

		if ( _vRom.size() >= 4 ) {
			const uint8_t ui8NesHeader[] = {
				0x4E, 0x45, 0x53, 0x1A
			};
			if ( std::memcmp( _vRom.data(), ui8NesHeader, sizeof( ui8NesHeader ) ) == 0 ) {
				// .NES.
				if ( !LoadNes( _vRom, _rRom ) ) { return false; }
				//return true;
			}
			else {
				_rRom = LSN_ROM();
				return false;
			}

			// ROM loaded.
			_rRom.riInfo.ui32Crc = CCrc::GetCrc( _rRom.vPrgRom.data(), _rRom.vPrgRom.size() );

			// Apply overrides from the database.
			{
				auto aEntry = CDatabase::m_mDatabase.find( _rRom.riInfo.ui32Crc );
				if ( aEntry != CDatabase::m_mDatabase.end() ) {
					lsn::DebugA( "****** ROM Found in Database.\r\n" );
					if ( aEntry->second.mmMirrorOverride != LSN_MM_NO_OVERRIDE ) {
						_rRom.riInfo.mmMirroring = aEntry->second.mmMirrorOverride;
					}
					if ( aEntry->second.pmRegion != LSN_PM_UNKNOWN ) {
						_rRom.riInfo.pmConsoleRegion = aEntry->second.pmRegion;
					}
					if ( aEntry->second.ui16Mapper != 0xFFFF ) {
						_rRom.riInfo.ui16Mapper = aEntry->second.ui16Mapper;
					}
					if ( aEntry->second.ui16SubMapper != 0xFFFF ) {
						_rRom.riInfo.ui16SubMapper = aEntry->second.ui16SubMapper;
					}
					if ( aEntry->second.cChip != CDatabase::LSN_C_UNKNOWN ) {
						_rRom.riInfo.ui16Chip = static_cast<uint16_t>(aEntry->second.cChip);
					}
					if ( aEntry->second.pcPcbClass != CDatabase::LSN_PC_UNKNOWN ) {
						_rRom.riInfo.ui16PcbClass = static_cast<uint16_t>(aEntry->second.pcPcbClass);
					}
					if ( aEntry->second.ui32PgmRomSize != 0 ) {
						if ( !_rRom.vChrRom.size() ) {
							if ( _rRom.vPrgRom.size() > aEntry->second.ui32PgmRomSize ) {
								// Assume the extra data we are about to clip off is actually CHR ROM.
								size_t stChrSize = _rRom.vPrgRom.size() - aEntry->second.ui32PgmRomSize;
								_rRom.vChrRom.resize( stChrSize );
								std::memcpy( _rRom.vChrRom.data(), &_rRom.vPrgRom[_rRom.vPrgRom.size()-stChrSize], stChrSize );
							}
						}
						_rRom.vPrgRom.resize( aEntry->second.ui32PgmRomSize );
					}
					_rRom.riInfo.bBusConficts = aEntry->second.bBusConflicts;
				}
			}

			return true;
		}

		_rRom = LSN_ROM();
		return false;
	}

	/**
	 * Repeats the contents of a non-empty ROM buffer until it is at least a given size, as the unconnected address lines of a smaller chip
	 *	would.  This keeps mappers from reading past the end of PRG/CHR ROM images smaller than one bank.
	 *
	 * \param _vRom The ROM buffer to extend.
	 * \param _sMinSize The minimum size.
	 */
	void CSystemBase::MirrorToMinimum( std::vector<uint8_t> &_vRom, size_t _sMinSize ) {
		const size_t sSize = _vRom.size();
		if ( !sSize || sSize >= _sMinSize ) { return; }
		_vRom.resize( _sMinSize );
		for ( size_t I = sSize; I < _sMinSize; ++I ) {
			_vRom[I] = _vRom[I%sSize];
		}
	}

	/**
	 * Loads a ROM image in .NES format.
	 *
	 * \param _vRom The ROM image to load.
	 * \return Returns true if the image was loaded, false otherwise.
	 */
	bool CSystemBase::LoadNes( const std::vector<uint8_t> &_vRom, LSN_ROM &_rRom ) {
		if ( _vRom.size() >= sizeof( LSN_NSF_HEADER ) ) {
			const LSN_NSF_HEADER * pnhHeader = reinterpret_cast<const LSN_NSF_HEADER *>(_vRom.data());
			if ( std::memcmp( pnhHeader->cNesmString, "NESM\x1A", sizeof( pnhHeader->cNesmString ) ) == 0 ) {
				size_t stDataSize = _vRom.size() - sizeof( LSN_NSF_HEADER );
				const uint8_t * pui8Data = _vRom.data() + sizeof( LSN_NSF_HEADER );

				_rRom.riInfo.ui16Mapper = uint16_t( -1 );
				_rRom.riInfo.ui16SubMapper = 0;
				_rRom.riInfo.mmMirroring = LSN_MM_VERTICAL;
				switch ( pnhHeader->GetTvSystem() ) {
					case LSN_NSF_TV_SYSTEM::LSN_NTS_PAL : {
						_rRom.riInfo.pmConsoleRegion = LSN_PM_PAL;
						break;
					}
					default : {
						_rRom.riInfo.pmConsoleRegion = LSN_PM_NTSC_M;
					}
				}
				_rRom.riInfo.ui32HeaderlessCrc = CCrc::GetCrc( pui8Data, stDataSize );
				_rRom.riInfo.mhMd5 = CMd5::Compute( _vRom.data(), _vRom.size() );
				_rRom.riInfo.mhHeaderlessMd5 = CMd5::Compute( pui8Data, stDataSize );

				_rRom.i32ChrRamSize = 8 * 1024;
				_rRom.i32SaveChrRamSize = 0;
				_rRom.i32WorkRamSize = 8 * 1024;
				_rRom.i32SaveRamSize = 0;

				uint32_t ui32PrgSize = uint32_t( stDataSize );
				uint32_t ui32ChrSize = 0;
				_rRom.vPrgRom.insert( _rRom.vPrgRom.end(), pui8Data, pui8Data + ui32PrgSize );
				pui8Data += ui32PrgSize;
				_rRom.vChrRom.insert( _rRom.vChrRom.end(), pui8Data, pui8Data + ui32ChrSize );

				for ( size_t I = 8; I--; ) {
					_rRom.riInfo.ui8BankValues[I] = pnhHeader->GetBankValue( uint8_t( I ) );
				}
				_rRom.riInfo.ui16LoadAddress = pnhHeader->GetLoadAddress();
				_rRom.riInfo.ui16InitAddress = pnhHeader->GetInitAddress();
				_rRom.riInfo.ui16PlayAddress = pnhHeader->GetPlayAddress();
				_rRom.riInfo.ui16NtscSpeed = pnhHeader->GetNtscSpeed();
				_rRom.riInfo.ui16PalSpeed = pnhHeader->GetPalSpeed();
				_rRom.riInfo.ui8TotalTracks = pnhHeader->GetTotalTracks();
				_rRom.riInfo.ui8StartingTrack = pnhHeader->GetStartingTrack();
				std::memcpy( _rRom.riInfo.cArtistName, pnhHeader->GetArtistName(), sizeof( _rRom.riInfo.cArtistName ) );
				std::memcpy( _rRom.riInfo.cCopyrightName, pnhHeader->GetCopyrightName(), sizeof( _rRom.riInfo.cCopyrightName ) );
				std::memcpy( _rRom.riInfo.cTrackName, pnhHeader->GetTrackName(), sizeof( _rRom.riInfo.cTrackName ) );

				// Padding.
				while ( _rRom.vPrgRom.size() & 0xFFF ) {
					_rRom.vPrgRom.push_back( 0 );
				}
				return true;
			}
		}
		if ( _vRom.size() >= sizeof( LSN_NES_HEADER ) ) {
			size_t stDataSize = _vRom.size() - sizeof( LSN_NES_HEADER );
			const uint8_t * pui8Data = _vRom.data() + sizeof( LSN_NES_HEADER );
			const LSN_NES_HEADER * pnhHeader = reinterpret_cast<const LSN_NES_HEADER *>(_vRom.data());
			_rRom.riInfo.ui16Mapper = pnhHeader->GetMapper();
			_rRom.riInfo.ui16SubMapper = pnhHeader->GetSubMapper();
			_rRom.riInfo.bNes20 = pnhHeader->GetHeaderVersion() == LSN_ROM_HEADER_VERSION::LSN_RHV_INES_2;
			_rRom.riInfo.mmMirroring = pnhHeader->GetMirrorMode();
			_rRom.riInfo.bHeaderMirrorBit = (pnhHeader->ui8Byte6 & 0x01) != 0;
			_rRom.riInfo.bBattery = pnhHeader->HasBattery();
			_rRom.riInfo.pmConsoleRegion = pnhHeader->GetGameRegion();
			_rRom.riInfo.ui32HeaderlessCrc = CCrc::GetCrc( pui8Data, stDataSize );
			_rRom.riInfo.mhMd5 = CMd5::Compute( _vRom.data(), _vRom.size() );
			_rRom.riInfo.mhHeaderlessMd5 = CMd5::Compute( pui8Data, stDataSize );

			_rRom.i32ChrRamSize = pnhHeader->GetChrRamSize();
			_rRom.i32SaveChrRamSize = pnhHeader->GetSaveChrRamSize();
			_rRom.i32WorkRamSize = pnhHeader->GetWorkRamSize();
			_rRom.i32SaveRamSize = pnhHeader->GetSaveRamSize();
				

			_rRom.vTrainerData.clear();
			if ( pnhHeader->HasTrainer() ) {
				if ( stDataSize < 512 ) { return false; }
				// Load trainer.
				_rRom.vTrainerData.assign( pui8Data, pui8Data + 512 );
				stDataSize -= 512;
				pui8Data += 512;
			}

			uint32_t ui32PrgSize = pnhHeader->GetPgmRomSize();
			uint32_t ui32ChrSize = pnhHeader->GetChrRomSize();
			if ( size_t( ui32PrgSize ) + size_t( ui32ChrSize ) > stDataSize ) { return false; }
			_rRom.vPrgRom.insert( _rRom.vPrgRom.end(), pui8Data, pui8Data + ui32PrgSize );
			pui8Data += ui32PrgSize;
			_rRom.vChrRom.insert( _rRom.vChrRom.end(), pui8Data, pui8Data + ui32ChrSize );

			return true;
		}
		return false;
	}

}	// namespace lsn
