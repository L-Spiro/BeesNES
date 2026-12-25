/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 052 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper052
	 * \brief Mapper 052 implementation.
	 *
	 * Description: Mapper 052 implementation.
	 */
	class CMapper052 : public CMapper004Multicart {
	public :
		CMapper052() {}
		virtual ~CMapper052() {}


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
			m_ui16Sub = _rRom.riInfo.ui16SubMapper;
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
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper052::WriteOuter, this, uint16_t( I - 0x6000 ) );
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
		/** The outer register ($6000-$7FFF). */
		uint8_t											m_ui8Outer = 0;
		/** The NES 2.0 submapper. */
		uint16_t										m_ui16Sub = 0;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Outer = 0;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			const uint32_t ui32Mmc3 = Mmc3PgmBank( _uWindow );
			const uint32_t ui32A19 = uint32_t( (m_ui8Outer >> 2) & 0x01 ) << 6;
			if ( m_ui8Outer & 0x08 ) {
				return (ui32Mmc3 & 0x0F) | (uint32_t( m_ui8Outer & 0x03 ) << 4) | ui32A19;
			}
			return (ui32Mmc3 & 0x1F) | (uint32_t( m_ui8Outer & 0x02 ) << 4) | ui32A19;
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			if ( ChrIsRam( _uSlot ) && m_prRom->vChrRom.size() ) { return _uSlot; }
			const uint32_t ui32Mmc3 = Mmc3ChrBank( _uSlot );
			const uint32_t ui32A19 = uint32_t( (m_ui8Outer >> 2) & 0x01 ) << 9;
			if ( m_ui8Outer & 0x40 ) {
				return (ui32Mmc3 & 0x7F) | (uint32_t( (m_ui8Outer >> 4) & 0x03 ) << 7) | ui32A19;
			}
			return (ui32Mmc3 & 0xFF) | (uint32_t( (m_ui8Outer >> 5) & 0x01 ) << 8) | ui32A19;
		}

		/**
		 * Determines whether a PPU window is mapped to CHR RAM: always without CHR ROM, and on submapper 13 when PGM A17 and A18 are both 1.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns true if the window is CHR RAM.
		 */
		virtual bool									ChrIsRam( unsigned _uSlot ) const override {
			if ( m_ui16Sub == 13 && (m_ui8Outer & 0x03) == 0x03 ) { return true; }
			return CMapper004Multicart::ChrIsRam( _uSlot );
		}

		/**
		 * Writes the outer register ($6000-$7FFF) while MMC3 PGM RAM is enabled and writable and the register is not locked (bit 7).
		 *	Otherwise the write goes to PGM RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteOuter( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper052 * pmThis = reinterpret_cast<CMapper052 *>(_pvParm0);
			if ( !(pmThis->m_ui8Outer & 0x80) && pmThis->Mmc3WramWritable() ) {
				pmThis->m_ui8Outer = _ui8Val;
				pmThis->UpdateBanks();
				return;
			}
			CMapper004::Mapper004PgmRamWrite( static_cast<CMapper004 *>(pmThis), _ui16Parm1, _pui8Data, _ui8Val );
		}
	};

}	// namespace lsn
