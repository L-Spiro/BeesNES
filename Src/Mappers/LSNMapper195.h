/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 195 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper195
	 * \brief Mapper 195 implementation.
	 *
	 * Description: Mapper 195 implementation.
	 */
	class CMapper195 : public CMapper004Multicart {
	public :
		CMapper195() {}
		virtual ~CMapper195() {}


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
			// CHR-RAM control (latched from writes to CHR ROM).
			for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
				switch ( I >> 10 ) {
					case 0 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper195::Write_CHR195<0>, this, uint16_t( I & 0x3FF ) ); break; }
					case 1 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper195::Write_CHR195<1>, this, uint16_t( I & 0x3FF ) ); break; }
					case 2 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper195::Write_CHR195<2>, this, uint16_t( I & 0x3FF ) ); break; }
					case 3 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper195::Write_CHR195<3>, this, uint16_t( I & 0x3FF ) ); break; }
					case 4 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper195::Write_CHR195<4>, this, uint16_t( I & 0x3FF ) ); break; }
					case 5 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper195::Write_CHR195<5>, this, uint16_t( I & 0x3FF ) ); break; }
					case 6 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper195::Write_CHR195<6>, this, uint16_t( I & 0x3FF ) ); break; }
					case 7 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper195::Write_CHR195<7>, this, uint16_t( I & 0x3FF ) ); break; }
				}
			}
			for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
				switch ( I >> 10 ) {
					case 0 : { _pbPpuBus->SetDebugWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<0>, this, uint16_t( I & 0x3FF ) ); break; }
					case 1 : { _pbPpuBus->SetDebugWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<1>, this, uint16_t( I & 0x3FF ) ); break; }
					case 2 : { _pbPpuBus->SetDebugWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<2>, this, uint16_t( I & 0x3FF ) ); break; }
					case 3 : { _pbPpuBus->SetDebugWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<3>, this, uint16_t( I & 0x3FF ) ); break; }
					case 4 : { _pbPpuBus->SetDebugWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<4>, this, uint16_t( I & 0x3FF ) ); break; }
					case 5 : { _pbPpuBus->SetDebugWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<5>, this, uint16_t( I & 0x3FF ) ); break; }
					case 6 : { _pbPpuBus->SetDebugWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<6>, this, uint16_t( I & 0x3FF ) ); break; }
					case 7 : { _pbPpuBus->SetDebugWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<7>, this, uint16_t( I & 0x3FF ) ); break; }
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
		/** The CHR-RAM control byte, latched from writes to CHR ROM (power-on $80). */
		uint8_t											m_ui8Control = 0x80;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Control = 0x80;
		}

		/**
		 * Gets the first MMC3 CHR bank and the number of banks of the CHR-RAM window selected by the control byte.
		 *
		 * \param _ui32First Receives the first 1-kilobyte bank.
		 * \param _ui32Count Receives the number of 1-kilobyte banks (0 = CHR ROM only).
		 */
		inline void										RamWindow( uint32_t &_ui32First, uint32_t &_ui32Count ) const {
			_ui32First = 0;
			_ui32Count = 0;
			if ( m_ui8Control & 0x10 ) { return; }
			switch ( m_ui8Control & 0xCA ) {
				case 0x80 : { _ui32First = 0x28; _ui32Count = 4; break; }
				case 0x82 : { _ui32First = 0x00; _ui32Count = 4; break; }
				case 0x88 : { _ui32First = 0x4C; _ui32Count = 4; break; }
				case 0x8A : { _ui32First = 0x64; _ui32Count = 4; break; }
				case 0xC0 : { _ui32First = 0x46; _ui32Count = 2; break; }
				case 0xC2 : { _ui32First = 0x7C; _ui32Count = 2; break; }
				case 0xC8 : { _ui32First = 0x0A; _ui32Count = 2; break; }
				default : {}
			}
		}

		/**
		 * Determines whether a PPU window is mapped to CHR RAM.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns true if the window is CHR RAM.
		 */
		virtual bool									ChrIsRam( unsigned _uSlot ) const override {
			if ( CMapper004Multicart::ChrIsRam( _uSlot ) ) { return true; }
			uint32_t ui32First, ui32Count;
			RamWindow( ui32First, ui32Count );
			const uint32_t ui32Bank = Mmc3ChrBank( _uSlot );
			return ui32Bank >= ui32First && ui32Bank < ui32First + ui32Count;
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window:  the MMC3 bank for CHR ROM, or CHR A12-A10 for CHR RAM (only 8 kilobytes of the
		 *	RAM are addressable).
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			const uint32_t ui32Bank = Mmc3ChrBank( _uSlot );
			if ( m_prRom->vChrRom.size() && ChrIsRam( _uSlot ) ) { return ui32Bank & 0x07; }
			return ui32Bank;
		}

		/**
		 * Writes a pattern table.  Writes to CHR RAM store normally; writes to CHR ROM with bit 7 set load the CHR-RAM control byte.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 * \tparam _uSlot The PPU window (0-7).
		 */
		template <unsigned _uSlot>
		static void LSN_FASTCALL						Write_CHR195( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper195 * pmThis = reinterpret_cast<CMapper195 *>(_pvParm0);
			if ( pmThis->m_bChrRamWindow[_uSlot] ) {
				CMapper004Multicart::Write_CHR<_uSlot>( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
			}
			else if ( _ui8Val & 0x80 ) {
				pmThis->m_ui8Control = _ui8Val;
				pmThis->UpdateBanks();
			}
		}
	};

}	// namespace lsn
