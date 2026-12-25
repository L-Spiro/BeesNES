/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 224 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper224
	 * \brief Mapper 224 implementation.
	 *
	 * Description: Mapper 224 implementation.
	 */
	class CMapper224 : public CMapper004Multicart {
	public :
		CMapper224() {}
		virtual ~CMapper224() {}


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
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper224::WriteOuter, this, uint16_t( I & 0x0007 ) );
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
		/** The outer registers $5xx0-$5xx5. */
		uint8_t											m_ui8Outer[6];


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			std::memset( m_ui8Outer, 0, sizeof( m_ui8Outer ) );
		}

		/**
		 * Determines whether GNROM mode ($5xx3 bit 4) is selected.
		 *
		 * \return Returns true in GNROM mode.
		 */
		inline bool										Gnrom() const {
			return (m_ui8Outer[3] & 0x10) != 0;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			uint32_t ui32Offset = (uint32_t( m_ui8Outer[0] & 0x07 ) << 4) | (uint32_t( (m_ui8Outer[1] >> 4) & 0x01 ) << 7) |
				(uint32_t( (m_ui8Outer[1] >> 2) & 0x03 ) << 8);
			if ( !m_prRom->vChrRom.size() ) {
				ui32Offset |= uint32_t( (m_ui8Outer[0] >> 4) & 0x03 ) << 10;
			}
			if ( Gnrom() ) {
				const uint32_t ui32A14 = (m_ui8Outer[1] & 0x02) ? ((_uWindow >> 1) & 0x01) : ((m_ui8Outer[3] >> 1) & 0x01);
				const uint32_t ui32Inner = (uint32_t( (m_ui8Outer[3] >> 2) & 0x03 ) << 2) | (ui32A14 << 1) | (_uWindow & 0x01);
				return (ui32Offset & ~uint32_t( 0x0F )) | ui32Inner;
			}
			uint32_t ui32Mask = 0x0F;
			if ( !(m_ui8Outer[0] & 0x40) ) { ui32Mask |= 0x10; }
			if ( !(m_ui8Outer[1] & 0x80) ) { ui32Mask |= 0x20; }
			if ( m_ui8Outer[1] & 0x40 ) { ui32Mask |= 0x40; }
			if ( m_ui8Outer[1] & 0x20 ) { ui32Mask |= 0x80; }
			return (Mmc3PgmBank( _uWindow ) & ui32Mask) | (ui32Offset & ~ui32Mask);
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			if ( ChrIsRam( _uSlot ) ) {
				return Gnrom() ? _uSlot : (Mmc3ChrBank( _uSlot ) & 0x07);
			}
			const uint32_t ui32High = uint32_t( (m_ui8Outer[0] >> 4) & 0x03 ) << 8;
			if ( Gnrom() ) {
				return ((uint32_t( m_ui8Outer[2] & 0x0F ) << 3) | _uSlot) | (uint32_t( (m_ui8Outer[0] >> 3) & 0x01 ) << 7) | ui32High;
			}
			const uint32_t ui32Mmc3 = Mmc3ChrBank( _uSlot );
			if ( m_ui8Outer[0] & 0x80 ) {
				return (ui32Mmc3 & 0x7F) | (uint32_t( (m_ui8Outer[0] >> 3) & 0x01 ) << 7) | ui32High;
			}
			return (ui32Mmc3 & 0xFF) | ui32High;
		}

		/**
		 * Determines whether a PPU window is mapped to CHR RAM: always without CHR ROM, and in mixed mode ($5xx4 bit 0) when MMC3 bank bits
		 *	7-1 match $5xx4 bits 7-1.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns true if the window is CHR RAM.
		 */
		virtual bool									ChrIsRam( unsigned _uSlot ) const override {
			if ( CMapper004Multicart::ChrIsRam( _uSlot ) ) { return true; }
			return !Gnrom() && (m_ui8Outer[4] & 0x01) && ((Mmc3ChrBank( _uSlot ) >> 1) == uint32_t( m_ui8Outer[4] >> 1 ));
		}

		/**
		 * Writes the outer registers ($5000-$5FFF, decoded by A2-A0).  $5xx3 bit 7 locks all but $5xx2 in MMC3 mode; $5xx2 bit 7 locks its
		 *	own bits 7-4.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteOuter( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper224 * pmThis = reinterpret_cast<CMapper224 *>(_pvParm0);
			if ( _ui16Parm1 > 5 ) { return; }
			if ( _ui16Parm1 == 2 ) {
				if ( pmThis->m_ui8Outer[2] & 0x80 ) {
					pmThis->m_ui8Outer[2] = uint8_t( (pmThis->m_ui8Outer[2] & 0xF0) | (_ui8Val & 0x0F) );
				}
				else {
					pmThis->m_ui8Outer[2] = _ui8Val;
				}
			}
			else {
				if ( (pmThis->m_ui8Outer[3] & 0x80) && !pmThis->Gnrom() ) { return; }
				pmThis->m_ui8Outer[_ui16Parm1] = _ui8Val;
			}
			pmThis->UpdateBanks();
		}
	};

}	// namespace lsn
