/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 047 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004.h"

namespace lsn {

	/**
	 * Class CMapper047
	 * \brief Mapper 047 implementation.
	 *
	 * Description: Mapper 047 implementation.
	 */
	class CMapper047 : public CMapper004 {
	public :
		CMapper047() {}
		virtual ~CMapper047() {}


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
			CMapper004::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			m_ui8Block = 0;
		}

		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) override {
			CMapper004::ApplyMap( _pbCpuBus, _pbPpuBus );

			// ================
			// BANK-SELECT
			// ================
			// Outer block-select.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CCpuBus::NoRead, this, 0 );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper047::SelectBlock6000_7FFF, this, 0 );
			}


			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x8000; I < 0xA000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper047::Read_PGM<0>, this, uint16_t( I - 0x8000 ) );
			}
			for ( uint32_t I = 0xA000; I < 0xC000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper047::Read_PGM<1>, this, uint16_t( I - 0xA000 ) );
			}
			for ( uint32_t I = 0xC000; I < 0xE000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper047::Read_PGM<2>, this, uint16_t( I - 0xC000 ) );
			}
			for ( uint32_t I = 0xE000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper047::Read_PGM<3>, this, uint16_t( I - 0xE000 ) );
			}
			// PPU.
			if ( m_prRom->vChrRom.size() ) {
				for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
					switch ( I >> 10 ) {
						case 0 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper047::Read_CHR<0>, this, uint16_t( I & 0x3FF ) ); break; }
						case 1 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper047::Read_CHR<1>, this, uint16_t( I & 0x3FF ) ); break; }
						case 2 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper047::Read_CHR<2>, this, uint16_t( I & 0x3FF ) ); break; }
						case 3 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper047::Read_CHR<3>, this, uint16_t( I & 0x3FF ) ); break; }
						case 4 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper047::Read_CHR<4>, this, uint16_t( I & 0x3FF ) ); break; }
						case 5 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper047::Read_CHR<5>, this, uint16_t( I & 0x3FF ) ); break; }
						case 6 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper047::Read_CHR<6>, this, uint16_t( I & 0x3FF ) ); break; }
						case 7 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper047::Read_CHR<7>, this, uint16_t( I & 0x3FF ) ); break; }
					}
				}
			}
		}

		/**
		 * Called to inform the mapper of a reset.
		 */
		virtual void									Reset() override {
			CMapper004::Reset();
			m_ui8Block = 0;
		}


	protected :
		// == Members.
		/** The selected 128-kilobyte PGM/CHR block. */
		uint8_t											m_ui8Block = 0;


		// == Functions.
		/**
		 * Block select ($6000-$7FFF), writable only while MMC3 PGM RAM is enabled and not write-protected.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						SelectBlock6000_7FFF( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper047 * pmThis = reinterpret_cast<CMapper047 *>(_pvParm0);
			if ( (pmThis->m_ui8Reg1 & 0b11000000) == 0b10000000 ) {
				pmThis->m_ui8Block = _ui8Val & 0x01;
			}
		}

		/**
		 * Handles reads from an 8-kilobyte PGM window, translating the MMC3 bank into the selected block.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _uWindow The CPU window ($8000, $A000, $C000, $E000).
		 */
		template <unsigned _uWindow>
		static void LSN_FASTCALL						Read_PGM( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper047 * pmThis = reinterpret_cast<CMapper047 *>(_pvParm0);
			const bool bSwap = (pmThis->m_ui8Reg0 & 0b01000000) != 0;
			uint8_t ui8Bank;
			if constexpr ( _uWindow == 0 ) { ui8Bank = bSwap ? 0x0E : pmThis->m_ui8PgmBanks[0]; }
			else if constexpr ( _uWindow == 1 ) { ui8Bank = pmThis->m_ui8PgmBanks[1]; }
			else if constexpr ( _uWindow == 2 ) { ui8Bank = bSwap ? pmThis->m_ui8PgmBanks[0] : 0x0E; }
			else { ui8Bank = 0x0F; }
			size_t sBank = size_t( ui8Bank & 0x0F ) | (size_t( pmThis->m_ui8Block ) << 4);
			_ui8Ret = pmThis->m_prRom->vPrgRom.data()[(sBank * PgmBankSize() + _ui16Parm1) % pmThis->m_prRom->vPrgRom.size()];
		}

		/**
		 * Handles reads from a 1-kilobyte CHR window, translating the MMC3 bank into the selected block.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _uSlot The 1-kilobyte PPU slot (0-7).
		 */
		template <unsigned _uSlot>
		static void LSN_FASTCALL						Read_CHR( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper047 * pmThis = reinterpret_cast<CMapper047 *>(_pvParm0);
			uint8_t ui8Bank = (pmThis->m_ui8Reg0 & 0b10000000) ? pmThis->m_ui8ChrBanks[_uSlot^4] : pmThis->m_ui8ChrBanks[_uSlot];
			size_t sBank = size_t( ui8Bank & 0x7F ) | (size_t( pmThis->m_ui8Block ) << 7);
			_ui8Ret = pmThis->m_prRom->vChrRom.data()[(sBank * ChrBankSize() + _ui16Parm1) % pmThis->m_prRom->vChrRom.size()];
		}
	};

}	// namespace lsn
