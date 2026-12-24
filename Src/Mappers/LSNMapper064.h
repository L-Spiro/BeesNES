/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 064 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper064
	 * \brief Mapper 064 implementation.
	 *
	 * Description: Mapper 064 implementation.
	 */
	class CMapper064 : public CMapperBase {
	public :
		CMapper064() {
		}
		virtual ~CMapper064() {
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
			std::memset( m_ui8Regs, 0, sizeof( m_ui8Regs ) );
			m_ui8BankSelect = 0;
			m_ui8IrqLatch = m_ui8IrqCounter = m_ui8Prescaler = m_ui8IrqDelay = 0;
			m_bIrqEnabled = m_bReload = m_bCpuMode = false;
			m_ui64A12LowSince = 0;
			m_bA12 = false;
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
			m_pbPpuBusRambo = _pbPpuBus;

			// ================
			// FIXED BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0xE000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<3, PgmBankSize()>, this, uint16_t( I - 0xE000 ) );
			}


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
			// PPU.
			if ( m_prRom->vChrRom.size() ) {
				for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
					switch ( I >> 10 ) {
						case 0 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<0, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 1 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<1, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 2 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<2, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 3 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<3, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 4 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<4, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 5 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<5, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 6 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<6, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 7 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<7, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
					}
				}
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper064::WriteRegister, this, uint16_t( (I & 0xE000) | (I & 1) ) );
			}


			// ================
			// MIRRORING
			// ================
			ApplyControllableMirrorMap( _pbPpuBus );
			UpdateIrqSource();
		}

		/**
		 * Ticks with the CPU.
		 */
		virtual void									Tick() {
			if LSN_UNLIKELY( m_ui8IrqDelay ) {
				if ( --m_ui8IrqDelay == 0 ) {
					m_pInterruptable->Irq( LSN_IS_MAPPER );
				}
			}
			if ( m_bCpuMode ) {
				m_ui8Prescaler = (m_ui8Prescaler + 1) & 0b11;
				if ( m_ui8Prescaler == 0 ) {
					ClockIrqCounter();
				}
			}
		}


	protected :
		// == Members.
		/**
		 * A12 must have been low for at least this many PPU dots for a rise to clock the counter (as on the MMC3).
		 */
		static constexpr uint64_t						LSN_RAMBO_A12_LOW_DOTS = 10;

		CPpuBus *										m_pbPpuBusRambo = nullptr;						/**< The PPU bus, for switching the A12 watcher on and off. */
		uint64_t										m_ui64A12LowSince = 0;							/**< The PPU cycle on which A12 last went low. */
		uint8_t											m_ui8Regs[16] = {};								/**< R0-RF ($8001). */
		uint8_t											m_ui8BankSelect = 0;							/**< $8000: bits 3-0 = register, bit 5 = 1 KiB CHR mode (K), bit 6 = PGM mode (P), bit 7 = CHR inversion (C). */
		uint8_t											m_ui8IrqLatch = 0;								/**< The IRQ reload value ($C000). */
		uint8_t											m_ui8IrqCounter = 0;							/**< The IRQ counter. */
		uint8_t											m_ui8Prescaler = 0;								/**< The CPU-cycle prescaler (the counter is clocked every 4 cycles). */
		uint8_t											m_ui8IrqDelay = 0;								/**< CPU cycles until a triggered IRQ is asserted (0 = none pending). */
		bool											m_bIrqEnabled = false;							/**< IRQs are enabled ($E001). */
		bool											m_bReload = false;								/**< $C001 was written since the last clock. */
		bool											m_bCpuMode = false;								/**< The counter is clocked by CPU cycles rather than PPU A12 ($C001 bit 0). */
		bool											m_bA12 = false;									/**< The last PPU A12 level seen. */


		// == Functions.
		/**
		 * Applies the bank registers to the PGM and CHR windows.
		 */
		void											UpdateBanks() {
			const bool bPgm = (m_ui8BankSelect & 0b01000000) != 0;
			SetPgmBank<0, PgmBankSize()>( bPgm ? m_ui8Regs[0xF] : m_ui8Regs[6] );
			SetPgmBank<1, PgmBankSize()>( m_ui8Regs[7] );
			SetPgmBank<2, PgmBankSize()>( bPgm ? m_ui8Regs[6] : m_ui8Regs[0xF] );
			SetPgmBank<3, PgmBankSize()>( -1 );

			const bool b1k = (m_ui8BankSelect & 0b00100000) != 0;
			uint8_t ui8Banks[8];
			ui8Banks[0] = b1k ? m_ui8Regs[0] : (m_ui8Regs[0] & 0xFE);
			ui8Banks[1] = b1k ? m_ui8Regs[8] : (m_ui8Regs[0] | 0x01);
			ui8Banks[2] = b1k ? m_ui8Regs[1] : (m_ui8Regs[1] & 0xFE);
			ui8Banks[3] = b1k ? m_ui8Regs[9] : (m_ui8Regs[1] | 0x01);
			for ( size_t I = 0; I < 4; ++I ) {
				ui8Banks[I+4] = m_ui8Regs[I+2];
			}
			const uint16_t ui16Swap = (m_ui8BankSelect & 0b10000000) ? 4 : 0;
			for ( uint16_t I = 0; I < 8; ++I ) {
				SetChrBank<ChrBankSize()>( uint16_t( I ^ ui16Swap ), ui8Banks[I] );
			}
		}

		/**
		 * Installs the PPU A12 watcher in scanline mode, or removes it in CPU-cycle mode.
		 */
		void											UpdateIrqSource() {
			if ( m_pbPpuBusRambo ) {
				if ( m_bCpuMode ) {
					m_pbPpuBusRambo->SetAddressWatcher( nullptr, nullptr );
				}
				else {
					m_pbPpuBusRambo->SetAddressWatcher( &CMapper064::PpuAddressWatcher, this );
				}
			}
		}

		/**
		 * Clocks the IRQ counter.  After a $C001 write it reloads from the latch (ORed with 1 if the latch is nonzero), at 0 it reloads from
		 *	the latch, and otherwise it decrements.  Reaching 0 with IRQs enabled asserts the IRQ 2 M2 cycles later in scanline mode and 1 in
		 *	CPU-cycle mode.
		 */
		inline void										ClockIrqCounter() {
			if ( m_bReload ) {
				m_ui8IrqCounter = m_ui8IrqLatch ? uint8_t( m_ui8IrqLatch | 1 ) : 0;
				m_bReload = false;
			}
			else if ( m_ui8IrqCounter == 0 ) {
				m_ui8IrqCounter = m_ui8IrqLatch;
			}
			else {
				--m_ui8IrqCounter;
			}
			if ( m_ui8IrqCounter == 0 && m_bIrqEnabled ) {
				m_ui8IrqDelay = m_bCpuMode ? 1 : 2;
			}
		}

		/**
		 * Writes a register ($8000-$FFFF, decoded by A15-A13 and A0).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteRegister( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper064 * pmThis = reinterpret_cast<CMapper064 *>(_pvParm0);
			switch ( _ui16Parm1 ) {
				case 0x8000 : {
					pmThis->m_ui8BankSelect = _ui8Val;
					pmThis->UpdateBanks();
					break;
				}
				case 0x8001 : {
					pmThis->m_ui8Regs[pmThis->m_ui8BankSelect & 0x0F] = _ui8Val;
					pmThis->UpdateBanks();
					break;
				}
				case 0xA000 : {
					pmThis->m_mmMirror = (_ui8Val & 0b1) ? LSN_MM_HORIZONTAL : LSN_MM_VERTICAL;
					break;
				}
				case 0xC000 : {
					pmThis->m_ui8IrqLatch = _ui8Val;
					break;
				}
				case 0xC001 : {
					pmThis->m_bCpuMode = (_ui8Val & 0b1) != 0;
					pmThis->m_bReload = true;
					if ( pmThis->m_bCpuMode ) {
						pmThis->m_ui8Prescaler = 0;
					}
					pmThis->UpdateIrqSource();
					break;
				}
				case 0xE000 : {
					pmThis->m_bIrqEnabled = false;
					pmThis->m_ui8IrqDelay = 0;
					pmThis->m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
					break;
				}
				case 0xE001 : {
					pmThis->m_bIrqEnabled = true;
					break;
				}
				default : {}
			}
		}

		/**
		 * Watches the PPU address bus and clocks the IRQ counter when A12 rises after having been low for at least LSN_RAMBO_A12_LOW_DOTS dots.
		 *
		 * \param _pvParm0 This object.
		 * \param _ui16Addr The address the PPU put on its bus.
		 */
		static void LSN_FASTCALL						PpuAddressWatcher( void * _pvParm0, uint16_t _ui16Addr ) {
			CMapper064 * pmThis = reinterpret_cast<CMapper064 *>(_pvParm0);
			const bool bA12 = (_ui16Addr & 0x1000) != 0;
			if ( bA12 != pmThis->m_bA12 ) {
				const uint64_t ui64Now = pmThis->m_ppbPpu ? pmThis->m_ppbPpu->GetCycleCount() : 0;
				if ( !bA12 ) {
					pmThis->m_ui64A12LowSince = ui64Now;
				}
				else if ( !pmThis->m_ppbPpu || (ui64Now - pmThis->m_ui64A12LowSince) >= LSN_RAMBO_A12_LOW_DOTS ) {
					pmThis->ClockIrqCounter();
				}
				pmThis->m_bA12 = bA12;
			}
		}
	};

}	// namespace lsn
