/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 198 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper198
	 * \brief Mapper 198 implementation.
	 *
	 * Description: Mapper 198 implementation.
	 */
	class CMapper198 : public CMapper004Multicart {
	public :
		CMapper198() {}
		virtual ~CMapper198() {}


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
			std::memset( m_ui8Ram5000, 0, sizeof( m_ui8Ram5000 ) );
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
			// FIXED BANKS
			// ================
			// RAM.
			for ( uint32_t I = 0x5000; I < 0x6000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper198::Read5000, this, uint16_t( I - 0x5000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper198::Write5000, this, uint16_t( I - 0x5000 ) );
			}
		}


	protected :
		// == Members.
		/** The 4 kilobytes of non-battery-backed RAM at $5000-$5FFF. */
		uint8_t											m_ui8Ram5000[4*1024];


		// == Functions.
		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.  Banks $40 and up are in the second (128-kilobyte) chip, so they become
		 *	$40-$4F; the MMC3's fixed banks ($FE/$FF) become $4E/$4F.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			const uint32_t ui32Bank = Mmc3PgmBank( _uWindow );
			return (ui32Bank >= 0x40) ? (0x40 | (ui32Bank & 0x0F)) : ui32Bank;
		}

		/**
		 * Reads the RAM at $5000-$5FFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read5000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			const CMapper198 * pmThis = reinterpret_cast<const CMapper198 *>(_pvParm0);
			_ui8Ret = pmThis->m_ui8Ram5000[_ui16Parm1];
		}

		/**
		 * Writes the RAM at $5000-$5FFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write5000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper198 * pmThis = reinterpret_cast<CMapper198 *>(_pvParm0);
			pmThis->m_ui8Ram5000[_ui16Parm1] = _ui8Val;
		}
	};

}	// namespace lsn
