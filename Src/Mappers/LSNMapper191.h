/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 191 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper191
	 * \brief Mapper 191 implementation.
	 *
	 * Description: Mapper 191 implementation.
	 */
	class CMapper191 : public CMapper004Multicart {
	public :
		CMapper191() {}
		virtual ~CMapper191() {}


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
			m_bOuterReg = _rRom.riInfo.bNes20 ? (_rRom.riInfo.ui16SubMapper == 1) : (_rRom.vChrRom.size() >= 256 * 1024);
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
			if ( m_bOuterReg ) {
				for ( uint32_t I = 0x90AA; I < 0xA000; I += 0x100 ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper191::WriteOuter, this, 0 );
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
		/** The outer register ($90AA, mask $F0FF). */
		uint8_t											m_ui8Outer = 0;
		/** The outer register is present (submapper 1). */
		bool											m_bOuterReg = false;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Outer = 0;
		}

		/**
		 * Determines whether CHR RAM switching is enabled (always on submapper 0, otherwise when the outer register is 3).
		 *
		 * \return Returns true if MMC3 CHR A17 selects CHR RAM.
		 */
		inline bool										RamSwitching() const {
			return !m_bOuterReg || (m_ui8Outer & 0x03) == 0x03;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			const uint32_t ui32Mmc3 = Mmc3PgmBank( _uWindow );
			if ( !m_bOuterReg || _uWindow < 2 ) { return ui32Mmc3; }
			return (ui32Mmc3 & ~uint32_t( 0x06 )) | (uint32_t( m_ui8Outer & 0x03 ) << 1);
		}

		/**
		 * Determines whether a PPU window is mapped to CHR RAM (MMC3 CHR A17 = 1 while RAM switching is enabled).
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns true if the window is CHR RAM.
		 */
		virtual bool									ChrIsRam( unsigned _uSlot ) const override {
			if ( CMapper004Multicart::ChrIsRam( _uSlot ) ) { return true; }
			return RamSwitching() && (Mmc3ChrBank( _uSlot ) & 0x80);
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			const uint32_t ui32Mmc3 = Mmc3ChrBank( _uSlot );
			if ( !m_prRom->vChrRom.size() ) { return ui32Mmc3; }
			if ( RamSwitching() ) {
				return (ui32Mmc3 & 0x80) ? (ui32Mmc3 & 0x01) : (ui32Mmc3 & 0x7F);
			}
			return (ui32Mmc3 & 0x7F) | 0x80;
		}

		/**
		 * Writes the outer register ($90AA, mask $F0FF).  The write also reaches the MMC3's bank-select register.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteOuter( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper191 * pmThis = reinterpret_cast<CMapper191 *>(_pvParm0);
			CMapper004::SelectBank8000_9FFE( static_cast<CMapper004 *>(pmThis), _ui16Parm1, _pui8Data, _ui8Val );
			pmThis->m_ui8Outer = _ui8Val & 0x03;
			pmThis->UpdateBanks();
		}
	};

}	// namespace lsn
