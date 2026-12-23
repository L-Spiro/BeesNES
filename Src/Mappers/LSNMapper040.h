/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 040 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper040
	 * \brief Mapper 040 implementation.
	 *
	 * Description: Mapper 040 implementation.
	 */
	class CMapper040 : public CMapperBase {
	public :
		CMapper040() {
		}
		virtual ~CMapper040() {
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
			m_bOuterBank = m_prRom->riInfo.ui16SubMapper == 1;
			m_ui16IrqCounter = 0;
			m_bIrqEnabled = false;
			m_ui8Bank = 0;
			m_ui8Outer = 0;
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
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<0, PgmBankSize()>, this, uint16_t( I - 0x6000 ) );
			}
			for ( uint32_t I = 0x8000; I < 0xA000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<1, PgmBankSize()>, this, uint16_t( I - 0x8000 ) );
			}
			for ( uint32_t I = 0xA000; I < 0xC000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<2, PgmBankSize()>, this, uint16_t( I - 0xA000 ) );
			}
			for ( uint32_t I = 0xC000; I < 0xE000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<3, PgmBankSize()>, this, uint16_t( I - 0xC000 ) );
			}
			for ( uint32_t I = 0xE000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<4, PgmBankSize()>, this, uint16_t( I - 0xE000 ) );
			}
			// PPU.
			if ( m_bOuterBank && m_prRom->vChrRom.size() ) {
				for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
					_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<0, ChrBankSize()>, this, uint16_t( I ) );
				}
			}


			// ================
			// BANK-SELECT
			// ================
			// IRQ.
			for ( uint32_t I = 0x8000; I < 0xA000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper040::WriteIrqDisable_8000_9FFF, this, 0 );
			}
			for ( uint32_t I = 0xA000; I < 0xC000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper040::WriteIrqEnable_A000_BFFF, this, 0 );
			}
			// Outer bank.
			if ( m_bOuterBank ) {
				for ( uint32_t I = 0xC000; I < 0xE000; ++I ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper040::WriteOuter_C000_DFFF, this, 0 );
				}
			}
			// PGM bank-select.
			for ( uint32_t I = 0xE000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper040::WriteBank_E000_FFFF, this, 0 );
			}


			// ================
			// MIRRORING
			// ================
			if ( m_bOuterBank ) {
				ApplyControllableMirrorMap( _pbPpuBus );
			}
		}

		/**
		 * Ticks with the CPU.
		 */
		virtual void									Tick() {
			if ( m_bIrqEnabled ) {
				m_ui16IrqCounter = (m_ui16IrqCounter + 1) & 0x1FFF;
				if LSN_UNLIKELY( m_ui16IrqCounter == 0x1000 ) {
					m_pInterruptable->Irq( LSN_IS_MAPPER );
				}
				else if LSN_UNLIKELY( m_ui16IrqCounter == 0x0000 ) {
					m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
				}
			}
		}


	protected :
		// == Members.
		uint16_t										m_ui16IrqCounter = 0;		/**< The 13-bit CD4020 counter (bit 12 drives the IRQ line). */
		uint8_t											m_ui8Bank = 0;				/**< The 8 KiB bank at $C000 ($E000 register). */
		uint8_t											m_ui8Outer = 0;				/**< The outer bank register ($C000, submapper 1). */
		bool											m_bIrqEnabled = false;		/**< True while the counter runs ($A000 written last). */
		bool											m_bOuterBank = false;		/**< True for submapper 1 (NTDEC 2752). */


		// == Functions.
		/**
		 * Applies the bank registers to the PRG and CHR banks and the mirroring.
		 */
		void											UpdateBanks() {
			if ( !m_bOuterBank || !(m_ui8Outer & 0b00001000) ) {
				SetPgmBank<0, PgmBankSize()>( 6 );
				SetPgmBank<1, PgmBankSize()>( 4 );
				SetPgmBank<2, PgmBankSize()>( 5 );
				SetPgmBank<3, PgmBankSize()>( m_ui8Bank & 0b0111 );
				SetPgmBank<4, PgmBankSize()>( 7 );
			}
			else {
				const int16_t i16Base = int16_t( 0b1000 | ((m_ui8Outer >> 4) & 0b0110) );
				const int16_t i16Lo = (m_ui8Outer & 0b00010000) ? int16_t( i16Base & ~0b0010 ) : i16Base;
				const int16_t i16Hi = (m_ui8Outer & 0b00010000) ? int16_t( i16Lo | 0b0010 ) : i16Base;
				SetPgmBank<0, PgmBankSize()>( int16_t( 0b1000 | 6 ) );
				SetPgmBank<1, PgmBankSize()>( i16Lo );
				SetPgmBank<2, PgmBankSize()>( int16_t( i16Lo + 1 ) );
				SetPgmBank<3, PgmBankSize()>( i16Hi );
				SetPgmBank<4, PgmBankSize()>( int16_t( i16Hi + 1 ) );
			}
			if ( m_bOuterBank ) {
				SetChrBank<0, ChrBankSize()>( (m_ui8Outer >> 1) & 0b0011 );
				m_mmMirror = (m_ui8Outer & 0b00000001) ? LSN_MM_HORIZONTAL : LSN_MM_VERTICAL;
			}
		}

		/**
		 * Disables the IRQ, resets the counter, and acknowledges a pending IRQ ($8000-$9FFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteIrqDisable_8000_9FFF( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t /*_ui8Val*/ ) {
			CMapper040 * pmThis = reinterpret_cast<CMapper040 *>(_pvParm0);
			pmThis->m_bIrqEnabled = false;
			pmThis->m_ui16IrqCounter = 0;
			pmThis->m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
		}

		/**
		 * Enables the IRQ, releasing the counter ($A000-$BFFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteIrqEnable_A000_BFFF( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t /*_ui8Val*/ ) {
			CMapper040 * pmThis = reinterpret_cast<CMapper040 *>(_pvParm0);
			pmThis->m_bIrqEnabled = true;
		}

		/**
		 * Writes the outer bank register ($C000-$DFFF, submapper 1).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteOuter_C000_DFFF( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper040 * pmThis = reinterpret_cast<CMapper040 *>(_pvParm0);
			pmThis->m_ui8Outer = _ui8Val;
			pmThis->UpdateBanks();
		}

		/**
		 * Selects the 8 KiB bank at $C000 ($E000-$FFFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteBank_E000_FFFF( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper040 * pmThis = reinterpret_cast<CMapper040 *>(_pvParm0);
			pmThis->m_ui8Bank = _ui8Val;
			pmThis->UpdateBanks();
		}
	};

}	// namespace lsn
