/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 123 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper123
	 * \brief Mapper 123 implementation.
	 *
	 * Description: Mapper 123 implementation.
	 */
	class CMapper123 : public CMapper004Multicart {
	public :
		CMapper123() {}
		virtual ~CMapper123() {}


		// == Functions.
		/**
		 * Initializes the mapper with the ROM data.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 * \param _ppbPpuBase A pointer to the PPU.
		 * \param _piInter A pointer to the interruptable device.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) override {
			CMapper004Multicart::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			ResetOuter();
		}

		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) override {
			CMapper004Multicart::ApplyMap( _pbCpuBus, _pbPpuBus );

			// ================
			// BANK-SELECT
			// ================
			// Outer-bank registers.
			for ( uint32_t I = 0x5800; I < 0x6000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper123::Write5800, this, 0 );
			}
			for ( uint32_t I = 0x8000; I < 0xA000; I += 2 ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper123::Write8000, this, 0 );
			}
		}

		/**
		 * Called to inform the mapper of a reset.
		 **/
		virtual void									Reset() override {
			CMapper004Multicart::Reset();
			ResetOuter();
			UpdateBanks();
		}


	protected :
		// == Members.
		/** The NROM-override register ($5800, mask $F800). */
		uint8_t											m_ui8Nrom = 0;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Nrom = 0;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			if ( m_ui8Nrom & 0x40 ) {
				uint32_t ui32Bank16 = (m_ui8Nrom & 0x01) | ((m_ui8Nrom >> 3) & 0x02) | (m_ui8Nrom & 0x04) | ((m_ui8Nrom >> 2) & 0x08);
				if ( m_ui8Nrom & 0x02 ) { ui32Bank16 = (ui32Bank16 & ~1U) | (_uWindow >> 1); }
				return (ui32Bank16 << 1) | (_uWindow & 1);
			}
			return Mmc3PgmBank( _uWindow );
		}

		/**
		 * Writes the NROM-override register ($5800, mask $F800).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write5800( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper123 * pmThis = reinterpret_cast<CMapper123 *>(_pvParm0);
			pmThis->m_ui8Nrom = _ui8Val;
			pmThis->UpdateBanks();
		}

		/**
		 * Bank select ($8000-$9FFE, even) with the bank index scrambled.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write8000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			static const uint8_t ui8Index[8] = { 0, 3, 1, 5, 6, 7, 2, 4 };
			SelectBank8000_9FFE_Multi( _pvParm0, _ui16Parm1, _pui8Data, uint8_t( (_ui8Val & 0xC0) | ui8Index[_ui8Val & 0x07] ) );
		}
	};

}	// namespace lsn
