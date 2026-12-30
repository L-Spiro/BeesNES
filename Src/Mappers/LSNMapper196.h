/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 196 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper196
	 * \brief Mapper 196 implementation.
	 *
	 * Description: Mapper 196 implementation.
	 */
	class CMapper196 : public CMapper004Multicart {
	public :
		CMapper196() {}
		virtual ~CMapper196() {}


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
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper196::WritePgm, this, uint16_t( I - 0x6000 ) );
			}
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				unsigned uA0;
				switch ( m_ui16Sub ) {
					case 1 : {}
					case 3 : {
						uA0 = (I >> 1) & 0x01;
						break;
					}
					case 2 : {
						uA0 = (I >> 2) & 0x01;
						break;
					}
					default : {
						uA0 = (I & 0x0F) ? 1 : 0;
						break;
					}
				}
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper196::WriteMmc3, this, uint16_t( ((I >> 12) & 0x06) | uA0 ) );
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
		/** The mapper 189-style 32-kilobyte PGM bank register ($6000-$7FFF). */
		uint8_t											m_ui8Pgm = 0;
		/** If true, mapper 189-style PGM banking is in use. */
		bool											m_bPgm32 = false;
		/** The submapper (0 = heuristic, 1 = A1, 2 = A2, 3 = A1 with mapper 189-style PGM banking). */
		uint16_t										m_ui16Sub = 0;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Pgm = 0;
			m_bPgm32 = m_ui16Sub == 3;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			if ( m_bPgm32 ) {
				return (uint32_t( (m_ui8Pgm | (m_ui8Pgm >> 4)) & 0x0F ) << 2) | _uWindow;
			}
			return Mmc3PgmBank( _uWindow );
		}

		/**
		 * Writes the mapper 189-style PGM register ($6000-$7FFF).  Submapper 0 switches to 32-kilobyte banking on the first write; submappers
		 *	1 and 2 have no such register.  The write also reaches the MMC3's WRAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WritePgm( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper196 * pmThis = reinterpret_cast<CMapper196 *>(_pvParm0);
			CMapper004::Mapper004PgmRamWrite( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
			if ( pmThis->m_ui16Sub == 0 || pmThis->m_ui16Sub == 3 ) {
				pmThis->m_ui8Pgm = _ui8Val;
				pmThis->m_bPgm32 = true;
				pmThis->UpdateBanks();
			}
		}

		/**
		 * Writes the MMC3 ($8000-$FFFF) with its A0 input taken from another CPU address line.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteMmc3( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			reinterpret_cast<CMapper196 *>(_pvParm0)->Mmc3Write( _ui16Parm1, _ui8Val );
		}
	};

}	// namespace lsn
