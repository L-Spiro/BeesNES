/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 114 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper114
	 * \brief Mapper 114 implementation.
	 *
	 * Description: Mapper 114 implementation.
	 */
	class CMapper114 : public CMapper004Multicart {
	public :
		CMapper114() {}
		virtual ~CMapper114() {}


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
			m_bSub1 = _rRom.riInfo.ui16Mapper == 114 && _rRom.riInfo.ui16SubMapper == 1;
			m_bAltIrqBehavior = true;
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
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper114::Write6000, this, uint16_t( I - 0x6000 ) );
			}
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper114::WriteMmc3, this, uint16_t( ((I >> 12) & 0x06) | (I & 0x01) ) );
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
		/** The NROM-override register ($6000, mask $E001). */
		uint8_t											m_ui8Nrom = 0;
		/** The outer CHR register ($6001, mask $E001). */
		uint8_t											m_ui8ChrOuter = 0;
		/** Submapper 1 (Boogerman) scrambling instead of submapper 0. */
		bool											m_bSub1 = false;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Nrom = 0;
			m_ui8ChrOuter = 0;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			if ( m_ui8Nrom & 0x80 ) {
				uint32_t ui32Bank16 = m_ui8Nrom & 0x0F;
				if ( m_ui8Nrom & 0x20 ) { ui32Bank16 = (ui32Bank16 & ~1U) | (_uWindow >> 1); }
				return (ui32Bank16 << 1) | (_uWindow & 1);
			}
			return Mmc3PgmBank( _uWindow );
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
		 * Writes the NROM-override ($6000) and outer CHR ($6001) registers (mask $E001).  The write also reaches the MMC3's WRAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write6000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper114 * pmThis = reinterpret_cast<CMapper114 *>(_pvParm0);
			CMapper004::Mapper004PgmRamWrite( static_cast<CMapper004 *>(pmThis), _ui16Parm1, _pui8Data, _ui8Val );
			if ( _ui16Parm1 & 0x01 ) {
				pmThis->m_ui8ChrOuter = _ui8Val;
			}
			else {
				pmThis->m_ui8Nrom = _ui8Val;
			}
			pmThis->UpdateBanks();
		}

		/**
		 * Unscrambles a write to the MMC3 ($8000-$FFFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteMmc3( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			static const uint8_t ui8Addr[2][8] = {
				{ 3, 2, 0, 4, 1, 5, 6, 7 },
				{ 3, 1, 0, 5, 2, 4, 6, 7 },
			};
			static const uint8_t ui8Data[2][8] = {
				{ 0, 3, 1, 5, 6, 7, 2, 4 },
				{ 0, 2, 5, 3, 6, 1, 7, 4 },
			};
			CMapper114 * pmThis = reinterpret_cast<CMapper114 *>(_pvParm0);
			const unsigned uSub = pmThis->m_bSub1 ? 1 : 0;
			const unsigned uReg = ui8Addr[uSub][_ui16Parm1];
			if ( uReg == 0 ) { _ui8Val = uint8_t( (_ui8Val & 0xC0) | ui8Data[uSub][_ui8Val & 0x07] ); }
			pmThis->Mmc3Write( uReg, _ui8Val );
		}
	};

}	// namespace lsn
