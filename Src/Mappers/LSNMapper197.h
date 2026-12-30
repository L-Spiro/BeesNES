/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 197 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper197
	 * \brief Mapper 197 implementation.
	 *
	 * Description: Mapper 197 implementation.
	 */
	class CMapper197 : public CMapper004Multicart {
	public :
		CMapper197() {}
		virtual ~CMapper197() {}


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
			if ( m_ui16Sub == 3 ) {
				for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper197::WriteOuter, this, uint16_t( I - 0x6000 ) );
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
		/** The outer-bank register ($6000-$7FFF, submapper 3). */
		uint8_t											m_ui8Outer = 0;
		/** The submapper (selects the MMC3 PA11 wiring; 3 adds the outer-bank register). */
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
			if ( m_ui16Sub == 3 && (m_ui8Outer & 0x08) ) {
				return (Mmc3PgmBank( _uWindow ) & 0x0F) | (uint32_t( m_ui8Outer & 0x01 ) << 4);
			}
			return Mmc3PgmBank( _uWindow );
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.  PPU A10 drives CHR A10 directly, PPU A11 drives MMC3 PA10, and MMC3 PA11 is
		 *	tied low (submappers 0 and 3), high (submapper 1), or to PPU A11 (submapper 2); the MMC3 output drives CHR A11-A18.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			const unsigned uA11 = (_uSlot >> 1) & 0x01;
			unsigned uPa11;
			switch ( m_ui16Sub ) {
				case 1 : {
					uPa11 = 1;
					break;
				}
				case 2 : {
					uPa11 = uA11;
					break;
				}
				default : {
					uPa11 = 0;
					break;
				}
			}
			const unsigned uMmc3Slot = (_uSlot & 0x04) | (uPa11 << 1) | uA11;
			return ((Mmc3ChrBank( uMmc3Slot ) & 0xFF) << 1) | (_uSlot & 0x01);
		}

		/**
		 * Writes the outer-bank register ($6000-$7FFF, submapper 3) through the MMC3's WRAM interface.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteOuter( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper197 * pmThis = reinterpret_cast<CMapper197 *>(_pvParm0);
			CMapper004::Mapper004PgmRamWrite( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
			if ( pmThis->Mmc3WramWritable() ) {
				pmThis->m_ui8Outer = _ui8Val;
				pmThis->UpdateBanks();
			}
		}
	};

}	// namespace lsn
