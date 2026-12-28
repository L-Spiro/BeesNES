/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 115 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper115
	 * \brief Mapper 115 implementation.
	 *
	 * Description: Mapper 115 implementation.
	 */
	class CMapper115 : public CMapper004Multicart {
	public :
		CMapper115() {}
		virtual ~CMapper115() {}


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
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper115::Write6000, this, uint16_t( I - 0x6000 ) );
				if ( (I & 0x03) == 0x02 ) {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper115::Read6002, this, uint16_t( I - 0x6000 ) );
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
		/** The mode/NROM register ($6000, mask $E003). */
		uint8_t											m_ui8Mode = 0;
		/** The outer CHR register ($6001, mask $E003). */
		uint8_t											m_ui8ChrOuter = 0;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Mode = 0;
			m_ui8ChrOuter = 0;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			const uint32_t ui32A18 = uint32_t( (m_ui8Mode >> 6) & 0x01 ) << 5;
			if ( m_ui8Mode & 0x80 ) {
				uint32_t ui32Bank16 = m_ui8Mode & 0x0F;
				if ( m_ui8Mode & 0x20 ) { ui32Bank16 = (ui32Bank16 & ~1U) | (_uWindow >> 1); }
				return ui32A18 | (ui32Bank16 << 1) | (_uWindow & 1);
			}
			return ui32A18 | (Mmc3PgmBank( _uWindow ) & 0x1F);
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			return (Mmc3ChrBank( _uSlot ) & 0xFF) | (uint32_t( m_ui8ChrOuter & 0x01 ) << 8);
		}

		/**
		 * Writes the mode ($6000) and outer CHR ($6001) registers (mask $E003).  The write also reaches the MMC3's WRAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write6000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper115 * pmThis = reinterpret_cast<CMapper115 *>(_pvParm0);
			CMapper004::Mapper004PgmRamWrite( static_cast<CMapper004 *>(pmThis), _ui16Parm1, _pui8Data, _ui8Val );
			switch ( _ui16Parm1 & 0x03 ) {
				case 0 : {
					pmThis->m_ui8Mode = _ui8Val;
					pmThis->UpdateBanks();
					break;
				}
				case 1 : {
					pmThis->m_ui8ChrOuter = _ui8Val;
					pmThis->UpdateBanks();
					break;
				}
			}
		}

		/**
		 * Reads the solder pads ($6002, mask $E003) when the WRAM is disabled; otherwise the WRAM answers.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read6002( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			CMapper115 * pmThis = reinterpret_cast<CMapper115 *>(_pvParm0);
			if ( pmThis->m_ui8Reg1 & 0x80 ) {
				CMapper004::Mapper004PgmRamRead( static_cast<CMapper004 *>(pmThis), _ui16Parm1, _pui8Data, _ui8Ret );
			}
			else {
				_ui8Ret &= 0xF8;
			}
		}
	};

}	// namespace lsn
