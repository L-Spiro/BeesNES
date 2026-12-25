/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 183 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper023.h"

namespace lsn {

	/**
	 * Class CMapper183
	 * \brief Mapper 183 implementation.
	 *
	 * Description: Mapper 183 implementation.
	 */
	class CMapper183 : public CMapper023 {
	public :
		CMapper183() {
		}
		virtual ~CMapper183() {
		}


		// == Functions.
		/**
		 * Initializes the mapper with the ROM data.  This is usually to allow the mapper to extract information such as the number of banks it has, as well as make copies of any data it needs to run.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 * \param _ppbPpuBase A pointer to the PPU.
		 * \param _piInter A pointer to the interrupt handler.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) override {
			CMapper023::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			m_pcPcbClass = CDatabase::LSN_PC_VRC4e;
			m_vWram.clear();
			m_ui8Bank6000 = 0;
		}

		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) override {
			CMapper023::ApplyMap( _pbCpuBus, _pbPpuBus );

			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper183::PgmBankRead_6000_7FFF, this, uint16_t( I - 0x6000 ) );
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper183::SelectBank6000_7FFF, this, uint16_t( I ) );
			}
		}


	protected :
		// == Members.
		/** The 8 KiB PGM bank mapped at $6000-$7FFF. */
		uint8_t											m_ui8Bank6000 = 0;


		// == Functions.
		/**
		 * Reads the 8 KiB PGM bank at $6000-$7FFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						PgmBankRead_6000_7FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper183 * pmThis = reinterpret_cast<CMapper183 *>(_pvParm0);
			_ui8Ret = pmThis->m_prRom->vPrgRom.data()[(size_t( pmThis->m_ui8Bank6000 ) * PgmBankSize() + _ui16Parm1) % pmThis->m_prRom->vPrgRom.size()];
		}

		/**
		 * Selects the 8 KiB PGM bank at $6000-$7FFF.  The bank comes from the low 4 bits of the address, not the data.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						SelectBank6000_7FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t /*_ui8Val*/ ) {
			CMapper183 * pmThis = reinterpret_cast<CMapper183 *>(_pvParm0);
			pmThis->m_ui8Bank6000 = uint8_t( _ui16Parm1 & 0x0F );
		}
	};

}	// namespace lsn
