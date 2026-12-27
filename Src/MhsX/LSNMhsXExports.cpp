/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Lets MHS X attach to BeesNES as a debugger.  On Windows, BeesNES exports the functions of the MHS X emulator interface
 *	(see MhsXEmulatorApi.h), which MHS X calls inside this process to view and edit the emulated memory, inspect the mappings of the
 *	busses, perform real bus accesses, and read and write the CPU's registers.
 *
 * The exports run on threads that MHS X creates, so they take the debug-access lock, which the emulation thread holds while it
 *	ticks and which is held while a ROM is loaded, closed, or reset.  Nothing that the exports touch changes while they hold it.
 */

#include "LSNMhsXExports.h"

#ifdef LSN_WINDOWS

#define MHSX_EMU_IMPLEMENTATION
#include "../BeesNES/LSNBeesNes.h"
#include "../Cpu/LSNCpu6502.h"
#include "MhsXEmulatorApi.h"

#include <algorithm>
#include <cstring>


namespace lsn {

	namespace {

		/** The kinds of regions BeesNES exposes. */
		enum LSN_EXPORT_REGION_KIND : uint8_t {
			LSN_RK_CPU_BUS,
			LSN_RK_PPU_BUS,
			LSN_RK_CPU_RAM,
			LSN_RK_PALETTE_RAM,
			LSN_RK_OAM,
			LSN_RK_PRG_ROM,
			LSN_RK_CHR_ROM,
			LSN_RK_CHR_RAM,
			LSN_RK_NAMETABLE_RAM,
			LSN_RK_TOTAL,
		};

		/** A region, as seen through the current system. */
		struct LSN_EXPORT_REGION {
			LSN_EXPORT_REGION_KIND						rkKind;							/**< What the region is. */
			uint64_t									ui64Size;						/**< The number of addresses (bytes) in the region. */
		};

		/** What an address of a bus reaches. */
		struct LSN_ADDR_INFO {
			uint32_t									ui32Flags = 0;					/**< MHSX_EMU_MEMORY_FLAGS values (0 if unmapped). */
			uint32_t									ui32Region = MHSX_EMU_NO_REGION;	/**< The region that holds the byte, or MHSX_EMU_NO_REGION. */
			uint64_t									ui64Backing = 0;				/**< The address of the byte in ui32Region. */
			const void *								pvKey0 = nullptr;				/**< Identifies the accessor when there is no backing region. */
			const void *								pvKey1 = nullptr;				/**< Identifies the accessor when there is no backing region. */
			const void *								pvKey2 = nullptr;				/**< Identifies the accessor when there is no backing region. */
		};

		/** The most regions BeesNES exposes. */
		constexpr size_t								LSN_MAX_REGIONS = LSN_RK_TOTAL;

		/** The size of the nametable RAM kept by the PPU bus ($2000-$2FFF of its address space). */
		constexpr uint64_t								LSN_NAMETABLE_RAM_SIZE = 0x1000;

		/** The size of the palette RAM. */
		constexpr uint64_t								LSN_PALETTE_RAM_SIZE = 0x20;

		/** The emulator whose memory the exports access.  Read and written only while holding the debug-access lock. */
		CBeesNes *										g_pbnEmulator = nullptr;

		/**
		 * Gets the current system, if a ROM is loaded.  Call only while holding the debug-access lock.
		 *
		 * \return Returns the current system, or nullptr if there is no emulator or no ROM is loaded.
		 */
		CSystemBase *									CurrentSystem() {
			if ( !g_pbnEmulator ) { return nullptr; }
			CSystemBase * psbSystem = g_pbnEmulator->GetSystem();
			if ( !psbSystem || !psbSystem->IsRomLoaded() ) { return nullptr; }
			return psbSystem;
		}

		/**
		 * Gets the CHR RAM of a system's cartridge.
		 *
		 * \param _psbSystem The system.
		 * \param _sSize Receives the size of the CHR RAM.
		 * \return Returns the CHR RAM, or nullptr if the cartridge has CHR ROM instead.
		 */
		uint8_t *										ChrRam( CSystemBase * _psbSystem, size_t &_sSize ) {
			_sSize = 0;
			if ( !_psbSystem ) { return nullptr; }
			const LSN_ROM * prRom = _psbSystem->GetRom();
			CMapperBase * pmbMapper = _psbSystem->Mapper();
			if ( !prRom || prRom->vChrRom.size() || !pmbMapper ) { return nullptr; }
			size_t sSize = 0;
			uint8_t * pui8Ram = pmbMapper->DebugChrRam( sSize );
			if ( !pui8Ram || !sSize ) { return nullptr; }
			_sSize = sSize;
			return pui8Ram;
		}

		/**
		 * Gathers the regions of a system.  The order never changes for a given game, so the indices stay stable while it is loaded.
		 *
		 * \param _psbSystem The system.
		 * \param _prRegions Receives up to LSN_MAX_REGIONS regions.
		 * \return Returns the number of regions written to _prRegions.
		 */
		size_t											GatherRegions( CSystemBase * _psbSystem, LSN_EXPORT_REGION * _prRegions ) {
			if ( !_psbSystem ) { return 0; }
			size_t sTotal = 0;
			_prRegions[sTotal++] = { LSN_RK_CPU_BUS, LSN_MEM_FULL_SIZE };
			if ( _psbSystem->PpuBus() ) {
				_prRegions[sTotal++] = { LSN_RK_PPU_BUS, LSN_PPU_MEM_FULL_SIZE };
			}
			_prRegions[sTotal++] = { LSN_RK_CPU_RAM, LSN_INTERNAL_RAM };
			if ( _psbSystem->PpuBus() ) {
				_prRegions[sTotal++] = { LSN_RK_PALETTE_RAM, LSN_PALETTE_RAM_SIZE };
			}
			if ( _psbSystem->Oam() ) {
				_prRegions[sTotal++] = { LSN_RK_OAM, _psbSystem->OamSize() };
			}
			const LSN_ROM * prRom = _psbSystem->GetRom();
			if ( prRom && prRom->vPrgRom.size() ) {
				_prRegions[sTotal++] = { LSN_RK_PRG_ROM, prRom->vPrgRom.size() };
			}
			if ( prRom && prRom->vChrRom.size() ) {
				_prRegions[sTotal++] = { LSN_RK_CHR_ROM, prRom->vChrRom.size() };
			}
			size_t sChrRam = 0;
			if ( ChrRam( _psbSystem, sChrRam ) ) {
				_prRegions[sTotal++] = { LSN_RK_CHR_RAM, sChrRam };
			}
			if ( _psbSystem->PpuBus() ) {
				_prRegions[sTotal++] = { LSN_RK_NAMETABLE_RAM, LSN_NAMETABLE_RAM_SIZE };
			}
			return sTotal;
		}

		/**
		 * Gets a region of the current system.  Call only while holding the debug-access lock.
		 *
		 * \param _ui32RegionIdx The index of the region.
		 * \param _rRegion Receives the region.
		 * \return Returns the current system if the region exists, otherwise nullptr.
		 */
		CSystemBase *									GetRegion( uint32_t _ui32RegionIdx, LSN_EXPORT_REGION &_rRegion ) {
			CSystemBase * psbSystem = CurrentSystem();
			if ( !psbSystem ) { return nullptr; }
			LSN_EXPORT_REGION rRegions[LSN_MAX_REGIONS];
			const size_t sTotal = GatherRegions( psbSystem, rRegions );
			if ( _ui32RegionIdx >= sTotal ) { return nullptr; }
			_rRegion = rRegions[_ui32RegionIdx];
			return psbSystem;
		}

		/**
		 * Gets the index of each kind of region of a system.
		 *
		 * \param _psbSystem The system.
		 * \param _pui32Indices Receives LSN_RK_TOTAL indices (MHSX_EMU_NO_REGION for the kinds the system does not have).
		 */
		void											RegionIndices( CSystemBase * _psbSystem, uint32_t * _pui32Indices ) {
			for ( size_t I = 0; I < LSN_RK_TOTAL; ++I ) { _pui32Indices[I] = MHSX_EMU_NO_REGION; }
			LSN_EXPORT_REGION rRegions[LSN_MAX_REGIONS];
			const size_t sTotal = GatherRegions( _psbSystem, rRegions );
			for ( size_t I = 0; I < sTotal; ++I ) { _pui32Indices[rRegions[I].rkKind] = uint32_t( I ); }
		}

		/**
		 * Clamps a transfer to the end of a region.
		 *
		 * \param _rRegion The region.
		 * \param _ui64Address The first address of the transfer.
		 * \param _ui64Total The requested number of bytes.
		 * \return Returns the number of bytes that can be transferred (0 if the address is outside the region).
		 */
		uint64_t										ClampToRegion( const LSN_EXPORT_REGION &_rRegion, uint64_t _ui64Address, uint64_t _ui64Total ) {
			if ( _ui64Address >= _rRegion.ui64Size ) { return 0; }
			return std::min( _ui64Total, _rRegion.ui64Size - _ui64Address );
		}

		/**
		 * Gets the flags of a kind of region.
		 *
		 * \param _rkKind The kind of region.
		 * \return Returns MHSX_EMU_MEMORY_FLAGS values.
		 */
		uint32_t										KindFlags( LSN_EXPORT_REGION_KIND _rkKind ) {
			switch ( _rkKind ) {
				case LSN_RK_CPU_BUS : { return MHSX_EMF_READ | MHSX_EMF_WRITE | MHSX_EMF_EXECUTE | MHSX_EMF_BUS | MHSX_EMF_VOLATILE; }
				case LSN_RK_PPU_BUS : { return MHSX_EMF_READ | MHSX_EMF_WRITE | MHSX_EMF_BUS | MHSX_EMF_VOLATILE; }
				case LSN_RK_CPU_RAM : { return MHSX_EMF_READ | MHSX_EMF_WRITE | MHSX_EMF_EXECUTE | MHSX_EMF_RAM | MHSX_EMF_PHYSICAL | MHSX_EMF_SCAN | MHSX_EMF_VOLATILE; }
				case LSN_RK_PALETTE_RAM : { return MHSX_EMF_READ | MHSX_EMF_WRITE | MHSX_EMF_RAM | MHSX_EMF_PHYSICAL | MHSX_EMF_VOLATILE; }
				case LSN_RK_OAM : { return MHSX_EMF_READ | MHSX_EMF_WRITE | MHSX_EMF_RAM | MHSX_EMF_PHYSICAL | MHSX_EMF_VOLATILE; }
				case LSN_RK_PRG_ROM : { return MHSX_EMF_READ | MHSX_EMF_ROM | MHSX_EMF_PHYSICAL | MHSX_EMF_EXECUTE; }
				case LSN_RK_CHR_ROM : { return MHSX_EMF_READ | MHSX_EMF_ROM | MHSX_EMF_PHYSICAL; }
				case LSN_RK_CHR_RAM : { return MHSX_EMF_READ | MHSX_EMF_WRITE | MHSX_EMF_RAM | MHSX_EMF_PHYSICAL | MHSX_EMF_VOLATILE; }
				case LSN_RK_NAMETABLE_RAM : { return MHSX_EMF_READ | MHSX_EMF_WRITE | MHSX_EMF_RAM | MHSX_EMF_PHYSICAL | MHSX_EMF_VOLATILE; }
				default : { return 0; }
			}
		}

		/**
		 * Reads part of a region.  Call only while holding the debug-access lock.
		 *
		 * \param _psbSystem The system.
		 * \param _rRegion The region.
		 * \param _ui64Address The first address, inside the region.
		 * \param _ui64Total The number of bytes, already clamped to the region.
		 * \param _pui8Dst Receives the bytes.
		 * \param _bReal If true, the busses are read as the CPU and PPU read them (with side effects); otherwise through their debug accessors.
		 * \return Returns the number of bytes read.
		 */
		uint64_t										ReadRegion( CSystemBase * _psbSystem, const LSN_EXPORT_REGION &_rRegion, uint64_t _ui64Address, uint64_t _ui64Total, uint8_t * _pui8Dst, bool _bReal ) {
			switch ( _rRegion.rkKind ) {
				case LSN_RK_CPU_BUS : {}						LSN_FALLTHROUGH
				case LSN_RK_CPU_RAM : {
					CCpuBus * pbBus = CSystemBase::CpuBus();
					for ( uint64_t I = 0; I < _ui64Total; ++I ) {
						const uint16_t ui16Addr = uint16_t( _ui64Address + I );
						_pui8Dst[I] = (_bReal && _rRegion.rkKind == LSN_RK_CPU_BUS) ? pbBus->Read( ui16Addr ) : pbBus->DebugRead( ui16Addr );
					}
					return _ui64Total;
				}
				case LSN_RK_PPU_BUS : {
					CPpuBus * pbBus = _psbSystem->PpuBus();
					if ( !pbBus ) { return 0; }
					for ( uint64_t I = 0; I < _ui64Total; ++I ) {
						const uint16_t ui16Addr = uint16_t( _ui64Address + I );
						if ( _bReal ) {
							pbBus->NotifyAddress( ui16Addr );
							_pui8Dst[I] = pbBus->Read( ui16Addr );
						}
						else { _pui8Dst[I] = pbBus->DebugRead( ui16Addr ); }
					}
					return _ui64Total;
				}
				case LSN_RK_PALETTE_RAM : {
					CPpuBus * pbBus = _psbSystem->PpuBus();
					if ( !pbBus ) { return 0; }
					for ( uint64_t I = 0; I < _ui64Total; ++I ) {
						_pui8Dst[I] = pbBus->DebugRead( uint16_t( LSN_PPU_PALETTE_MEMORY + _ui64Address + I ) );
					}
					return _ui64Total;
				}
				case LSN_RK_OAM : {
					const uint8_t * pui8Oam = _psbSystem->Oam();
					if ( !pui8Oam ) { return 0; }
					std::memcpy( _pui8Dst, pui8Oam + _ui64Address, size_t( _ui64Total ) );
					return _ui64Total;
				}
				case LSN_RK_PRG_ROM : {
					const LSN_ROM * prRom = _psbSystem->GetRom();
					if ( !prRom || _ui64Address + _ui64Total > prRom->vPrgRom.size() ) { return 0; }
					std::memcpy( _pui8Dst, prRom->vPrgRom.data() + _ui64Address, size_t( _ui64Total ) );
					return _ui64Total;
				}
				case LSN_RK_CHR_ROM : {
					const LSN_ROM * prRom = _psbSystem->GetRom();
					if ( !prRom || _ui64Address + _ui64Total > prRom->vChrRom.size() ) { return 0; }
					std::memcpy( _pui8Dst, prRom->vChrRom.data() + _ui64Address, size_t( _ui64Total ) );
					return _ui64Total;
				}
				case LSN_RK_CHR_RAM : {
					size_t sSize = 0;
					const uint8_t * pui8Ram = ChrRam( _psbSystem, sSize );
					if ( !pui8Ram || _ui64Address + _ui64Total > sSize ) { return 0; }
					std::memcpy( _pui8Dst, pui8Ram + _ui64Address, size_t( _ui64Total ) );
					return _ui64Total;
				}
				case LSN_RK_NAMETABLE_RAM : {
					CPpuBus * pbBus = _psbSystem->PpuBus();
					if ( !pbBus ) { return 0; }
					for ( uint64_t I = 0; I < _ui64Total; ++I ) {
						_pui8Dst[I] = pbBus->DBG_Inspect( uint16_t( LSN_PPU_NAMETABLES + _ui64Address + I ) );
					}
					return _ui64Total;
				}
				default : { return 0; }
			}
		}

		/**
		 * Writes part of a region.  ROM cannot be written.  Call only while holding the debug-access lock.
		 *
		 * \param _psbSystem The system.
		 * \param _rRegion The region.
		 * \param _ui64Address The first address, inside the region.
		 * \param _ui64Total The number of bytes, already clamped to the region.
		 * \param _pui8Src The bytes.
		 * \param _bReal If true, the busses are written as the CPU and PPU write them (with side effects); otherwise through their debug accessors.
		 * \return Returns the number of bytes written.
		 */
		uint64_t										WriteRegion( CSystemBase * _psbSystem, const LSN_EXPORT_REGION &_rRegion, uint64_t _ui64Address, uint64_t _ui64Total, const uint8_t * _pui8Src, bool _bReal ) {
			switch ( _rRegion.rkKind ) {
				case LSN_RK_CPU_BUS : {}						LSN_FALLTHROUGH
				case LSN_RK_CPU_RAM : {
					CCpuBus * pbBus = CSystemBase::CpuBus();
					for ( uint64_t I = 0; I < _ui64Total; ++I ) {
						const uint16_t ui16Addr = uint16_t( _ui64Address + I );
						if ( _bReal && _rRegion.rkKind == LSN_RK_CPU_BUS ) { pbBus->Write( ui16Addr, _pui8Src[I] ); }
						else { pbBus->DebugWrite( ui16Addr, _pui8Src[I] ); }
					}
					return _ui64Total;
				}
				case LSN_RK_PPU_BUS : {
					CPpuBus * pbBus = _psbSystem->PpuBus();
					if ( !pbBus ) { return 0; }
					for ( uint64_t I = 0; I < _ui64Total; ++I ) {
						const uint16_t ui16Addr = uint16_t( _ui64Address + I );
						if ( _bReal ) {
							pbBus->NotifyAddress( ui16Addr );
							pbBus->Write( ui16Addr, _pui8Src[I] );
						}
						else { pbBus->DebugWrite( ui16Addr, _pui8Src[I] ); }
					}
					return _ui64Total;
				}
				case LSN_RK_PALETTE_RAM : {
					CPpuBus * pbBus = _psbSystem->PpuBus();
					if ( !pbBus ) { return 0; }
					for ( uint64_t I = 0; I < _ui64Total; ++I ) {
						pbBus->DebugWrite( uint16_t( LSN_PPU_PALETTE_MEMORY + _ui64Address + I ), _pui8Src[I] );
					}
					return _ui64Total;
				}
				case LSN_RK_OAM : {
					uint8_t * pui8Oam = _psbSystem->Oam();
					if ( !pui8Oam ) { return 0; }
					std::memcpy( pui8Oam + _ui64Address, _pui8Src, size_t( _ui64Total ) );
					return _ui64Total;
				}
				case LSN_RK_CHR_RAM : {
					size_t sSize = 0;
					uint8_t * pui8Ram = ChrRam( _psbSystem, sSize );
					if ( !pui8Ram || _ui64Address + _ui64Total > sSize ) { return 0; }
					std::memcpy( pui8Ram + _ui64Address, _pui8Src, size_t( _ui64Total ) );
					return _ui64Total;
				}
				case LSN_RK_NAMETABLE_RAM : {
					CPpuBus * pbBus = _psbSystem->PpuBus();
					if ( !pbBus ) { return 0; }
					for ( uint64_t I = 0; I < _ui64Total; ++I ) {
						pbBus->DBG_Write( uint16_t( LSN_PPU_NAMETABLES + _ui64Address + I ), _pui8Src[I] );
					}
					return _ui64Total;
				}
				default : { return 0; }
			}
		}

		/**
		 * Describes what an address of the CPU bus reaches.  Call only while holding the debug-access lock.
		 *
		 * \param _psbSystem The system.
		 * \param _pui32Indices The index of each kind of region (see RegionIndices()).
		 * \param _ui16Address The address.
		 * \param _aiInfo Receives the description.
		 */
		void											CpuAddressInfo( CSystemBase * _psbSystem, const uint32_t * _pui32Indices, uint16_t _ui16Address, LSN_ADDR_INFO &_aiInfo ) {
			const CCpuBus::LSN_ADDR_ACCESSOR & aaAcc = CSystemBase::CpuBus()->GetDebugAccessor( _ui16Address );
			_aiInfo = LSN_ADDR_INFO();
			_aiInfo.pvKey0 = reinterpret_cast<const void *>(aaAcc.pfReader);
			_aiInfo.pvKey1 = aaAcc.pvReaderParm0;
			_aiInfo.pvKey2 = reinterpret_cast<const void *>(aaAcc.pfWriter);
			const bool bReads = aaAcc.pfReader != &CCpuBus::NoRead;
			const bool bWrites = aaAcc.pfWriter != &CCpuBus::NoWrite;
			if ( aaAcc.pfReader == &CCpuBus::StdRead && aaAcc.ui16ReaderParm1 < LSN_INTERNAL_RAM ) {
				_aiInfo.ui32Flags = KindFlags( LSN_RK_CPU_RAM ) & ~uint32_t( MHSX_EMF_PHYSICAL | MHSX_EMF_SCAN );
				_aiInfo.ui32Region = _pui32Indices[LSN_RK_CPU_RAM];
				_aiInfo.ui64Backing = aaAcc.ui16ReaderParm1;
				return;
			}
			size_t sOffset = 0;
			const CMapperBase * pmbMapper = _psbSystem->Mapper();
			const bool bPrg = CMapperBase::DebugPrgOffset( aaAcc.pfReader, aaAcc.pvReaderParm0, aaAcc.ui16ReaderParm1, sOffset ) ||
				(pmbMapper && aaAcc.pvReaderParm0 == pmbMapper && pmbMapper->DebugResolvePrgRead( aaAcc.pfReader, aaAcc.ui16ReaderParm1, sOffset ));
			const LSN_ROM * prRom = _psbSystem->GetRom();
			if ( bPrg && prRom && sOffset < prRom->vPrgRom.size() && _pui32Indices[LSN_RK_PRG_ROM] != MHSX_EMU_NO_REGION ) {
				_aiInfo.ui32Flags = MHSX_EMF_READ | MHSX_EMF_EXECUTE | MHSX_EMF_ROM;
				_aiInfo.ui32Region = _pui32Indices[LSN_RK_PRG_ROM];
				_aiInfo.ui64Backing = sOffset;
				return;
			}
			if ( !bReads && !bWrites ) { return; }
			if ( _ui16Address < 0x4020 ) {
				_aiInfo.ui32Flags = MHSX_EMF_IO | MHSX_EMF_VOLATILE | (bReads ? MHSX_EMF_READ : 0) | (bWrites ? MHSX_EMF_WRITE : 0);
				return;
			}
			_aiInfo.ui32Flags = MHSX_EMF_EXECUTE | MHSX_EMF_VOLATILE | (bReads ? MHSX_EMF_READ : 0) | (bWrites ? MHSX_EMF_WRITE : 0);
		}

		/**
		 * Describes what an address of the PPU bus reaches.  Call only while holding the debug-access lock.
		 *
		 * \param _psbSystem The system.
		 * \param _pui32Indices The index of each kind of region (see RegionIndices()).
		 * \param _ui16Address The address.
		 * \param _aiInfo Receives the description.
		 */
		void											PpuAddressInfo( CSystemBase * _psbSystem, const uint32_t * _pui32Indices, uint16_t _ui16Address, LSN_ADDR_INFO &_aiInfo ) {
			_aiInfo = LSN_ADDR_INFO();
			CPpuBus * pbBus = _psbSystem->PpuBus();
			if ( !pbBus ) { return; }
			_ui16Address &= (LSN_PPU_MEM_FULL_SIZE - 1);
			if ( _ui16Address >= LSN_PPU_PALETTE_MEMORY ) {
				_aiInfo.ui32Flags = KindFlags( LSN_RK_PALETTE_RAM ) & ~uint32_t( MHSX_EMF_PHYSICAL );
				_aiInfo.ui32Region = _pui32Indices[LSN_RK_PALETTE_RAM];
				_aiInfo.ui64Backing = (_ui16Address - LSN_PPU_PALETTE_MEMORY) % LSN_PALETTE_RAM_SIZE;
				return;
			}
			const CPpuBus::LSN_ADDR_ACCESSOR & aaAcc = pbBus->GetDebugAccessor( _ui16Address );
			_aiInfo.pvKey0 = reinterpret_cast<const void *>(aaAcc.pfReader);
			_aiInfo.pvKey1 = aaAcc.pvReaderParm0;
			_aiInfo.pvKey2 = reinterpret_cast<const void *>(aaAcc.pfWriter);
			const bool bReads = aaAcc.pfReader != &CPpuBus::NoRead;
			const bool bWrites = aaAcc.pfWriter != &CPpuBus::NoWrite;
			size_t sOffset = 0;
			const CMapperBase * pmbMapper = _psbSystem->Mapper();
			const bool bChr = _ui16Address < LSN_PPU_NAMETABLES &&
				(CMapperBase::DebugChrOffset( aaAcc.pfReader, aaAcc.pvReaderParm0, aaAcc.ui16ReaderParm1, sOffset ) ||
				(pmbMapper && aaAcc.pvReaderParm0 == pmbMapper && pmbMapper->DebugResolveChrRead( aaAcc.pfReader, aaAcc.ui16ReaderParm1, sOffset )));
			if ( bChr ) {
				const LSN_EXPORT_REGION_KIND rkKind = (_pui32Indices[LSN_RK_CHR_ROM] != MHSX_EMU_NO_REGION) ? LSN_RK_CHR_ROM : LSN_RK_CHR_RAM;
				const LSN_ROM * prRom = _psbSystem->GetRom();
				size_t sChrSize = 0;
				if ( rkKind == LSN_RK_CHR_ROM ) { sChrSize = prRom ? prRom->vChrRom.size() : 0; }
				else { ChrRam( _psbSystem, sChrSize ); }
				if ( _pui32Indices[rkKind] != MHSX_EMU_NO_REGION && sOffset < sChrSize ) {
					_aiInfo.ui32Flags = KindFlags( rkKind ) & ~uint32_t( MHSX_EMF_PHYSICAL );
					if ( rkKind == LSN_RK_CHR_RAM && !bWrites ) { _aiInfo.ui32Flags &= ~uint32_t( MHSX_EMF_WRITE ); }
					_aiInfo.ui32Region = _pui32Indices[rkKind];
					_aiInfo.ui64Backing = sOffset;
					return;
				}
			}
			uint16_t ui16Ram = 0;
			bool bRam = false;
			if ( aaAcc.pfReader == &CPpuBus::StdRead ) {
				ui16Ram = aaAcc.ui16ReaderParm1;
				bRam = true;
			}
			else { bRam = CMapperBase::DebugNametableAddress( aaAcc.pfReader, aaAcc.pvReaderParm0, aaAcc.ui16ReaderParm1, ui16Ram ); }
			if ( bRam && ui16Ram >= LSN_PPU_NAMETABLES && uint64_t( ui16Ram - LSN_PPU_NAMETABLES ) < LSN_NAMETABLE_RAM_SIZE && _pui32Indices[LSN_RK_NAMETABLE_RAM] != MHSX_EMU_NO_REGION ) {
				_aiInfo.ui32Flags = KindFlags( LSN_RK_NAMETABLE_RAM ) & ~uint32_t( MHSX_EMF_PHYSICAL );
				_aiInfo.ui32Region = _pui32Indices[LSN_RK_NAMETABLE_RAM];
				_aiInfo.ui64Backing = uint64_t( ui16Ram - LSN_PPU_NAMETABLES );
				return;
			}
			if ( !bReads && !bWrites ) { return; }
			_aiInfo.ui32Flags = MHSX_EMF_VOLATILE | (bReads ? MHSX_EMF_READ : 0) | (bWrites ? MHSX_EMF_WRITE : 0);
		}

		/**
		 * Determines whether an address continues the span of the address before it.
		 *
		 * \param _aiPrev The description of the address before.
		 * \param _aiNext The description of the address.
		 * \return Returns true if both have the same properties and, if they have backing, consecutive backing addresses.
		 */
		bool											Continues( const LSN_ADDR_INFO &_aiPrev, const LSN_ADDR_INFO &_aiNext ) {
			if ( _aiPrev.ui32Flags != _aiNext.ui32Flags || _aiPrev.ui32Region != _aiNext.ui32Region ) { return false; }
			if ( _aiPrev.ui32Region != MHSX_EMU_NO_REGION ) { return _aiPrev.ui64Backing + 1 == _aiNext.ui64Backing; }
			return _aiPrev.pvKey0 == _aiNext.pvKey0 && _aiPrev.pvKey1 == _aiNext.pvKey1 && _aiPrev.pvKey2 == _aiNext.pvKey2;
		}

		/**
		 * Mixes a value into a hash.
		 *
		 * \param _ui64Hash The hash to update.
		 * \param _ui64Value The value.
		 */
		inline void										Mix( uint64_t &_ui64Hash, uint64_t _ui64Value ) {
			_ui64Hash ^= _ui64Value + 0x9E3779B97F4A7C15ULL + (_ui64Hash << 6) + (_ui64Hash >> 2);
		}

		/**
		 * Mixes the debug accessors of a bus into a hash.
		 *
		 * \param _ui64Hash The hash to update.
		 * \param _bBus The bus.
		 * \tparam _tBus The type of the bus.
		 */
		template <typename _tBus>
		void											MixBus( uint64_t &_ui64Hash, const _tBus &_bBus ) {
			for ( uint32_t I = 0; I < _bBus.Size(); ++I ) {
				const typename _tBus::LSN_ADDR_ACCESSOR & aaAcc = _bBus.GetDebugAccessor( uint16_t( I ) );
				Mix( _ui64Hash, uint64_t( reinterpret_cast<uintptr_t>(aaAcc.pfReader) ) );
				Mix( _ui64Hash, uint64_t( reinterpret_cast<uintptr_t>(aaAcc.pvReaderParm0) ) );
				Mix( _ui64Hash, uint64_t( reinterpret_cast<uintptr_t>(aaAcc.pfWriter) ) );
				Mix( _ui64Hash, uint64_t( reinterpret_cast<uintptr_t>(aaAcc.pvWriterParm0) ) );
				Mix( _ui64Hash, (uint64_t( aaAcc.ui16ReaderParm1 ) << 16) | aaAcc.ui16WriterParm1 );
			}
		}

		/**
		 * Gets the CPU of the current system for a processor index.  Call only while holding the debug-access lock.
		 *
		 * \param _ui32ProcessorIdx The processor.
		 * \return Returns the CPU, or nullptr if the processor does not exist.
		 */
		CCpu6502 *										GetCpu( uint32_t _ui32ProcessorIdx ) {
			if ( _ui32ProcessorIdx != 0 ) { return nullptr; }
			CSystemBase * psbSystem = CurrentSystem();
			return psbSystem ? psbSystem->Cpu6502() : nullptr;
		}

		/**
		 * Finds a register by name (case-insensitive): A, X, Y, SP (or S), P, or PC.
		 *
		 * \param _pcName The NUL-terminated name.
		 * \param _drRegister Receives the register.
		 * \return Returns true if the name is a register.
		 */
		bool											FindRegister( const char * _pcName, CCpu6502::LSN_DEBUG_REGISTERS &_drRegister ) {
			if ( !_pcName ) { return false; }
			char szName[4] = {};
			size_t sLen = 0;
			for ( ; _pcName[sLen]; ++sLen ) {
				if ( sLen >= 3 ) { return false; }
				const char cC = _pcName[sLen];
				szName[sLen] = (cC >= 'a' && cC <= 'z') ? char( cC - 'a' + 'A' ) : cC;
			}
			struct LSN_NAME {
				const char *							pcName;
				CCpu6502::LSN_DEBUG_REGISTERS			drRegister;
			};
			static const LSN_NAME nNames[] = {
				{ "A", CCpu6502::LSN_DR_A },
				{ "X", CCpu6502::LSN_DR_X },
				{ "Y", CCpu6502::LSN_DR_Y },
				{ "SP", CCpu6502::LSN_DR_S },
				{ "S", CCpu6502::LSN_DR_S },
				{ "P", CCpu6502::LSN_DR_P },
				{ "PC", CCpu6502::LSN_DR_PC },
			};
			for ( const auto & nName : nNames ) {
				if ( std::strcmp( szName, nName.pcName ) == 0 ) {
					_drRegister = nName.drRegister;
					return true;
				}
			}
			return false;
		}

	}	// namespace

	// == Functions.
	/**
	 * Sets the emulator whose memory the exports access.  Call with nullptr before the emulator is destroyed.
	 *
	 * \param _pbnEmulator The emulator, or nullptr.
	 */
	void CMhsXExports::SetEmulator( CBeesNes * _pbnEmulator ) {
		LSN_DEBUG_LOCK dlLock;
		g_pbnEmulator = _pbnEmulator;
	}

}	// namespace lsn


/**
 * Reads emulated memory without side effects (through the debug accessors of the busses).
 *
 * \param _ui32RegionIdx The region.
 * \param _ui64Address The first address to read.
 * \param _ui64Total The number of bytes requested.
 * \param _pvDst The buffer that receives the bytes.
 * \return Returns the number of bytes read.
 */
MHSX_EMU_API uint64_t MHSX_EMU_CALL ReadEmulatedMemory( uint32_t _ui32RegionIdx, uint64_t _ui64Address, uint64_t _ui64Total, void * _pvDst ) {
	if ( !_pvDst || !_ui64Total ) { return 0; }
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	lsn::LSN_EXPORT_REGION rRegion;
	lsn::CSystemBase * psbSystem = lsn::GetRegion( _ui32RegionIdx, rRegion );
	if ( !psbSystem ) { return 0; }
	const uint64_t ui64Total = lsn::ClampToRegion( rRegion, _ui64Address, _ui64Total );
	if ( !ui64Total ) { return 0; }
	return lsn::ReadRegion( psbSystem, rRegion, _ui64Address, ui64Total, static_cast<uint8_t *>(_pvDst), false );
}

/**
 * Writes emulated memory as a debugger modification (through the debug accessors of the busses).  ROM cannot be written.
 *
 * \param _ui32RegionIdx The region.
 * \param _ui64Address The first address to write.
 * \param _ui64Total The number of bytes to write.
 * \param _pvSrc The bytes to write.
 * \return Returns the number of bytes written.
 */
MHSX_EMU_API uint64_t MHSX_EMU_CALL WriteEmulatedMemory( uint32_t _ui32RegionIdx, uint64_t _ui64Address, uint64_t _ui64Total, const void * _pvSrc ) {
	if ( !_pvSrc || !_ui64Total ) { return 0; }
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	lsn::LSN_EXPORT_REGION rRegion;
	lsn::CSystemBase * psbSystem = lsn::GetRegion( _ui32RegionIdx, rRegion );
	if ( !psbSystem ) { return 0; }
	const uint64_t ui64Total = lsn::ClampToRegion( rRegion, _ui64Address, _ui64Total );
	if ( !ui64Total ) { return 0; }
	return lsn::WriteRegion( psbSystem, rRegion, _ui64Address, ui64Total, static_cast<const uint8_t *>(_pvSrc), false );
}

/**
 * Gets the number of regions.
 *
 * \return Returns the number of regions, or 0 if no ROM is loaded.
 */
MHSX_EMU_API uint32_t MHSX_EMU_CALL TotalMemoryRegions( void ) {
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	lsn::LSN_EXPORT_REGION rRegions[lsn::LSN_MAX_REGIONS];
	return uint32_t( lsn::GatherRegions( lsn::CurrentSystem(), rRegions ) );
}

/**
 * Gets the inclusive bounds of a region.
 *
 * \param _ui32RegionIdx The region.
 * \param _pui64FirstAddress Receives the first address.
 * \param _pui64LastAddress Receives the last address.
 * \return Returns nonzero if the bounds were written.
 */
MHSX_EMU_API uint32_t MHSX_EMU_CALL GetEmulatedMemoryRange( uint32_t _ui32RegionIdx, uint64_t * _pui64FirstAddress, uint64_t * _pui64LastAddress ) {
	if ( !_pui64FirstAddress || !_pui64LastAddress ) { return 0; }
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	lsn::LSN_EXPORT_REGION rRegion;
	if ( !lsn::GetRegion( _ui32RegionIdx, rRegion ) || !rRegion.ui64Size ) { return 0; }
	(*_pui64FirstAddress) = 0;
	(*_pui64LastAddress) = rRegion.ui64Size - 1;
	return 1;
}

/**
 * Gets the display name of a region.
 *
 * \param _ui32RegionIdx The region.
 * \return Returns a static UTF-8 string, or NULL for an invalid region.
 */
MHSX_EMU_API const char * MHSX_EMU_CALL GetEmulatedMemoryRegionName( uint32_t _ui32RegionIdx ) {
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return nullptr; }
	lsn::LSN_EXPORT_REGION rRegion;
	if ( !lsn::GetRegion( _ui32RegionIdx, rRegion ) ) { return nullptr; }
	switch ( rRegion.rkKind ) {
		case lsn::LSN_RK_CPU_BUS : { return "CPU Bus"; }
		case lsn::LSN_RK_PPU_BUS : { return "PPU Bus"; }
		case lsn::LSN_RK_CPU_RAM : { return "CPU RAM"; }
		case lsn::LSN_RK_PALETTE_RAM : { return "Palette RAM"; }
		case lsn::LSN_RK_OAM : { return "OAM"; }
		case lsn::LSN_RK_PRG_ROM : { return "PRG-ROM"; }
		case lsn::LSN_RK_CHR_ROM : { return "CHR-ROM"; }
		case lsn::LSN_RK_CHR_RAM : { return "CHR-RAM"; }
		case lsn::LSN_RK_NAMETABLE_RAM : { return "Nametable RAM"; }
		default : { return nullptr; }
	}
}

/**
 * Gets the capabilities of a region.
 *
 * \param _ui32RegionIdx The region.
 * \return Returns MHSX_EMU_MEMORY_FLAGS values, or 0 for an invalid region.
 */
MHSX_EMU_API uint32_t MHSX_EMU_CALL GetEmulatedMemoryRegionFlags( uint32_t _ui32RegionIdx ) {
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	lsn::LSN_EXPORT_REGION rRegion;
	if ( !lsn::GetRegion( _ui32RegionIdx, rRegion ) ) { return 0; }
	return lsn::KindFlags( rRegion.rkKind );
}

/**
 * Gets the number of bits in one native address unit of a region.  Every region of the NES is byte-addressed.
 *
 * \param _ui32RegionIdx The region.
 * \return Returns 8, or 0 for an invalid region.
 */
MHSX_EMU_API uint32_t MHSX_EMU_CALL GetEmulatedMemoryAddressUnitBits( uint32_t _ui32RegionIdx ) {
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	lsn::LSN_EXPORT_REGION rRegion;
	if ( !lsn::GetRegion( _ui32RegionIdx, rRegion ) ) { return 0; }
	return 8;
}

/**
 * Describes the span containing an address.  On the busses, a span is a run of addresses that reach consecutive bytes of one region
 *	(CPU RAM, PRG-ROM through the current banks, CHR, nametable RAM through the current mirroring, or palette RAM), or a run of addresses
 *	handled the same way when they reach no region (registers, open bus, and cartridge hardware that BeesNES cannot describe).  The other
 *	regions are each a single span backed by themselves.
 *
 * \param _ui32RegionIdx The region.
 * \param _ui64Address The address to describe.
 * \param _psSpan Receives the description.
 * \return Returns nonzero if _psSpan was filled.
 */
MHSX_EMU_API uint32_t MHSX_EMU_CALL QueryEmulatedMemory( uint32_t _ui32RegionIdx, uint64_t _ui64Address, MHSX_EMU_MEMORY_SPAN * _psSpan ) {
	if ( !_psSpan || _psSpan->ui32StructSize < sizeof( MHSX_EMU_MEMORY_SPAN ) ) { return 0; }
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	lsn::LSN_EXPORT_REGION rRegion;
	lsn::CSystemBase * psbSystem = lsn::GetRegion( _ui32RegionIdx, rRegion );
	if ( !psbSystem || _ui64Address >= rRegion.ui64Size ) { return 0; }
	const uint32_t ui32Size = _psSpan->ui32StructSize;
	MHSX_EMU_MEMORY_SPAN sSpan = {};
	sSpan.ui32StructSize = ui32Size;
	if ( rRegion.rkKind != lsn::LSN_RK_CPU_BUS && rRegion.rkKind != lsn::LSN_RK_PPU_BUS ) {
		sSpan.ui32Flags = lsn::KindFlags( rRegion.rkKind );
		sSpan.ui64FirstAddress = 0;
		sSpan.ui64LastAddress = rRegion.ui64Size - 1;
		sSpan.ui32BackingRegion = _ui32RegionIdx;
		sSpan.ui64BackingAddress = 0;
		std::memcpy( _psSpan, &sSpan, sizeof( sSpan ) );
		return 1;
	}
	uint32_t ui32Indices[lsn::LSN_RK_TOTAL];
	lsn::RegionIndices( psbSystem, ui32Indices );
	const bool bCpu = rRegion.rkKind == lsn::LSN_RK_CPU_BUS;
	auto fInfo = [&]( uint64_t _ui64Addr, lsn::LSN_ADDR_INFO &_aiInfo ) {
		if ( bCpu ) { lsn::CpuAddressInfo( psbSystem, ui32Indices, uint16_t( _ui64Addr ), _aiInfo ); }
		else { lsn::PpuAddressInfo( psbSystem, ui32Indices, uint16_t( _ui64Addr ), _aiInfo ); }
	};
	lsn::LSN_ADDR_INFO aiHere, aiPrev, aiNext;
	fInfo( _ui64Address, aiHere );
	uint64_t ui64First = _ui64Address;
	lsn::LSN_ADDR_INFO aiCur = aiHere;
	while ( ui64First > 0 ) {
		fInfo( ui64First - 1, aiPrev );
		if ( !lsn::Continues( aiPrev, aiCur ) ) { break; }
		aiCur = aiPrev;
		--ui64First;
	}
	uint64_t ui64Last = _ui64Address;
	aiCur = aiHere;
	while ( ui64Last + 1 < rRegion.ui64Size ) {
		fInfo( ui64Last + 1, aiNext );
		if ( !lsn::Continues( aiCur, aiNext ) ) { break; }
		aiCur = aiNext;
		++ui64Last;
	}
	sSpan.ui32Flags = aiHere.ui32Flags;
	sSpan.ui64FirstAddress = ui64First;
	sSpan.ui64LastAddress = ui64Last;
	sSpan.ui32BackingRegion = aiHere.ui32Region;
	sSpan.ui64BackingAddress = (aiHere.ui32Region != MHSX_EMU_NO_REGION) ? (aiHere.ui64Backing - (_ui64Address - ui64First)) : 0;
	std::memcpy( _psSpan, &sSpan, sizeof( sSpan ) );
	return 1;
}

/**
 * Gets a counter that changes whenever the mappings or the regions change (bank switches, mirroring changes, games being loaded or closed).
 *	It is a hash of the regions, of the banking state of the mapper, and of the debug accessors of both busses, so it does not change when
 *	only memory values change.
 *
 * \return Returns an opaque value compared only for equality.
 */
MHSX_EMU_API uint64_t MHSX_EMU_CALL GetEmulatedMemoryMapGeneration( void ) {
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	lsn::CSystemBase * psbSystem = lsn::CurrentSystem();
	if ( !psbSystem ) { return 0; }
	uint64_t ui64Hash = 0x84222325CBF29CE4ULL;
	lsn::Mix( ui64Hash, uint64_t( reinterpret_cast<uintptr_t>(psbSystem) ) );
	lsn::LSN_EXPORT_REGION rRegions[lsn::LSN_MAX_REGIONS];
	const size_t sTotal = lsn::GatherRegions( psbSystem, rRegions );
	for ( size_t I = 0; I < sTotal; ++I ) {
		lsn::Mix( ui64Hash, rRegions[I].rkKind );
		lsn::Mix( ui64Hash, rRegions[I].ui64Size );
	}
	const lsn::LSN_ROM * prRom = psbSystem->GetRom();
	if ( prRom ) {
		lsn::Mix( ui64Hash, uint64_t( reinterpret_cast<uintptr_t>(prRom->vPrgRom.data()) ) );
		lsn::Mix( ui64Hash, uint64_t( reinterpret_cast<uintptr_t>(prRom->vChrRom.data()) ) );
	}
	lsn::CMapperBase * pmbMapper = psbSystem->Mapper();
	if ( pmbMapper ) {
		lsn::Mix( ui64Hash, uint64_t( reinterpret_cast<uintptr_t>(pmbMapper) ) );
		lsn::Mix( ui64Hash, pmbMapper->DebugBankHash() );
	}
	lsn::MixBus( ui64Hash, (*lsn::CSystemBase::CpuBus()) );
	if ( psbSystem->PpuBus() ) { lsn::MixBus( ui64Hash, (*psbSystem->PpuBus()) ); }
	return ui64Hash;
}

/**
 * Reads the busses as the CPU and PPU read them, including side effects (acknowledged registers, advanced VRAM addresses, mapper latches,
 *	and so on).  The regions that are not busses have no side effects and are read as ReadEmulatedMemory() reads them.
 *
 * \param _ui32RegionIdx The region.
 * \param _ui64Address The first address to read.
 * \param _ui64Total The number of bytes requested.
 * \param _pvDst The buffer that receives the bytes.
 * \return Returns the number of bytes read.
 */
MHSX_EMU_API uint64_t MHSX_EMU_CALL ReadEmulatedBus( uint32_t _ui32RegionIdx, uint64_t _ui64Address, uint64_t _ui64Total, void * _pvDst ) {
	if ( !_pvDst || !_ui64Total ) { return 0; }
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	lsn::LSN_EXPORT_REGION rRegion;
	lsn::CSystemBase * psbSystem = lsn::GetRegion( _ui32RegionIdx, rRegion );
	if ( !psbSystem ) { return 0; }
	const uint64_t ui64Total = lsn::ClampToRegion( rRegion, _ui64Address, _ui64Total );
	if ( !ui64Total ) { return 0; }
	return lsn::ReadRegion( psbSystem, rRegion, _ui64Address, ui64Total, static_cast<uint8_t *>(_pvDst), true );
}

/**
 * Writes the busses as the CPU and PPU write them, including side effects (register writes, DMA, mapper registers, and so on).  The regions
 *	that are not busses have no side effects and are written as WriteEmulatedMemory() writes them.
 *
 * \param _ui32RegionIdx The region.
 * \param _ui64Address The first address to write.
 * \param _ui64Total The number of bytes to write.
 * \param _pvSrc The bytes to write.
 * \return Returns the number of bytes written.
 */
MHSX_EMU_API uint64_t MHSX_EMU_CALL WriteEmulatedBus( uint32_t _ui32RegionIdx, uint64_t _ui64Address, uint64_t _ui64Total, const void * _pvSrc ) {
	if ( !_pvSrc || !_ui64Total ) { return 0; }
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	lsn::LSN_EXPORT_REGION rRegion;
	lsn::CSystemBase * psbSystem = lsn::GetRegion( _ui32RegionIdx, rRegion );
	if ( !psbSystem ) { return 0; }
	const uint64_t ui64Total = lsn::ClampToRegion( rRegion, _ui64Address, _ui64Total );
	if ( !ui64Total ) { return 0; }
	return lsn::WriteRegion( psbSystem, rRegion, _ui64Address, ui64Total, static_cast<const uint8_t *>(_pvSrc), true );
}

/**
 * Gets the number of programmable guest processors.  The NES has one: its 6502-based CPU.
 *
 * \return Returns 1 while a ROM is loaded, otherwise 0.
 */
MHSX_EMU_API uint32_t MHSX_EMU_CALL TotalEmulatedProcessors( void ) {
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	return lsn::GetCpu( 0 ) ? 1 : 0;
}

/**
 * Gets the instruction set of a processor.
 *
 * \param _ui32ProcessorIdx The processor.
 * \return Returns "6502" (the 2A03 family is an NMOS 6502 without decimal arithmetic), or NULL for an invalid processor.
 */
MHSX_EMU_API const char * MHSX_EMU_CALL GetEmulatedProcessorType( uint32_t _ui32ProcessorIdx ) {
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return nullptr; }
	return lsn::GetCpu( _ui32ProcessorIdx ) ? "6502" : nullptr;
}

/**
 * Gets the display name of a processor (the CPU of the emulated console, such as the Ricoh 2A03 or 2A07).
 *
 * \param _ui32ProcessorIdx The processor.
 * \return Returns a static UTF-8 string, or NULL for an invalid processor.
 */
MHSX_EMU_API const char * MHSX_EMU_CALL GetEmulatedProcessorName( uint32_t _ui32ProcessorIdx ) {
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return nullptr; }
	if ( !lsn::GetCpu( _ui32ProcessorIdx ) ) { return nullptr; }
	lsn::CSystemBase * psbSystem = lsn::CurrentSystem();
	const char * pcName = psbSystem ? psbSystem->CpuName() : nullptr;
	return pcName ? pcName : "6502";
}

/**
 * Gets the region from which a processor fetches its instructions.
 *
 * \param _ui32ProcessorIdx The processor.
 * \return Returns the index of the CPU Bus region, or MHSX_EMU_NO_REGION for an invalid processor.
 */
MHSX_EMU_API uint32_t MHSX_EMU_CALL GetEmulatedProcessorMemoryRegion( uint32_t _ui32ProcessorIdx ) {
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return MHSX_EMU_NO_REGION; }
	if ( !lsn::GetCpu( _ui32ProcessorIdx ) ) { return MHSX_EMU_NO_REGION; }
	uint32_t ui32Indices[lsn::LSN_RK_TOTAL];
	lsn::RegionIndices( lsn::CurrentSystem(), ui32Indices );
	return ui32Indices[lsn::LSN_RK_CPU_BUS];
}

/**
 * Reads a register of the CPU: A, X, Y, SP (or S), P, or PC (names are not case-sensitive).  Between instructions the values are exact;
 *	in the middle of an instruction they are the values the CPU holds at that cycle.
 *
 * \param _ui32ProcessorIdx The processor.
 * \param _pcRegisterName The NUL-terminated UTF-8 register name.
 * \param _pui64Value Receives the value.
 * \return Returns nonzero if the register was read.
 */
MHSX_EMU_API uint32_t MHSX_EMU_CALL ReadEmulatedRegister( uint32_t _ui32ProcessorIdx, const char * _pcRegisterName, uint64_t * _pui64Value ) {
	if ( !_pui64Value ) { return 0; }
	lsn::CCpu6502::LSN_DEBUG_REGISTERS drRegister;
	if ( !lsn::FindRegister( _pcRegisterName, drRegister ) ) { return 0; }
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	lsn::CCpu6502 * pcCpu = lsn::GetCpu( _ui32ProcessorIdx );
	if ( !pcCpu ) { return 0; }
	uint64_t ui64Value = 0;
	if ( !pcCpu->DebugReadRegister( drRegister, ui64Value ) ) { return 0; }
	(*_pui64Value) = ui64Value;
	return 1;
}

/**
 * Describes the instruction the CPU is executing, most importantly its address (PC when its opcode was fetched), since PC itself is
 *	reported as it is on the current cycle.
 *
 * \param _ui32ProcessorIdx The processor.
 * \param _pisState Receives the description.  The caller sets ui32StructSize.
 * \return Returns nonzero if _pisState was filled.
 */
MHSX_EMU_API uint32_t MHSX_EMU_CALL QueryEmulatedInstruction( uint32_t _ui32ProcessorIdx, MHSX_EMU_INSTRUCTION_STATE * _pisState ) {
	if ( !_pisState || _pisState->ui32StructSize < sizeof( MHSX_EMU_INSTRUCTION_STATE ) ) { return 0; }
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	lsn::CCpu6502 * pcCpu = lsn::GetCpu( _ui32ProcessorIdx );
	if ( !pcCpu ) { return 0; }
	lsn::CCpu6502::LSN_DEBUG_INSTRUCTION diInstr;
	pcCpu->DebugReadInstruction( diInstr );
	uint64_t ui64Pc = 0;
	if ( !pcCpu->DebugReadRegister( lsn::CCpu6502::LSN_DR_PC, ui64Pc ) ) { return 0; }
	MHSX_EMU_INSTRUCTION_STATE isState = {};
	isState.ui32StructSize = _pisState->ui32StructSize;
	isState.ui64InstructionAddress = diInstr.ui16Address;
	isState.ui64Cycles = diInstr.ui64Cycles;
	if ( diInstr.bInterrupt ) { isState.ui32Flags |= MHSX_EIF_INTERRUPT; }
	if ( diInstr.bReset ) { isState.ui32Flags |= MHSX_EIF_RESET; }
	if ( diInstr.bJammed ) { isState.ui32Flags |= MHSX_EIF_HALTED; }
	if ( diInstr.bStalled ) { isState.ui32Flags |= MHSX_EIF_STALLED; }
	if ( !diInstr.bJammed && ui64Pc != diInstr.ui16Address ) { isState.ui32Flags |= MHSX_EIF_MID_INSTRUCTION; }
	std::memcpy( _pisState, &isState, sizeof( isState ) );
	return 1;
}

/**
 * Writes a register of the CPU: A, X, Y, SP (or S), P, or PC (names are not case-sensitive).  The value must fit in the register (8 bits,
 *	or 16 bits for PC).
 *
 * \param _ui32ProcessorIdx The processor.
 * \param _pcRegisterName The NUL-terminated UTF-8 register name.
 * \param _ui64Value The raw bit pattern to write.
 * \return Returns nonzero if the write took effect.
 */
MHSX_EMU_API uint32_t MHSX_EMU_CALL WriteEmulatedRegister( uint32_t _ui32ProcessorIdx, const char * _pcRegisterName, uint64_t _ui64Value ) {
	lsn::CCpu6502::LSN_DEBUG_REGISTERS drRegister;
	if ( !lsn::FindRegister( _pcRegisterName, drRegister ) ) { return 0; }
	lsn::CMhsXExports::LSN_DEBUG_TRY_LOCK dtlLock;
	if ( !dtlLock.bLocked ) { return 0; }
	lsn::CCpu6502 * pcCpu = lsn::GetCpu( _ui32ProcessorIdx );
	if ( !pcCpu ) { return 0; }
	return pcCpu->DebugWriteRegister( drRegister, _ui64Value ) ? 1 : 0;
}

#endif	// #ifdef LSN_WINDOWS
