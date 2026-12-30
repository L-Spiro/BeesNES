/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 254 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper254
	 * \brief Mapper 254 implementation.
	 *
	 * Description: Mapper 254 implementation.
	 */
	class CMapper254 : public CMapper004Multicart {
	public :
		CMapper254() {}
		virtual ~CMapper254() {}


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
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper254::ReadWram, this, uint16_t( I - 0x6000 ) );
			}
			for ( uint32_t I = 0x8000; I < 0xC000; ++I ) {
				if ( (I & 0x6001) == 0x0000 ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper254::Write8000, this, 0 );
				}
				else if ( (I & 0x6001) == 0x2001 ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper254::WriteA001, this, 0 );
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
		/** The XOR applied to WRAM reads (the last $A001 write). */
		uint8_t											m_ui8Xor = 0;
		/** Set by the first $8000 write; ends the WRAM-read XOR. */
		bool											m_bUnlocked = false;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Xor = 0;
			m_bUnlocked = false;
		}

		/**
		 * Reads the WRAM ($6000-$7FFF).  Until the first $8000 write, reads are XOR'd with the last $A001 value.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			const CMapper254 * pmThis = reinterpret_cast<const CMapper254 *>(_pvParm0);
			if ( pmThis->m_bUnlocked ) {
				CMapper004::Mapper004PgmRamRead( _pvParm0, _ui16Parm1, _pui8Data, _ui8Ret );
			}
			else {
				_ui8Ret = uint8_t( pmThis->m_ui8PrgRam[_ui16Parm1] ^ pmThis->m_ui8Xor );
			}
		}

		/**
		 * Bank select ($8000-$9FFE, even).  Ends the WRAM-read XOR.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write8000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper254 * pmThis = reinterpret_cast<CMapper254 *>(_pvParm0);
			pmThis->m_bUnlocked = true;
			SelectBank8000_9FFE_Multi( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
		}

		/**
		 * PGM RAM protect ($A001-$BFFF, odd).  Also sets the WRAM-read XOR.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteA001( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper254 * pmThis = reinterpret_cast<CMapper254 *>(_pvParm0);
			pmThis->m_ui8Xor = _ui8Val;
			CMapper004::SelectBankA001_BFFF( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
		}
	};

}	// namespace lsn
