/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 552 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper082.h"

namespace lsn {

	/**
	 * Class CMapper552
	 * \brief Mapper 552 implementation.
	 *
	 * Description: Mapper 552 implementation.
	 */
	class CMapper552 : public CMapper082 {
	public :
		CMapper552() {
		}
		virtual ~CMapper552() {
		}


		// == Functions.
		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) {
			CMapper082::ApplyMap( _pbCpuBus, _pbPpuBus );

			// ================
			// BANK-SELECT
			// ================
			// PGM bank-select.
			for ( uint32_t I = 0x7EFA; I < 0x7EFD; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper552::SelectPgmBank7EFA_7EFC, this, uint16_t( I - 0x7EFA ) );
			}
		}


	protected :
		// == Functions.
		/**
		 * Selects an 8-kilobyte PGM bank.  Bits 5-0 are PGM A13-A18 in reverse order (bit 5 = A13, bit 0 = A18).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						SelectPgmBank7EFA_7EFC( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper552 * pmThis = reinterpret_cast<CMapper552 *>(_pvParm0);
			uint8_t ui8Bank = 0;
			for ( uint8_t I = 0; I < 6; ++I ) {
				ui8Bank |= uint8_t( ((_ui8Val >> I) & 1) << (5 - I) );
			}
			pmThis->SetPgmBank<PgmBankSize()>( _ui16Parm1, ui8Bank );
		}
	};

}	// namespace lsn
