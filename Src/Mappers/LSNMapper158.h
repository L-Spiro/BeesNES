/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 158 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper064.h"

namespace lsn {

	/**
	 * Class CMapper158
	 * \brief Mapper 158 implementation.
	 *
	 * Description: Mapper 158 implementation.
	 */
	class CMapper158 : public CMapper064 {
	public :
		CMapper158() {}
		virtual ~CMapper158() {}


		// == Functions.
		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) override {
			CMapper064::ApplyMap( _pbCpuBus, _pbPpuBus );

			// ================
			// MIRRORING
			// ================
			for ( uint32_t I = LSN_PPU_NAMETABLES; I < LSN_PPU_MEM_FULL_SIZE; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper158::Read_Nametable, this, uint16_t( I ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper158::Write_Nametable, this, uint16_t( I ) );
			}
		}


	protected :
		// == Functions.
		/**
		 * Calculates the physical CIRAM address for a given PPU address.  CIRAM A10 is CHR A17 of the 1-kilobyte CHR bank that the same
		 *	address would select in the $0000-$0FFF pattern window.
		 * 
		 * \param _ui16Addr The PPU address to translate.
		 * \return Returns the translated physical CIRAM address.
		 */
		inline uint16_t									GetCiramAddress( uint16_t _ui16Addr ) const {
			uint16_t ui16Slot = uint16_t( (_ui16Addr >> 10) & 0x03 );
			if ( m_ui8BankSelect & 0b10000000 ) { ui16Slot |= 0x04; }
			const bool b1k = (m_ui8BankSelect & 0b00100000) != 0;
			uint8_t ui8RawBank;
			switch ( ui16Slot ) {
				case 0 : { ui8RawBank = m_ui8Regs[0]; break; }
				case 1 : { ui8RawBank = b1k ? m_ui8Regs[8] : m_ui8Regs[0]; break; }
				case 2 : { ui8RawBank = m_ui8Regs[1]; break; }
				case 3 : { ui8RawBank = b1k ? m_ui8Regs[9] : m_ui8Regs[1]; break; }
				default : { ui8RawBank = m_ui8Regs[ui16Slot - 2]; break; }
			}
			uint16_t ui16A10 = (ui8RawBank & 0x80) ? 0x0400 : 0x0000;
			return LSN_PPU_NAMETABLES | ui16A10 | (_ui16Addr & 0x03FF);
		}

		/**
		 * Handles reads from $2000-$3FFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read_Nametable( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			CMapper158 * pmThis = reinterpret_cast<CMapper158 *>(_pvParm0);
			_ui8Ret = _pui8Data[pmThis->GetCiramAddress( _ui16Parm1 )];
		}

		/**
		 * Handles writes to $2000-$3FFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write_Nametable( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper158 * pmThis = reinterpret_cast<CMapper158 *>(_pvParm0);
			_pui8Data[pmThis->GetCiramAddress( _ui16Parm1 )] = _ui8Val;
		}
	};

}	// namespace lsn
