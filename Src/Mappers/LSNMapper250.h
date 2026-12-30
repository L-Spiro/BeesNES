/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 250 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper250
	 * \brief Mapper 250 implementation.
	 *
	 * Description: Mapper 250 implementation.
	 */
	class CMapper250 : public CMapper004Multicart {
	public :
		CMapper250() {}
		virtual ~CMapper250() {}


		// == Functions.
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
			// MMC3 registers.
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper250::WriteMmc3, this, uint16_t( ((((I >> 12) & 0x06) | ((I >> 10) & 0x01)) << 8) | (I & 0xFF) ) );
			}
		}


	protected :
		// == Functions.
		/**
		 * Writes the MMC3 ($8000-$FFFF):  CPU A10 selects the even/odd register and CPU A7-A0 is the data.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteMmc3( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t /*_ui8Val*/ ) {
			CMapper250 * pmThis = reinterpret_cast<CMapper250 *>(_pvParm0);
			pmThis->Mmc3Write( unsigned( _ui16Parm1 >> 8 ), uint8_t( _ui16Parm1 ) );
		}
	};

}	// namespace lsn
