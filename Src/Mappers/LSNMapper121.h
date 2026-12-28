/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 121 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper121
	 * \brief Mapper 121 implementation.
	 *
	 * Description: Mapper 121 implementation.
	 */
	class CMapper121 : public CMapper004Multicart {
	public :
		CMapper121() {}
		virtual ~CMapper121() {}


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
			m_bA9713 = m_prRom->vPrgRom.size() > 256 * 1024;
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
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper121::Read5000, this, uint16_t( I ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper121::Write5000, this, uint16_t( I ) );
			}
			for ( uint32_t I = 0x8000; I < 0xA000; ++I ) {
				switch ( I & 0x03 ) {
					case 1 : {
						_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper121::Write8001, this, 0 );
						break;
					}
					case 3 : {
						_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper121::Write8003, this, 0 );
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
		/** The protection-array index ($5000-$5FFF, bits 1-0). */
		uint8_t											m_ui8ProtIndex = 0;
		/** The outer 256-kilobyte bank ($5180, mask $F180, bit 7; A9713 only). */
		uint8_t											m_ui8Outer = 0;
		/** The bit-reversed $8001 value. */
		uint8_t											m_ui8Latch = 0;
		/** The $8003 protection index (0 = no PGM override). */
		uint8_t											m_ui8Index = 0;
		/** The overriding banks for $E000, $C000, and $A000. */
		uint8_t											m_ui8Override[3] = {};
		/** If true, $8001 writes update the override banks immediately. */
		bool											m_bFollow = false;
		/** If true, the board is an A9713 (512 kilobytes of PGM ROM) with the $5180 outer-bank register. */
		bool											m_bA9713 = false;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8ProtIndex = 0;
			m_ui8Outer = 0;
			m_ui8Latch = 0;
			m_ui8Index = 0;
			m_ui8Override[0] = m_ui8Override[1] = m_ui8Override[2] = 0;
			m_bFollow = false;
		}

		/**
		 * Applies the $8003 protection index to the bit-reversed $8001 value.
		 */
		void											ApplyIndex() {
			switch ( m_ui8Index ) {
				case 0x20 : {}
				case 0x29 : {}
				case 0x2B : {}
				case 0x3C : {}
				case 0x3F : {
					m_bFollow = false;
					m_ui8Override[0] = m_ui8Latch;
					break;
				}
				case 0x26 : {
					m_bFollow = true;
					m_ui8Override[0] = m_ui8Latch;
					break;
				}
				case 0x28 : {
					m_bFollow = true;
					m_ui8Override[1] = m_ui8Latch;
					break;
				}
				case 0x2A : {
					m_bFollow = true;
					m_ui8Override[2] = m_ui8Latch;
					break;
				}
				case 0x2C : {
					m_bFollow = false;
					if ( m_ui8Latch ) { m_ui8Override[0] = m_ui8Latch; }
					break;
				}
				case 0x2F : { break; }
				default : {
					m_ui8Index = 0;
					break;
				}
			}
			UpdateBanks();
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			const uint32_t ui32Outer = m_bA9713 ? (uint32_t( m_ui8Outer & 0x80 ) >> 2) : 0;
			if ( m_ui8Index && _uWindow ) {
				return ui32Outer | (m_ui8Override[3 - _uWindow] & 0x3F);
			}
			return ui32Outer | (Mmc3PgmBank( _uWindow ) & (m_bA9713 ? 0x1F : 0x3F));
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.  CHR A18 is the outer bank on the A9713 and PPU A12 otherwise.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			const uint32_t ui32A18 = m_bA9713 ? (uint32_t( m_ui8Outer & 0x80 ) << 1) : ((_uSlot >= 4) ? 0x100 : 0x000);
			return (Mmc3ChrBank( _uSlot ) & 0xFF) | ui32A18;
		}

		/**
		 * Writes the protection-array index ($5000-$5FFF) and, on the A9713, the outer bank ($5180, mask $F180).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write5000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper121 * pmThis = reinterpret_cast<CMapper121 *>(_pvParm0);
			pmThis->m_ui8ProtIndex = _ui8Val & 0x03;
			if ( pmThis->m_bA9713 && (_ui16Parm1 & 0xF180) == 0x5180 ) {
				pmThis->m_ui8Outer = _ui8Val;
				pmThis->UpdateBanks();
			}
		}

		/**
		 * Reads the protection array ($5000-$5FFF).  Address bit 8 selects the second array.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read5000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			static const uint8_t ui8Prot[2][4] = {
				{ 0x83, 0x83, 0x42, 0x00 },
				{ 0x00, 0x02, 0x02, 0x03 },
			};
			const CMapper121 * pmThis = reinterpret_cast<const CMapper121 *>(_pvParm0);
			_ui8Ret = ui8Prot[(_ui16Parm1 >> 8) & 1][pmThis->m_ui8ProtIndex];
		}

		/**
		 * Bank data ($8001, mask $E003).  Also latches the bit-reversed value for the protection.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write8001( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper121 * pmThis = reinterpret_cast<CMapper121 *>(_pvParm0);
			pmThis->m_ui8Latch = uint8_t( ((_ui8Val & 0x01) << 5) | ((_ui8Val & 0x02) << 3) | ((_ui8Val & 0x04) << 1) |
				((_ui8Val & 0x08) >> 1) | ((_ui8Val & 0x10) >> 3) | ((_ui8Val & 0x20) >> 5) );
			SelectBank8001_9FFF_Multi( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
			if ( pmThis->m_bFollow ) {
				pmThis->ApplyIndex();
			}
		}

		/**
		 * Protection index ($8003, mask $E003).  Also written to the MMC3's bank select.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write8003( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper121 * pmThis = reinterpret_cast<CMapper121 *>(_pvParm0);
			pmThis->m_ui8Index = _ui8Val & 0x3F;
			SelectBank8000_9FFE_Multi( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
			pmThis->ApplyIndex();
		}
	};

}	// namespace lsn
