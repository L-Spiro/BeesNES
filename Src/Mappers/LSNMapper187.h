/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 187 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper187
	 * \brief Mapper 187 implementation.
	 *
	 * Description: Mapper 187 implementation.
	 */
	class CMapper187 : public CMapper004Multicart {
	public :
		CMapper187() {}
		virtual ~CMapper187() {}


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
			for ( uint32_t I = 0x5000; I < 0x6000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper187::Read5000, this, 0 );
				if ( (I & 0x01) == 0 ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper187::Write5000, this, 0 );
				}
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
		/** The NROM-override register ($5000, mask $F001). */
		uint8_t											m_ui8Mode = 0;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Mode = 0;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			if ( m_ui8Mode & 0x80 ) {
				uint32_t ui32Bank16 = (m_ui8Mode >> 1) & 0x0F;
				if ( m_ui8Mode & 0x20 ) { ui32Bank16 = (ui32Bank16 & ~1U) | (_uWindow >> 1); }
				return (ui32Bank16 << 1) | (_uWindow & 1);
			}
			return Mmc3PgmBank( _uWindow );
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.  CHR A18 is PPU A12.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			return (Mmc3ChrBank( _uSlot ) & 0xFF) | ((_uSlot >= 4) ? 0x100 : 0x000);
		}

		/**
		 * Writes the NROM-override register ($5000, mask $F001).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write5000( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper187 * pmThis = reinterpret_cast<CMapper187 *>(_pvParm0);
			pmThis->m_ui8Mode = _ui8Val;
			pmThis->UpdateBanks();
		}

		/**
		 * Reads the protection value ($5000-$5FFF).  Only bit 7 is known to be checked.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read5000( void * /*_pvParm0*/, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			_ui8Ret = 0x80;
		}
	};

}	// namespace lsn
