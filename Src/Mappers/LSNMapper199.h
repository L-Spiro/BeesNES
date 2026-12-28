/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 199 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper199
	 * \brief Mapper 199 implementation.
	 *
	 * Description: Mapper 199 implementation.
	 */
	class CMapper199 : public CMapper004Multicart {
	public :
		CMapper199() {}
		virtual ~CMapper199() {
			SaveWram();
		}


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
			std::memset( m_ui8Wram, 0, sizeof( m_ui8Wram ) );
			m_bSubclassBattery = true;
			LoadBatteryRam( m_ui8Wram, sizeof( m_ui8Wram ) );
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
			for ( uint32_t I = 0x5000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper199::ReadWram, this, uint16_t( I - 0x5000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper199::WriteWram, this, uint16_t( I - 0x5000 ) );
			}
		}

		/**
		 * Called to inform the mapper of a reset.
		 **/
		virtual void									Reset() override {
			SaveWram();
			CMapper004Multicart::Reset();
		}


	protected :
		// == Members.
		/** The 12 kilobytes of battery-backed RAM mapped at $5000-$7FFF. */
		uint8_t											m_ui8Wram[12*1024];


		// == Functions.
		/**
		 * Saves the battery-backed RAM.
		 */
		void											SaveWram() {
			SaveBatteryRam( m_ui8Wram, sizeof( m_ui8Wram ) );
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.  The 8 kilobytes of CHR RAM are not banked.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			if ( !m_prRom->vChrRom.size() ) { return _uSlot; }
			return Mmc3ChrBank( _uSlot );
		}

		/**
		 * Reads the RAM at $5000-$7FFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			const CMapper199 * pmThis = reinterpret_cast<const CMapper199 *>(_pvParm0);
			_ui8Ret = pmThis->m_ui8Wram[_ui16Parm1];
		}

		/**
		 * Writes the RAM at $5000-$7FFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper199 * pmThis = reinterpret_cast<CMapper199 *>(_pvParm0);
			pmThis->m_ui8Wram[_ui16Parm1] = _ui8Val;
		}
	};

}	// namespace lsn
