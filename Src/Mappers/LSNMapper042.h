/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 042 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper042
	 * \brief Mapper 042 implementation.
	 *
	 * Description: Mapper 042 implementation.
	 */
	class CMapper042 : public CMapperBase {
	public :
		CMapper042() {
		}
		virtual ~CMapper042() {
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
			SetPgmBank<0, PgmBankSize()>( 0 );
			SetPgmBank<1, PgmBankSize()>( -4 );
			SetPgmBank<2, PgmBankSize()>( -3 );
			SetPgmBank<3, PgmBankSize()>( -2 );
			SetPgmBank<4, PgmBankSize()>( -1 );
			SetChrBank<0, ChrBankSize()>( 0 );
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


			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<0, PgmBankSize()>, this, uint16_t( I - 0x6000 ) );
			}
			// PPU.
			if ( m_prRom->vChrRom.size() ) {
				for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
					_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<0, ChrBankSize()>, this, uint16_t( I ) );
				}
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				switch ( I & 0xE003 ) {
					case 0x8000 : {
						// CHR bank-select.
						if ( m_prRom->vChrRom.size() ) {
							_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper042::WriteChrBank_8000_9FFF, this, 0 );
						}
						break;
					}
					case 0xE000 : {
						// PGM bank-select.
						_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper042::WritePgmBank_E000_FFFF, this, 0 );
						break;
					}
					case 0xE001 : {
						// Mirroring.
						_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper042::WriteMirroring_E001_FFFF, this, 0 );
						break;
					}
					case 0xE002 : {
						// IRQ.
						_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper042::WriteIrq_E002_FFFF, this, 0 );
						break;
					}
					default : {}
				}
			}


			// ================
			// MIRRORING
			// ================
			ApplyControllableMirrorMap( _pbPpuBus );
		}

		/**
		 * Ticks with the CPU.
		 */
		virtual void									Tick() {
			if ( m_bIrqEnabled ) {
				m_ui16IrqCounter = (m_ui16IrqCounter + 1) & 0x7FFF;
				if LSN_UNLIKELY( m_ui16IrqCounter == 0x6000 ) {
					m_pInterruptable->Irq( LSN_IS_MAPPER );
				}
				else if LSN_UNLIKELY( m_ui16IrqCounter == 0x0000 ) {
					m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
				}
			}
		}


	protected :
		// == Members.
		uint16_t										m_ui16IrqCounter = 0;		/**< The 15-bit IRQ counter (the IRQ is asserted while bits 14 and 13 are set). */
		bool											m_bIrqEnabled = false;		/**< True while the counter runs ($E002 bit 1). */


		// == Functions.
		/**
		 * Selects the 8 KiB CHR ROM bank ($8000-$9FFF, masked with $E003).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteChrBank_8000_9FFF( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper042 * pmThis = reinterpret_cast<CMapper042 *>(_pvParm0);
			pmThis->SetChrBank<0, ChrBankSize()>( _ui8Val & 0b1111 );
		}

		/**
		 * Selects the 8 KiB PGM ROM bank at $6000 ($E000-$FFFF, masked with $E003).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WritePgmBank_E000_FFFF( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper042 * pmThis = reinterpret_cast<CMapper042 *>(_pvParm0);
			pmThis->SetPgmBank<0, PgmBankSize()>( _ui8Val & 0b1111 );
		}

		/**
		 * Selects the mirroring ($E001-$FFFF, masked with $E003).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteMirroring_E001_FFFF( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper042 * pmThis = reinterpret_cast<CMapper042 *>(_pvParm0);
			pmThis->m_mmMirror = (_ui8Val & 0b00001000) ? LSN_MM_HORIZONTAL : LSN_MM_VERTICAL;
		}

		/**
		 * Enables the IRQ counter, or disables it, resets it, and acknowledges a pending IRQ ($E002-$FFFF, masked with $E003).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteIrq_E002_FFFF( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper042 * pmThis = reinterpret_cast<CMapper042 *>(_pvParm0);
			pmThis->m_bIrqEnabled = (_ui8Val & 0b00000010) != 0;
			if ( !pmThis->m_bIrqEnabled ) {
				pmThis->m_ui16IrqCounter = 0;
				pmThis->m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
			}
		}
	};

}	// namespace lsn
