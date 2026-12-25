/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 252 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper023.h"

namespace lsn {

	/**
	 * Class CMapper252
	 * \brief Mapper 252 implementation.
	 *
	 * Description: Mapper 252 implementation.
	 */
	class CMapper252 : public CMapper023 {
	public :
		CMapper252() {
		}
		virtual ~CMapper252() {
		}


		// == Functions.
		/**
		 * Initializes the mapper with the ROM data.  This is usually to allow the mapper to extract information such as the number of banks it has, as well as make copies of any data it needs to run.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 * \param _ppbPpuBase A pointer to the PPU.
		 * \param _piInter A pointer to the interrupt handler.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) override {
			CMapper023::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			m_pcPcbClass = CDatabase::LSN_PC_VRC4e;
			std::memset( m_ui8ChrRam, 0, sizeof( m_ui8ChrRam ) );
			m_bChrRamLocked = false;
			Configure();
		}

		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) override {
			CMapper023::ApplyMap( _pbCpuBus, _pbPpuBus );

			// ================
			// SWAPPABLE BANKS
			// ================
			// PPU.
			for ( uint32_t I = 0x0000; I < 0x0400; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper252::ChrRead<0>, this, uint16_t( I - 0x0000 ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper252::ChrWrite<0>, this, uint16_t( I - 0x0000 ) );
			}
			for ( uint32_t I = 0x0400; I < 0x0800; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper252::ChrRead<1>, this, uint16_t( I - 0x0400 ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper252::ChrWrite<1>, this, uint16_t( I - 0x0400 ) );
			}
			for ( uint32_t I = 0x0800; I < 0x0C00; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper252::ChrRead<2>, this, uint16_t( I - 0x0800 ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper252::ChrWrite<2>, this, uint16_t( I - 0x0800 ) );
			}
			for ( uint32_t I = 0x0C00; I < 0x1000; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper252::ChrRead<3>, this, uint16_t( I - 0x0C00 ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper252::ChrWrite<3>, this, uint16_t( I - 0x0C00 ) );
			}
			for ( uint32_t I = 0x1000; I < 0x1400; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper252::ChrRead<4>, this, uint16_t( I - 0x1000 ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper252::ChrWrite<4>, this, uint16_t( I - 0x1000 ) );
			}
			for ( uint32_t I = 0x1400; I < 0x1800; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper252::ChrRead<5>, this, uint16_t( I - 0x1400 ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper252::ChrWrite<5>, this, uint16_t( I - 0x1400 ) );
			}
			for ( uint32_t I = 0x1800; I < 0x1C00; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper252::ChrRead<6>, this, uint16_t( I - 0x1800 ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper252::ChrWrite<6>, this, uint16_t( I - 0x1800 ) );
			}
			for ( uint32_t I = 0x1C00; I < 0x2000; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper252::ChrRead<7>, this, uint16_t( I - 0x1C00 ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper252::ChrWrite<7>, this, uint16_t( I - 0x1C00 ) );
			}
			// RAM.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper023::ReadWram<false>, this, uint16_t( I - 0x6000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper023::WriteWram<false>, this, uint16_t( I - 0x6000 ) );
			}


			// ================
			// BANK-SELECT
			// ================
			if ( m_bLockable ) {
				for ( uint32_t I = 0xB000; I <= 0xBFFF; ++I ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper252::SelectChrBankB000_BFFF, this, uint16_t( I ) );
				}
			}
		}


	protected :
		// == Members.
		/** The 2 KiB of CHR RAM. */
		uint8_t											m_ui8ChrRam[2*1024];
		/** The first of the 2 consecutive 1 KiB CHR page numbers that select CHR RAM. */
		uint8_t											m_ui8RamPage = 6;
		/** If true, CHR register 0 values $88/$C8 lock/unlock the CHR RAM pages. */
		bool											m_bLockable = false;
		/** If true, the CHR RAM page numbers select CHR ROM. */
		bool											m_bChrRamLocked = false;


		// == Functions.
		/**
		 * Selects the board features: 1 KiB CHR pages 6 and 7 are CHR RAM.
		 */
		virtual void									Configure() {
			m_ui8RamPage = 6;
			m_bLockable = false;
		}

		/**
		 * Gets the 9-bit CHR bank in a 1 KiB slot.
		 *
		 * \param _sSlot The slot (0-7).
		 * \return Returns the bank number built from the slot's low and high registers.
		 */
		inline uint16_t									ChrPage( size_t _sSlot ) const {
			return uint16_t( m_ui8ChrBanksVrc[_sSlot*2+0] | (uint16_t( m_ui8ChrBanksVrc[_sSlot*2+1] ) << 4) );
		}

		/**
		 * Determines whether a 1 KiB slot currently maps CHR RAM.
		 *
		 * \param _sSlot The slot (0-7).
		 * \return Returns true if the slot's page selects CHR RAM.
		 */
		inline bool										SlotIsRam( size_t _sSlot ) const {
			const uint8_t ui8Low = uint8_t( ChrPage( _sSlot ) );
			return (ui8Low & 0xFE) == m_ui8RamPage && !m_bChrRamLocked;
		}

		/**
		 * Reads a 1 KiB CHR slot from CHR ROM or CHR RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _sSlot The slot (0-7).
		 */
		template <size_t _sSlot>
		static void LSN_FASTCALL						ChrRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper252 * pmThis = reinterpret_cast<CMapper252 *>(_pvParm0);
			const uint16_t ui16Page = pmThis->ChrPage( _sSlot );
			if ( pmThis->SlotIsRam( _sSlot ) ) {
				_ui8Ret = pmThis->m_ui8ChrRam[(ui16Page&1)*ChrBankSize()+_ui16Parm1];
			}
			else {
				_ui8Ret = pmThis->m_pui8ChrData[(size_t( ui16Page )*ChrBankSize()+_ui16Parm1)%pmThis->m_sChrDataSize];
			}
		}

		/**
		 * Writes a 1 KiB CHR slot (only CHR RAM is writable).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 * \tparam _sSlot The slot (0-7).
		 */
		template <size_t _sSlot>
		static void LSN_FASTCALL						ChrWrite( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper252 * pmThis = reinterpret_cast<CMapper252 *>(_pvParm0);
			if ( pmThis->SlotIsRam( _sSlot ) ) {
				pmThis->m_ui8ChrRam[(pmThis->ChrPage( _sSlot )&1)*ChrBankSize()+_ui16Parm1] = _ui8Val;
			}
		}

		/**
		 * Selects CHR banks 0 and 1 ($B000-$BFFF), then applies the CHR RAM lock: CHR register 0 set to $88 locks the CHR RAM pages to CHR
		 *	ROM and $C8 unlocks them.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						SelectChrBankB000_BFFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper252 * pmThis = reinterpret_cast<CMapper252 *>(_pvParm0);
			CMapper023::SelectChrBank_VRC4<0>( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
			const uint8_t ui8Low = uint8_t( pmThis->ChrPage( 0 ) );
			if ( ui8Low == 0xC8 ) {
				pmThis->m_bChrRamLocked = false;
			}
			else if ( ui8Low == 0x88 ) {
				pmThis->m_bChrRamLocked = true;
			}
		}
	};

}	// namespace lsn
