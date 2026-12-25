/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 106 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper106
	 * \brief Mapper 106 implementation.
	 *
	 * Description: Mapper 106 implementation.
	 */
	class CMapper106 : public CMapperBase {
	public :
		CMapper106() {
		}
		virtual ~CMapper106() {
			if ( m_prRom && m_prRom->i32SaveRamSize ) {
				SaveBatteryRam( m_ui8PrgRam, sizeof( m_ui8PrgRam ) );
			}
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
		static constexpr uint16_t						ChrBankSize() { return 1 * 1024; }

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
			for ( size_t I = 0; I < std::size( m_ui8Regs ); ++I ) {
				m_ui8Regs[I] = 0x0F;
			}
			m_ui16Counter = 0;
			m_bIrqEnabled = false;
			UpdateBanks();
			if ( m_prRom->i32SaveRamSize ) {
				LoadBatteryRam( m_ui8PrgRam, sizeof( m_ui8PrgRam ) );
			}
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
			for ( uint32_t I = 0x8000; I < 0xA000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<0, PgmBankSize()>, this, uint16_t( I - 0x8000 ) );
			}
			for ( uint32_t I = 0xA000; I < 0xC000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<1, PgmBankSize()>, this, uint16_t( I - 0xA000 ) );
			}
			for ( uint32_t I = 0xC000; I < 0xE000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<2, PgmBankSize()>, this, uint16_t( I - 0xC000 ) );
			}
			for ( uint32_t I = 0xE000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<3, PgmBankSize()>, this, uint16_t( I - 0xE000 ) );
			}
			// PPU.
			for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
				switch ( I >> 10 ) {
					case 0 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<0, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
					case 1 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<1, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
					case 2 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<2, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
					case 3 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<3, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
					case 4 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<4, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
					case 5 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<5, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
					case 6 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<6, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
					default : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<7, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
				}
			}
			// RAM.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper106::ReadPrgRam_6000_7FFF, this, uint16_t( I - 0x6000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper106::WritePrgRam_6000_7FFF, this, uint16_t( I - 0x6000 ) );
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper106::WriteRegister, this, uint16_t( I & 0x0F ) );
			}


			// ================
			// MIRRORING
			// ================
			ApplyControllableMirrorMap( _pbPpuBus );
			UpdateBanks();
		}

		/**
		 * Called to inform the mapper of a reset.
		 */
		virtual void									Reset() override {
			if ( m_prRom->i32SaveRamSize ) {
				SaveBatteryRam( m_ui8PrgRam, sizeof( m_ui8PrgRam ) );
			}
		}

		/**
		 * Ticks with the CPU.  The 16-bit counter counts up on every CPU cycle until it reaches $FFFF, where it stays.
		 */
		virtual void									Tick() {
			if ( m_ui16Counter != 0xFFFF ) {
				if ( ++m_ui16Counter == 0xFFFF ) {
					UpdateIrq();
				}
			}
		}


	protected :
		// == Members.
		uint8_t											m_ui8PrgRam[8*1024] = {};						/**< The 8 KiB PRG RAM. */
		uint8_t											m_ui8Regs[16] = {};								/**< The 16 registers ($8000-$800F). */
		uint16_t										m_ui16Counter = 0;								/**< The IRQ counter. */
		bool											m_bIrqEnabled = false;							/**< IRQ's are enabled ($800F). */


		// == Functions.
		/**
		 * Applies the registers to the PRG and CHR banks and to the mirroring.
		 */
		void											UpdateBanks() {
			SetPgmBank<0, PgmBankSize()>( int16_t( (m_ui8Regs[0x8] & 0x0F) | 0x10 ) );
			SetPgmBank<1, PgmBankSize()>( int16_t( m_ui8Regs[0x9] & 0x1F ) );
			SetPgmBank<2, PgmBankSize()>( int16_t( m_ui8Regs[0xA] & 0x1F ) );
			SetPgmBank<3, PgmBankSize()>( int16_t( (m_ui8Regs[0xB] & 0x0F) | 0x10 ) );

			SetChrBank<ChrBankSize()>( 0, int16_t( m_ui8Regs[0x0] & 0x7E ) );
			SetChrBank<ChrBankSize()>( 1, int16_t( (m_ui8Regs[0x1] & 0x7F) | 0x01 ) );
			SetChrBank<ChrBankSize()>( 2, int16_t( m_ui8Regs[0x2] & 0x7E ) );
			SetChrBank<ChrBankSize()>( 3, int16_t( (m_ui8Regs[0x3] & 0x7F) | 0x01 ) );
			for ( uint16_t I = 4; I < 8; ++I ) {
				SetChrBank<ChrBankSize()>( I, int16_t( m_ui8Regs[I] & 0x7F ) );
			}

			m_mmMirror = (m_ui8Regs[0xC] & 0x01) ? LSN_MM_HORIZONTAL : LSN_MM_VERTICAL;
		}

		/**
		 * Asserts /IRQ while the counter is $FFFF and IRQ's are enabled, and releases it otherwise.
		 */
		void											UpdateIrq() {
			if ( m_bIrqEnabled && m_ui16Counter == 0xFFFF ) {
				m_pInterruptable->Irq( LSN_IS_MAPPER );
			}
			else {
				m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
			}
		}

		/**
		 * Reads PRG RAM ($6000-$7FFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadPrgRam_6000_7FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper106 * pmThis = reinterpret_cast<CMapper106 *>(_pvParm0);
			_ui8Ret = pmThis->m_ui8PrgRam[_ui16Parm1];
		}

		/**
		 * Writes PRG RAM ($6000-$7FFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WritePrgRam_6000_7FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper106 * pmThis = reinterpret_cast<CMapper106 *>(_pvParm0);
			pmThis->m_ui8PrgRam[_ui16Parm1] = _ui8Val;
		}

		/**
		 * Writes the registers ($8000-$FFFF, decoded by A3-A0).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteRegister( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper106 * pmThis = reinterpret_cast<CMapper106 *>(_pvParm0);
			switch ( _ui16Parm1 ) {
				case 0xD : {
					// IRQ.
					pmThis->m_ui16Counter = 0;
					pmThis->m_bIrqEnabled = false;
					pmThis->UpdateIrq();
					break;
				}
				case 0xE : {
					pmThis->m_ui16Counter = uint16_t( (pmThis->m_ui16Counter & 0xFF00) | _ui8Val );
					pmThis->UpdateIrq();
					break;
				}
				case 0xF : {
					pmThis->m_ui16Counter = uint16_t( (pmThis->m_ui16Counter & 0x00FF) | (uint16_t( _ui8Val ) << 8) );
					pmThis->m_bIrqEnabled = true;
					pmThis->UpdateIrq();
					break;
				}
				default : {
					pmThis->m_ui8Regs[_ui16Parm1] = _ui8Val;
					pmThis->UpdateBanks();
				}
			}
		}
	};

}	// namespace lsn
