/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Lets MHS X attach to BeesNES as a debugger.  On Windows, BeesNES exports the functions of the MHS X emulator interface
 *	(see MhsXEmulatorApi.h), which MHS X calls inside this process to view and edit the emulated memory.
 *
 * The exports run on threads that MHS X creates, so they take the debug-access lock, which the emulation thread holds while it
 *	ticks and which is held while a ROM is loaded, closed, or reset.  Nothing that the exports touch changes while they hold it.
 */

#ifdef LSN_USE_WINDOWS

#define MHSX_EMU_IMPLEMENTATION
#include "LSNMhsXExports.h"
#include "MhsXEmulatorApi.h"
#include "../BeesNES/LSNBeesNes.h"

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
		};

		/** A region, as seen through the current system. */
		struct LSN_EXPORT_REGION {
			LSN_EXPORT_REGION_KIND								rkKind;							/**< What the region is. */
			uint64_t									ui64Size;						/**< The number of addresses (bytes) in the region. */
		};

		/** The most regions BeesNES exposes. */
		constexpr size_t								LSN_MAX_REGIONS = 7;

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
				_prRegions[sTotal++] = { LSN_RK_PPU_BUS, 0x4000 };
			}
			_prRegions[sTotal++] = { LSN_RK_CPU_RAM, 0x0800 };
			if ( _psbSystem->PpuBus() ) {
				_prRegions[sTotal++] = { LSN_RK_PALETTE_RAM, 0x0020 };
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
	uint8_t * pui8Dst = static_cast<uint8_t *>(_pvDst);
	switch ( rRegion.rkKind ) {
		case lsn::LSN_RK_CPU_BUS : {}							LSN_FALLTHROUGH
		case lsn::LSN_RK_CPU_RAM : {
			lsn::CCpuBus * pbBus = lsn::CSystemBase::CpuBus();
			for ( uint64_t I = 0; I < ui64Total; ++I ) {
				pui8Dst[I] = pbBus->DebugRead( uint16_t( _ui64Address + I ) );
			}
			return ui64Total;
		}
		case lsn::LSN_RK_PPU_BUS : {
			lsn::CPpuBus * pbBus = psbSystem->PpuBus();
			if ( !pbBus ) { return 0; }
			for ( uint64_t I = 0; I < ui64Total; ++I ) {
				pui8Dst[I] = pbBus->DebugRead( uint16_t( _ui64Address + I ) );
			}
			return ui64Total;
		}
		case lsn::LSN_RK_PALETTE_RAM : {
			lsn::CPpuBus * pbBus = psbSystem->PpuBus();
			if ( !pbBus ) { return 0; }
			for ( uint64_t I = 0; I < ui64Total; ++I ) {
				pui8Dst[I] = pbBus->DebugRead( uint16_t( 0x3F00 + _ui64Address + I ) );
			}
			return ui64Total;
		}
		case lsn::LSN_RK_OAM : {
			const uint8_t * pui8Oam = psbSystem->Oam();
			if ( !pui8Oam ) { return 0; }
			std::memcpy( pui8Dst, pui8Oam + _ui64Address, size_t( ui64Total ) );
			return ui64Total;
		}
		case lsn::LSN_RK_PRG_ROM : {
			const lsn::LSN_ROM * prRom = psbSystem->GetRom();
			if ( !prRom || _ui64Address + ui64Total > prRom->vPrgRom.size() ) { return 0; }
			std::memcpy( pui8Dst, prRom->vPrgRom.data() + _ui64Address, size_t( ui64Total ) );
			return ui64Total;
		}
		case lsn::LSN_RK_CHR_ROM : {
			const lsn::LSN_ROM * prRom = psbSystem->GetRom();
			if ( !prRom || _ui64Address + ui64Total > prRom->vChrRom.size() ) { return 0; }
			std::memcpy( pui8Dst, prRom->vChrRom.data() + _ui64Address, size_t( ui64Total ) );
			return ui64Total;
		}
	}
	return 0;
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
	const uint8_t * pui8Src = static_cast<const uint8_t *>(_pvSrc);
	switch ( rRegion.rkKind ) {
		case lsn::LSN_RK_CPU_BUS : {}							LSN_FALLTHROUGH
		case lsn::LSN_RK_CPU_RAM : {
			lsn::CCpuBus * pbBus = lsn::CSystemBase::CpuBus();
			for ( uint64_t I = 0; I < ui64Total; ++I ) {
				pbBus->DebugWrite( uint16_t( _ui64Address + I ), pui8Src[I] );
			}
			return ui64Total;
		}
		case lsn::LSN_RK_PPU_BUS : {
			lsn::CPpuBus * pbBus = psbSystem->PpuBus();
			if ( !pbBus ) { return 0; }
			for ( uint64_t I = 0; I < ui64Total; ++I ) {
				pbBus->DebugWrite( uint16_t( _ui64Address + I ), pui8Src[I] );
			}
			return ui64Total;
		}
		case lsn::LSN_RK_PALETTE_RAM : {
			lsn::CPpuBus * pbBus = psbSystem->PpuBus();
			if ( !pbBus ) { return 0; }
			for ( uint64_t I = 0; I < ui64Total; ++I ) {
				pbBus->DebugWrite( uint16_t( 0x3F00 + _ui64Address + I ), pui8Src[I] );
			}
			return ui64Total;
		}
		case lsn::LSN_RK_OAM : {
			uint8_t * pui8Oam = psbSystem->Oam();
			if ( !pui8Oam ) { return 0; }
			std::memcpy( pui8Oam + _ui64Address, pui8Src, size_t( ui64Total ) );
			return ui64Total;
		}
		default : { return 0; }
	}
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
	}
	return nullptr;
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
	switch ( rRegion.rkKind ) {
		case lsn::LSN_RK_CPU_BUS : { return MHSX_EMF_READ | MHSX_EMF_WRITE | MHSX_EMF_EXECUTE | MHSX_EMF_BUS | MHSX_EMF_VOLATILE; }
		case lsn::LSN_RK_PPU_BUS : { return MHSX_EMF_READ | MHSX_EMF_WRITE | MHSX_EMF_BUS | MHSX_EMF_VOLATILE; }
		case lsn::LSN_RK_CPU_RAM : { return MHSX_EMF_READ | MHSX_EMF_WRITE | MHSX_EMF_RAM | MHSX_EMF_PHYSICAL | MHSX_EMF_SCAN | MHSX_EMF_VOLATILE; }
		case lsn::LSN_RK_PALETTE_RAM : { return MHSX_EMF_READ | MHSX_EMF_WRITE | MHSX_EMF_RAM | MHSX_EMF_PHYSICAL | MHSX_EMF_VOLATILE; }
		case lsn::LSN_RK_OAM : { return MHSX_EMF_READ | MHSX_EMF_WRITE | MHSX_EMF_RAM | MHSX_EMF_PHYSICAL | MHSX_EMF_VOLATILE; }
		case lsn::LSN_RK_PRG_ROM : { return MHSX_EMF_READ | MHSX_EMF_ROM | MHSX_EMF_PHYSICAL | MHSX_EMF_EXECUTE; }
		case lsn::LSN_RK_CHR_ROM : { return MHSX_EMF_READ | MHSX_EMF_ROM | MHSX_EMF_PHYSICAL; }
	}
	return 0;
}

#endif	// #ifdef LSN_USE_WINDOWS
