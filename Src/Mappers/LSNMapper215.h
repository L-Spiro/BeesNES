/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 215 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper215
	 * \brief Mapper 215 implementation.
	 *
	 * Description: Mapper 215 implementation.
	 */
	class CMapper215 : public CMapper004Multicart {
	public :
		CMapper215() {}
		virtual ~CMapper215() {}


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
			m_bSub1 = _rRom.riInfo.ui16SubMapper == 1;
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
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper215::Write5000, this, uint16_t( I & 0x07 ) );
			}
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper215::WriteMmc3, this, uint16_t( ((I >> 12) & 0x06) | (I & 0x01) ) );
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
		/** The NROM-override/mode register ($5000, mask $F007). */
		uint8_t											m_ui8Mode = 0;
		/** The outer-bank register ($5001, mask $F007). */
		uint8_t											m_ui8Outer = 0x0F;
		/** The scrambling-pattern register ($5007, mask $F007). */
		uint8_t											m_ui8Scramble = 0;
		/** Submapper 1 (UNL-8237A) outer-bank layout instead of submapper 0 (UNL-8237). */
		bool											m_bSub1 = false;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Mode = 0;
			m_ui8Outer = 0x0F;
			m_ui8Scramble = 0;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			const uint32_t ui32Outer = m_bSub1 ? ((m_ui8Outer & 0x03) | ((m_ui8Outer >> 1) & 0x04)) : (m_ui8Outer & 0x03);
			const uint32_t ui32A17 = (m_ui8Outer >> 4) & 0x01;
			if ( m_ui8Mode & 0x80 ) {
				uint32_t ui32Bank16 = m_ui8Mode & 0x0F;
				if ( m_ui8Mode & 0x40 ) { ui32Bank16 = (ui32Bank16 & 0x07) | (ui32A17 << 3); }
				if ( m_ui8Mode & 0x20 ) { ui32Bank16 = (ui32Bank16 & ~1U) | (_uWindow >> 1); }
				return (ui32Outer << 5) | (ui32Bank16 << 1) | (_uWindow & 1);
			}
			if ( m_ui8Mode & 0x40 ) { return (ui32Outer << 5) | (ui32A17 << 4) | (Mmc3PgmBank( _uWindow ) & 0x0F); }
			return (ui32Outer << 5) | (Mmc3PgmBank( _uWindow ) & 0x1F);
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			const uint32_t ui32Outer = m_bSub1 ? ((m_ui8Outer >> 1) & 0x07) : ((m_ui8Outer >> 2) & 0x03);
			if ( m_ui8Mode & 0x40 ) { return (ui32Outer << 8) | (uint32_t( (m_ui8Outer >> 5) & 0x01 ) << 7) | (Mmc3ChrBank( _uSlot ) & 0x7F); }
			return (ui32Outer << 8) | (Mmc3ChrBank( _uSlot ) & 0xFF);
		}

		/**
		 * Writes the $5000 (mode), $5001 (outer bank), and $5007 (scrambling) registers (mask $F007).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write5000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper215 * pmThis = reinterpret_cast<CMapper215 *>(_pvParm0);
			switch ( _ui16Parm1 ) {
				case 0 : {
					pmThis->m_ui8Mode = _ui8Val;
					pmThis->UpdateBanks();
					break;
				}
				case 1 : {
					pmThis->m_ui8Outer = _ui8Val;
					pmThis->UpdateBanks();
					break;
				}
				case 7 : {
					pmThis->m_ui8Scramble = _ui8Val & 0x07;
					break;
				}
			}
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
			static const uint8_t ui8Addr[8][8] = {
				{ 0, 1, 2, 3, 4, 5, 6, 7 },
				{ 3, 2, 0, 4, 1, 5, 6, 7 },
				{ 0, 1, 2, 3, 4, 5, 6, 7 },
				{ 5, 0, 1, 2, 3, 7, 6, 4 },
				{ 3, 1, 0, 4, 2, 5, 6, 7 },
				{ 0, 1, 2, 3, 4, 5, 6, 7 },
				{ 0, 1, 2, 3, 4, 5, 6, 7 },
				{ 0, 1, 2, 3, 4, 5, 6, 7 },
			};
			static const uint8_t ui8Data[8][8] = {
				{ 0, 1, 2, 3, 4, 5, 6, 7 },
				{ 0, 2, 6, 1, 7, 3, 4, 5 },
				{ 0, 5, 4, 1, 7, 2, 6, 3 },
				{ 0, 6, 3, 7, 5, 2, 4, 1 },
				{ 0, 2, 5, 3, 6, 1, 7, 4 },
				{ 0, 1, 2, 3, 4, 5, 6, 7 },
				{ 0, 1, 2, 3, 4, 5, 6, 7 },
				{ 0, 1, 2, 3, 4, 5, 6, 7 },
			};
			CMapper215 * pmThis = reinterpret_cast<CMapper215 *>(_pvParm0);
			const unsigned uReg = ui8Addr[pmThis->m_ui8Scramble][_ui16Parm1];
			if ( uReg == 0 ) { _ui8Val = uint8_t( (_ui8Val & 0xC0) | ui8Data[pmThis->m_ui8Scramble][_ui8Val & 0x07] ); }
			pmThis->Mmc3Write( uReg, _ui8Val );
		}
	};

}	// namespace lsn
