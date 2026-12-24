/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 043 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper043
	 * \brief Mapper 043 implementation.
	 *
	 * Description: Mapper 043 implementation.
	 */
	class CMapper043 : public CMapperBase {
	public :
		CMapper043() {
		}
		virtual ~CMapper043() {
		}


		// == Functions.
		/**
		 * Gets the PGM bank size.
		 *
		 * \return Returns the size of the PGM banks.
		 */
		static constexpr uint16_t						PgmBankSize() { return 8 * 1024; }

		/**
		 * Gets the CHR bank size.
		 *
		 * \return Returns the size of the CHR banks.
		 */
		static constexpr uint16_t						ChrBankSize() { return 8 * 1024; }

		/**
		 * Initializes the mapper with the ROM data.  This is usually to allow the mapper to extract information such as the number of banks it has, as well as make copies of any data it needs to run.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 * \param _ppbPpuBase A pointer to the PPU.
		 * \param _piInter A pointer to the interrupt handler.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) {
			CMapperBase::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			SanitizeRegs<PgmBankSize(), ChrBankSize()>();
			m_ui16IrqCounter = 0;
			m_bIrqEnabled = false;
			m_ui8Bank = 0;
			m_bSwap = false;
			UpdateBanks();
		}

		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) {
			CMapperBase::ApplyMap( _pbCpuBus, _pbPpuBus );

			// ================
			// FIXED BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x5000; I < 0x6000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<0, PgmBankSize()>, this, uint16_t( I - 0x5000 ) );
			}
			for ( uint32_t I = 0x8000; I < 0xA000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<2, PgmBankSize()>, this, uint16_t( I - 0x8000 ) );
			}
			for ( uint32_t I = 0xA000; I < 0xC000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<3, PgmBankSize()>, this, uint16_t( I - 0xA000 ) );
			}


			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<1, PgmBankSize()>, this, uint16_t( I - 0x6000 ) );
			}
			for ( uint32_t I = 0xC000; I < 0xE000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<4, PgmBankSize()>, this, uint16_t( I - 0xC000 ) );
			}
			for ( uint32_t I = 0xE000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<5, PgmBankSize()>, this, uint16_t( I - 0xE000 ) );
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x4020; I < 0x10000; ++I ) {
				switch ( I & 0xF1FF ) {
					case 0x4022 : {
						// PGM bank-select.
						_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper043::WriteBank_4022, this, 0 );
						break;
					}
					case 0x4120 : {
						// Bank swap.
						_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper043::WriteSwap_4120, this, 0 );
						break;
					}
					case 0x4122 : {}
					case 0x8122 : {
						// IRQ.
						_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper043::WriteIrq_4122_8122, this, 0 );
						break;
					}
					default : {}
				}
			}
		}

		/**
		 * Ticks with the CPU.
		 */
		virtual void									Tick() {
			if ( m_bIrqEnabled ) {
				if LSN_UNLIKELY( ++m_ui16IrqCounter >= 0x1000 ) {
					m_bIrqEnabled = false;
					m_pInterruptable->Irq( LSN_IS_MAPPER );
				}
			}
		}


	protected :
		// == Members.
		uint16_t										m_ui16IrqCounter = 0;		/**< The 12-bit IRQ counter. */
		uint8_t											m_ui8Bank = 0;				/**< The $4022 register. */
		bool											m_bIrqEnabled = false;		/**< True while the counter runs ($4122/$8122 bit 0). */
		bool											m_bSwap = false;			/**< The $4120 register (swaps the $6000 and $E000 banks). */


		// == Functions.
		/**
		 * Applies the bank registers to the PGM banks.
		 */
		void											UpdateBanks() {
			static const uint8_t ui8Banks[8] = { 4, 3, 4, 4, 4, 7, 5, 6 };
			SetPgmBank<0, PgmBankSize()>( 8 );
			SetPgmBank<1, PgmBankSize()>( m_bSwap ? 0 : 2 );
			SetPgmBank<2, PgmBankSize()>( 1 );
			SetPgmBank<3, PgmBankSize()>( 0 );
			SetPgmBank<4, PgmBankSize()>( ui8Banks[m_ui8Bank & 0b0111] );
			SetPgmBank<5, PgmBankSize()>( m_bSwap ? 8 : 9 );
		}

		/**
		 * Selects the 8 KiB bank at $C000 ($4022, masked with $F1FF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteBank_4022( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper043 * pmThis = reinterpret_cast<CMapper043 *>(_pvParm0);
			pmThis->m_ui8Bank = _ui8Val;
			pmThis->UpdateBanks();
		}

		/**
		 * Swaps the banks at $6000 and $E000 ($4120, masked with $F1FF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteSwap_4120( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper043 * pmThis = reinterpret_cast<CMapper043 *>(_pvParm0);
			pmThis->m_bSwap = (_ui8Val & 0b00000001) != 0;
			pmThis->UpdateBanks();
		}

		/**
		 * Enables the IRQ counter, or disables it, and in either case resets it and acknowledges a pending IRQ ($4122 on TONY-I, $8122 on YS-612, masked with $F1FF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteIrq_4122_8122( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper043 * pmThis = reinterpret_cast<CMapper043 *>(_pvParm0);
			pmThis->m_bIrqEnabled = (_ui8Val & 0b00000001) != 0;
			pmThis->m_ui16IrqCounter = 0;
			pmThis->m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
		}
	};

}	// namespace lsn
