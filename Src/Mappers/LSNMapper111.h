/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 111 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNFlashSst39.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper111
	 * \brief Mapper 111 implementation.
	 *
	 * Description: Mapper 111 implementation.
	 */
	class CMapper111 : public CMapperBase {
	public :
		CMapper111() {
		}
		virtual ~CMapper111() {
			SaveFlash();
		}


		// == Functions.
		/**
		 * Gets the PGM bank size.
		 *
		 * \return Returns the size of the PGM banks.
		 */
		static constexpr uint16_t						PgmBankSize() { return 32 * 1024; }

		/**
		 * Gets the CHR bank size.
		 *
		 * \return Returns the size of the CHR banks.
		 */
		static constexpr uint16_t						ChrBankSize() { return 8 * 1024; }

		/**
		 * Initializes the mapper with the ROM data.  This is usually to allow the mapper to extract information such as the number of banks it has, as well as make copies of any data it needs to run.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) {
			CMapperBase::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			SanitizeRegs<PgmBankSize(), ChrBankSize()>();
			std::memset( m_ui8Ram, 0, sizeof( m_ui8Ram ) );
			m_bSaveFlash = _rRom.riInfo.bBattery;
			m_fFlash.Reset();
			m_fFlash.ClearModified();
			SetRegister( 0 );
			if ( m_bSaveFlash ) {
				std::error_code ecError;
				auto pPath = BatteryBackedPath();
				if ( std::filesystem::exists( pPath, ecError ) && std::filesystem::file_size( pPath, ecError ) == _rRom.vPrgRom.size() ) {
					std::vector<uint8_t> vSaved( _rRom.vPrgRom.size() );
					if ( LoadBatteryRam( vSaved.data(), vSaved.size() ) ) {
						std::memcpy( _rRom.vPrgRom.data(), vSaved.data(), vSaved.size() );
					}
				}
			}
		}

		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) {
			CMapperBase::ApplyMap( _pbCpuBus, _pbPpuBus );

			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<0, PgmBankSize()>, this, uint16_t( I - 0x8000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper111::WriteFlash, this, uint16_t( I - 0x8000 ) );
			}
			// PPU.
			for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper111::ChrRamRead, this, uint16_t( I ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper111::ChrRamWrite, this, uint16_t( I ) );
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x5000; I < 0x6000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper111::ReadRegister, this, 0 );
				_pbCpuBus->SetDebugReadFunc( uint16_t( I ), &CCpuBus::NoRead, this, 0 );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper111::WriteRegister, this, 0 );
				_pbCpuBus->SetReadFunc( uint16_t( I + 0x2000 ), &CMapper111::ReadRegister, this, 0 );
				_pbCpuBus->SetDebugReadFunc( uint16_t( I + 0x2000 ), &CCpuBus::NoRead, this, 0 );
				_pbCpuBus->SetWriteFunc( uint16_t( I + 0x2000 ), &CMapper111::WriteRegister, this, 0 );
			}


			// ================
			// MIRRORING
			// ================
			for ( uint32_t I = LSN_PPU_NAMETABLES; I < LSN_PPU_PALETTE_MEMORY; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper111::NametableRead, this, uint16_t( I & 0x1FFF ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper111::NametableWrite, this, uint16_t( I & 0x1FFF ) );
			}
		}

		/**
		 * Called to inform the mapper of a reset.
		 **/
		virtual void									Reset() {
			SaveFlash();
			m_fFlash.Reset();
			CMapperBase::Reset();
		}


	protected :
		// == Members.
		/** The 32 kilobytes of CHR/nametable RAM. */
		uint8_t											m_ui8Ram[32*1024];
		/** The flash command decoder. */
		CFlashSst39										m_fFlash;
		/** The offset of the selected CHR RAM page (0 or 8 kilobytes). */
		size_t											m_sChrOffset = 0;
		/** The offset of the selected nametable page (16 or 24 kilobytes). */
		size_t											m_sNtOffset = 16 * 1024;
		/** Flash changes are saved to the battery file. */
		bool											m_bSaveFlash = false;


		// == Functions.
		/**
		 * Applies a value to the register.
		 *
		 * \param _ui8Val The register value (GRNC PPPP).
		 */
		void											SetRegister( uint8_t _ui8Val ) {
			SetPgmBank<0, PgmBankSize()>( _ui8Val & 0x0F );
			m_sChrOffset = (_ui8Val & 0x10) ? ChrBankSize() : 0;
			m_sNtOffset = (_ui8Val & 0x20) ? 3 * ChrBankSize() : 2 * ChrBankSize();
		}

		/**
		 * Saves the PGM flash to the battery file if it has been changed.
		 */
		void											SaveFlash() {
			if ( m_bSaveFlash && m_fFlash.Modified() && m_prRom ) {
				SaveBatteryRam( m_prRom->vPrgRom.data(), m_prRom->vPrgRom.size() );
				m_fFlash.ClearModified();
			}
		}

		/**
		 * Reads from the selected CHR RAM page.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ChrRamRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper111 * pmThis = reinterpret_cast<CMapper111 *>(_pvParm0);
			_ui8Ret = pmThis->m_ui8Ram[pmThis->m_sChrOffset + _ui16Parm1];
		}

		/**
		 * Writes to the selected CHR RAM page.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						ChrRamWrite( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper111 * pmThis = reinterpret_cast<CMapper111 *>(_pvParm0);
			pmThis->m_ui8Ram[pmThis->m_sChrOffset + _ui16Parm1] = _ui8Val;
		}

		/**
		 * Reads from the selected nametable page ($2000-$3EFF, unmirrored).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						NametableRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper111 * pmThis = reinterpret_cast<CMapper111 *>(_pvParm0);
			_ui8Ret = pmThis->m_ui8Ram[pmThis->m_sNtOffset + _ui16Parm1];
		}

		/**
		 * Writes to the selected nametable page ($2000-$3EFF, unmirrored).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						NametableWrite( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper111 * pmThis = reinterpret_cast<CMapper111 *>(_pvParm0);
			pmThis->m_ui8Ram[pmThis->m_sNtOffset + _ui16Parm1] = _ui8Val;
		}

		/**
		 * Reads the register's address range: the open-bus value is written into the register.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadRegister( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper111 * pmThis = reinterpret_cast<CMapper111 *>(_pvParm0);
			pmThis->SetRegister( _ui8Ret );
		}

		/**
		 * Writes the register.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteRegister( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper111 * pmThis = reinterpret_cast<CMapper111 *>(_pvParm0);
			pmThis->SetRegister( _ui8Val );
		}

		/**
		 * Writes to the flash chip.  Chip $5555 is CPU $D555 and chip $2AAA is CPU $AAAA in every page.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteFlash( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper111 * pmThis = reinterpret_cast<CMapper111 *>(_pvParm0);
			uint32_t ui32Chip = uint32_t( pmThis->m_ui8PgmBanks[0] ) * PgmBankSize() + _ui16Parm1;
			pmThis->m_fFlash.Write( pmThis->m_prRom->vPrgRom.data(), pmThis->m_prRom->vPrgRom.size(), ui32Chip, _ui8Val );
		}
	};

}	// namespace lsn
