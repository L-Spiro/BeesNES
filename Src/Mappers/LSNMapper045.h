/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 045 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper045
	 * \brief Mapper 045 implementation.
	 *
	 * Description: Mapper 045 implementation.
	 */
	class CMapper045 : public CMapper004Multicart {
	public :
		CMapper045() {}
		virtual ~CMapper045() {}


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
			for ( uint32_t I = 0x6000; I < 0x7000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper045::WriteOuter, this, uint16_t( I - 0x6000 ) );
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
		/** Outer registers #0-#3 (CHR-OR, PGM-OR, CHR-AND and high bits, PGM-AND and lock). */
		uint8_t											m_ui8Outer[4];
		/** The outer register the next $6000 write goes to. */
		uint8_t											m_ui8Index = 0;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Outer[0] = 0x00;
			m_ui8Outer[1] = 0x00;
			m_ui8Outer[2] = 0x0F;
			m_ui8Outer[3] = 0x00;
			m_ui8Index = 0;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			uint32_t ui32And = 0x3F ^ (m_ui8Outer[3] & 0x3F);
			return (Mmc3PgmBank( _uWindow ) & ui32And) | m_ui8Outer[1] | (uint32_t( m_ui8Outer[2] & 0xC0 ) << 2);
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			if ( !m_prRom->vChrRom.size() ) { return Mmc3ChrBank( _uSlot ); }
			uint32_t ui32And = 0xFF >> (0x0F - (m_ui8Outer[2] & 0x0F));
			return (Mmc3ChrBank( _uSlot ) & ui32And) | m_ui8Outer[0] | (uint32_t( m_ui8Outer[2] & 0xF0 ) << 4);
		}

		/**
		 * Writes $6000-$6FFF.  Even addresses load the outer registers in sequence (#0-#3) unless locked, odd addresses reset them; locked
		 *	writes and odd addresses go to PGM RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteOuter( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper045 * pmThis = reinterpret_cast<CMapper045 *>(_pvParm0);
			if ( _ui16Parm1 & 0x0001 ) {
				pmThis->ResetOuter();
				pmThis->UpdateBanks();
			}
			else if ( !(pmThis->m_ui8Outer[3] & 0x80) ) {
				pmThis->m_ui8Outer[pmThis->m_ui8Index] = _ui8Val;
				pmThis->m_ui8Index = (pmThis->m_ui8Index + 1) & 0x03;
				pmThis->UpdateBanks();
				return;
			}
			CMapper004::Mapper004PgmRamWrite( static_cast<CMapper004 *>(pmThis), _ui16Parm1, _pui8Data, _ui8Val );
		}
	};

}	// namespace lsn
