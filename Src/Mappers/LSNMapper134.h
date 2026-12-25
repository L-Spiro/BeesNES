/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 134 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper134
	 * \brief Mapper 134 implementation.
	 *
	 * Description: Mapper 134 implementation.
	 */
	class CMapper134 : public CMapper004Multicart {
	public :
		CMapper134() {}
		virtual ~CMapper134() {}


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
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper134::WriteOuter, this, uint16_t( I - 0x6000 ) );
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
		/** The outer registers $6000-$6003. */
		uint8_t											m_ui8Outer[4];


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			std::memset( m_ui8Outer, 0, sizeof( m_ui8Outer ) );
			m_bPgmReadsConstant = false;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			uint32_t ui32Mmc3;
			if ( m_ui8Outer[1] & 0x80 ) {
				const uint32_t ui32B0 = Mmc3PgmBank( 0 );
				const uint32_t ui32A14 = (m_ui8Outer[1] & 0x08) ? (ui32B0 & 0x02) : (_uWindow & 0x02);
				ui32Mmc3 = (ui32B0 & ~uint32_t( 3 )) | ui32A14 | (_uWindow & 0x01);
			}
			else {
				ui32Mmc3 = Mmc3PgmBank( _uWindow );
			}
			const uint32_t ui32Mask = (m_ui8Outer[1] & 0x04) ? 0x0F : 0x1F;
			const uint32_t ui32Base = (uint32_t( m_ui8Outer[1] & 0x03 ) << 4) | (uint32_t( (m_ui8Outer[0] >> 4) & 0x01 ) << 6);
			return (ui32Mmc3 & ui32Mask) | (ui32Base & ~ui32Mask);
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			const uint32_t ui32Mmc3 = (m_ui8Outer[0] & 0x08) ? ((uint32_t( m_ui8Outer[2] ) << 3) | _uSlot) : Mmc3ChrBank( _uSlot );
			const uint32_t ui32Mask = (m_ui8Outer[1] & 0x40) ? 0x7F : 0xFF;
			const uint32_t ui32Base = (uint32_t( (m_ui8Outer[1] >> 4) & 0x03 ) << 7) | (uint32_t( (m_ui8Outer[0] >> 5) & 0x01 ) << 9);
			return (ui32Mmc3 & ui32Mask) | (ui32Base & ~ui32Mask);
		}

		/**
		 * Writes the outer registers ($6000-$7FFF, mask $E003).  $6000 bit 7 locks them until reset, except $6002 bits 1-0.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteOuter( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper134 * pmThis = reinterpret_cast<CMapper134 *>(_pvParm0);
			const uint16_t ui16Reg = _ui16Parm1 & 0x03;
			if ( pmThis->m_ui8Outer[0] & 0x80 ) {
				if ( ui16Reg != 2 ) { return; }
				pmThis->m_ui8Outer[2] = uint8_t( (pmThis->m_ui8Outer[2] & ~0x03) | (_ui8Val & 0x03) );
			}
			else {
				pmThis->m_ui8Outer[ui16Reg] = _ui8Val;
			}
			pmThis->m_bPgmReadsConstant = (pmThis->m_ui8Outer[0] & 0x40) != 0;
			pmThis->UpdateBanks();
		}
	};

}	// namespace lsn
