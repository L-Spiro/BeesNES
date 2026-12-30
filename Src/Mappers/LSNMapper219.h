/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 219 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper219
	 * \brief Mapper 219 implementation.
	 *
	 * Description: Mapper 219 implementation.
	 */
	class CMapper219 : public CMapper004Multicart {
	public :
		CMapper219() {}
		virtual ~CMapper219() {}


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
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper219::Write5000, this, uint16_t( I & 0x03 ) );
			}
			for ( uint32_t I = 0x8000; I < 0xA000; ++I ) {
				switch ( I & 0x03 ) {
					case 0 : {
						_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper219::Write8000, this, 0 );
						break;
					}
					case 2 : {
						_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper219::Write8002, this, 0 );
						break;
					}
					default : {
						_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper219::Write8001, this, 0 );
						break;
					}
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
		/** The mode register ($8002, mask $E003); bit 5 selects Extended mode. */
		uint8_t											m_ui8Mode = 0;
		/** The last value written to $8000 or $8002 (the Extended-mode register index). */
		uint8_t											m_ui8Index = 0;
		/** The CHR bank-number latch (bits 4-6 of the next CHR switch). */
		uint8_t											m_ui8Latch = 0;
		/** The 128-kilobyte outer bank ($5002 bit 0, $5003 bit 5). */
		uint8_t											m_ui8Outer = 0x03;
		/** The Extended-mode 8-kilobyte PGM banks. */
		uint8_t											m_ui8ExtPgm[4] = {};
		/** The Extended-mode 1-kilobyte CHR banks. */
		uint8_t											m_ui8ExtChr[8] = {};


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Mode = 0;
			m_ui8Index = 0;
			m_ui8Latch = 0;
			m_ui8Outer = 0x03;
			m_ui8ExtPgm[0] = 0x00;
			m_ui8ExtPgm[1] = 0x01;
			m_ui8ExtPgm[2] = 0x0E;
			m_ui8ExtPgm[3] = 0x0F;
			for ( size_t I = 0; I < 8; ++I ) {
				m_ui8ExtChr[I] = uint8_t( I );
			}
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			const uint32_t ui32Bank = (m_ui8Mode & 0x20) ? m_ui8ExtPgm[_uWindow] : Mmc3PgmBank( _uWindow );
			return (uint32_t( m_ui8Outer ) << 4) | (ui32Bank & 0x0F);
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			const uint32_t ui32Bank = (m_ui8Mode & 0x20) ? m_ui8ExtChr[_uSlot] : Mmc3ChrBank( _uSlot );
			return (uint32_t( m_ui8Outer ) << 7) | (ui32Bank & 0x7F);
		}

		/**
		 * Writes the outer-bank registers ($5002 bit 0 and $5003 bit 5, mask $F003).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write5000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper219 * pmThis = reinterpret_cast<CMapper219 *>(_pvParm0);
			switch ( _ui16Parm1 ) {
				case 2 : {
					pmThis->m_ui8Outer = uint8_t( (pmThis->m_ui8Outer & 0x02) | (_ui8Val & 0x01) );
					pmThis->UpdateBanks();
					break;
				}
				case 3 : {
					pmThis->m_ui8Outer = uint8_t( (pmThis->m_ui8Outer & 0x01) | ((_ui8Val >> 4) & 0x02) );
					pmThis->UpdateBanks();
					break;
				}
			}
		}

		/**
		 * Bank select ($8000, mask $E003).  Also latches the Extended-mode register index.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write8000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper219 * pmThis = reinterpret_cast<CMapper219 *>(_pvParm0);
			pmThis->m_ui8Index = _ui8Val;
			SelectBank8000_9FFE_Multi( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
		}

		/**
		 * The mode register ($8002, mask $E003).  Bits 7, 6, and 4-0 act as a write to $8000.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write8002( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper219 * pmThis = reinterpret_cast<CMapper219 *>(_pvParm0);
			pmThis->m_ui8Mode = _ui8Val;
			Write8000( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
		}

		/**
		 * Bank data ($8001, mask $E001).  In Extended mode the selected register index decides what the data does.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write8001( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper219 * pmThis = reinterpret_cast<CMapper219 *>(_pvParm0);
			if ( !(pmThis->m_ui8Mode & 0x20) ) {
				SelectBank8001_9FFF_Multi( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
				return;
			}
			const uint8_t ui8Index = pmThis->m_ui8Index & 0x3F;
			if ( ui8Index >= 0x23 && ui8Index <= 0x26 ) {
				pmThis->m_ui8ExtPgm[0x26 - ui8Index] = uint8_t( ((_ui8Val >> 5) & 0x01) | ((_ui8Val >> 3) & 0x02) | ((_ui8Val >> 1) & 0x04) | ((_ui8Val << 1) & 0x08) );
			}
			else if ( ui8Index >= 0x08 && ui8Index <= 0x1F ) {
				if ( !(ui8Index & 0x01) ) {
					pmThis->m_ui8Latch = _ui8Val & 0x07;
				}
				else if ( ui8Index < 0x10 ) {
					const unsigned uSlot = (ui8Index >> 1) & 0x03;
					pmThis->m_ui8ExtChr[uSlot] = uint8_t( (_ui8Val >> 1) | (uSlot & 0x01) | (pmThis->m_ui8Latch << 4) );
				}
				else {
					pmThis->m_ui8ExtChr[4 + ((ui8Index >> 2) & 0x03)] = uint8_t( (_ui8Val >> 1) | (pmThis->m_ui8Latch << 4) );
				}
			}
			pmThis->UpdateBanks();
		}
	};

}	// namespace lsn
