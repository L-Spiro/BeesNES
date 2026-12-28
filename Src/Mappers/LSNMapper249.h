/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 249 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper249
	 * \brief Mapper 249 implementation.
	 *
	 * Description: Mapper 249 implementation.
	 */
	class CMapper249 : public CMapper004Multicart {
	public :
		CMapper249() {}
		virtual ~CMapper249() {}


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
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper249::Write5000, this, 0 );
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
		/** The scrambling pattern ($5000 bits 2-0; PGM uses bits 1-0). */
		uint8_t											m_ui8Pattern = 0;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Pattern = 0;
		}

		/**
		 * Translates bank bits through the T9552's scrambling.  For each MMC3 address line, the row whose current-pattern entry is that line
		 *	is found, and that row's pattern-0 entry gives the line in the ROM file (iNES mapper 249 stores banks as they appear with $5000=$00).
		 *
		 * \param _ui32Bank The MMC3 bank.
		 * \param _ui32Shift The bank bit of the first scrambled address line.
		 * \param _pui8Table The scrambling table, _ui32Lines entries per pattern.
		 * \param _ui32Lines The number of scrambled address lines.
		 * \param _ui32Pattern The current pattern.
		 * \return Returns the bank in the ROM file.
		 */
		static inline uint32_t							Scramble( uint32_t _ui32Bank, uint32_t _ui32Shift, const uint8_t * _pui8Table, uint32_t _ui32Lines, uint32_t _ui32Pattern ) {
			const uint8_t * pui8Cur = _pui8Table + _ui32Pattern * _ui32Lines;
			uint32_t ui32Out = _ui32Bank & ~(((1U << _ui32Lines) - 1) << _ui32Shift);
			for ( uint32_t K = 0; K < _ui32Lines; ++K ) {
				if ( !(_ui32Bank & (1U << (K + _ui32Shift))) ) { continue; }
				for ( uint32_t R = 0; R < _ui32Lines; ++R ) {
					if ( pui8Cur[R] == K ) {
						ui32Out |= 1U << (_pui8Table[R] + _ui32Shift);
						break;
					}
				}
			}
			return ui32Out;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			static const uint8_t ui8Prg[4*4] = {
				2, 3, 1, 0,
				3, 2, 0, 1,
				0, 1, 2, 3,
				1, 0, 3, 2,
			};
			return Scramble( Mmc3PgmBank( _uWindow ), 1, ui8Prg, 4, m_ui8Pattern & 0x03 );
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			static const uint8_t ui8Chr[8*6] = {
				3, 0, 4, 5, 2, 1,
				2, 3, 1, 0, 5, 4,
				0, 1, 2, 3, 4, 5,
				4, 2, 0, 1, 5, 3,
				3, 1, 5, 4, 0, 2,
				2, 0, 3, 4, 5, 1,
				1, 4, 2, 3, 0, 5,
				0, 3, 4, 5, 1, 2,
			};
			if ( !m_prRom->vChrRom.size() ) { return Mmc3ChrBank( _uSlot ); }
			return Scramble( Mmc3ChrBank( _uSlot ), 2, ui8Chr, 6, m_ui8Pattern & 0x07 );
		}

		/**
		 * Selects the scrambling pattern ($5000, mask $F000).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write5000( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper249 * pmThis = reinterpret_cast<CMapper249 *>(_pvParm0);
			pmThis->m_ui8Pattern = _ui8Val & 0x07;
			pmThis->UpdateBanks();
		}
	};

}	// namespace lsn
