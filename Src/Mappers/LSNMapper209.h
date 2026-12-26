/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 209 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

#include <vector>

namespace lsn {

	/**
	 * Class CMapper209
	 * \brief Mapper 209 implementation.
	 *
	 * Description: Mapper 209 implementation.
	 */
	class CMapper209 : public CMapperBase {
	public :
		CMapper209() {
		}
		virtual ~CMapper209() {
			SaveBattery();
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
			m_vWram.clear();
			m_bBattery = m_prRom->i32SaveRamSize > 0;
			if ( HasWram() ) {
				m_vWram.resize( 8 * 1024 );
				if ( m_bBattery ) {
					LoadBatteryRam( m_vWram.data(), m_vWram.size() );
				}
			}
			if ( m_prRom->vChrRom.size() ) {
				m_pui8Chr = m_prRom->vChrRom.data();
				m_sChrSize = m_prRom->vChrRom.size();
				m_bChrRam = false;
			}
			else {
				m_vChrRam.assign( 8 * 1024, 0 );
				m_pui8Chr = m_vChrRam.data();
				m_sChrSize = m_vChrRam.size();
				m_bChrRam = true;
			}
			std::memset( m_ui8PgmRegs, 0, sizeof( m_ui8PgmRegs ) );
			std::memset( m_ui8ChrLo, 0, sizeof( m_ui8ChrLo ) );
			std::memset( m_ui8ChrHi, 0, sizeof( m_ui8ChrHi ) );
			std::memset( m_ui8NtLo, 0, sizeof( m_ui8NtLo ) );
			std::memset( m_ui8NtHi, 0, sizeof( m_ui8NtHi ) );
			m_ui8Mode = m_ui8Mirror = m_ui8PpuControl = m_ui8Outer = 0;
			m_ui8IrqMode = m_ui8IrqPrescaler = m_ui8IrqCounter = m_ui8IrqXor = 0;
			m_bIrqEnabled = false;
			m_ui8Latch[0] = m_ui8Latch[1] = 0;
			m_ui8Multiplicand = m_ui8Multiplier = m_ui8Accumulator = m_ui8Test = 0;
			m_ui16Product = 0;
			m_bA12 = false;
			UpdatePgm();
			UpdateChr();
			UpdateNametables();
		}

		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) {
			CMapperBase::ApplyMap( _pbCpuBus, _pbPpuBus );
			m_pbPpuBusJy = _pbPpuBus;

			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x8000; I < 0xA000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper209::ReadPgm<0>, this, uint16_t( I & 0x1FFF ) );
			}
			for ( uint32_t I = 0xA000; I < 0xC000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper209::ReadPgm<1>, this, uint16_t( I & 0x1FFF ) );
			}
			for ( uint32_t I = 0xC000; I < 0xE000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper209::ReadPgm<2>, this, uint16_t( I & 0x1FFF ) );
			}
			for ( uint32_t I = 0xE000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper209::ReadPgm<3>, this, uint16_t( I & 0x1FFF ) );
			}
			// PPU.
			for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper209::ReadChr, this, uint16_t( I ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper209::WriteChr, this, uint16_t( I ) );
			}
			for ( uint32_t I = 0x0FD8; I <= 0x0FDF; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper209::ReadChrLatch<0>, this, uint16_t( I ) );
				_pbPpuBus->SetReadFunc( uint16_t( I + 0x1000 ), &CMapper209::ReadChrLatch<0>, this, uint16_t( I + 0x1000 ) );
				_pbPpuBus->SetReadFunc( uint16_t( I + 0x10 ), &CMapper209::ReadChrLatch<1>, this, uint16_t( I + 0x10 ) );
				_pbPpuBus->SetReadFunc( uint16_t( I + 0x1010 ), &CMapper209::ReadChrLatch<1>, this, uint16_t( I + 0x1010 ) );
				_pbPpuBus->SetDebugReadFunc( uint16_t( I ), &CMapper209::ReadChr, this, uint16_t( I ) );
				_pbPpuBus->SetDebugReadFunc( uint16_t( I + 0x1000 ), &CMapper209::ReadChr, this, uint16_t( I + 0x1000 ) );
				_pbPpuBus->SetDebugReadFunc( uint16_t( I + 0x10 ), &CMapper209::ReadChr, this, uint16_t( I + 0x10 ) );
				_pbPpuBus->SetDebugReadFunc( uint16_t( I + 0x1010 ), &CMapper209::ReadChr, this, uint16_t( I + 0x1010 ) );
			}
			// RAM.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper209::Read_6000_7FFF, this, uint16_t( I - 0x6000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper209::Write_6000_7FFF, this, uint16_t( I - 0x6000 ) );
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x5000; I < 0x6000; ++I ) {
				if ( (I & 0xFC00) == 0x5800 ) {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper209::ReadMath_5800_5BFF, this, uint16_t( I & 0b11 ) );
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper209::WriteMath_5800_5BFF, this, uint16_t( I & 0b11 ) );
				}
				else {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper209::ReadDip_5000_5FFF, this, 0 );
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper209::WriteIgnored, this, 0 );
				}
			}
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper209::WriteRegister, this, uint16_t( I ) );
			}


			// ================
			// MIRRORING
			// ================
			for ( uint32_t I = 0x2000; I < 0x3F00; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper209::ReadNametable, this, uint16_t( (I - 0x2000) % 0x1000 ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper209::WriteNametable, this, uint16_t( (I - 0x2000) % 0x1000 ) );
			}
			UpdateIrqSource();
		}

		/**
		 * Called to inform the mapper of a reset.
		 */
		virtual void									Reset() override {
			SaveBattery();
		}

		/**
		 * Ticks with the CPU.
		 */
		virtual void									Tick() {
			if ( (m_ui8IrqMode & 0b11) == 0 ) {
				ClockIrq();
			}
		}

		/**
		 * Gets the CHR RAM, for a debugger.
		 *
		 * \param _sSize Receives the size of the CHR RAM in bytes.
		 * \return Returns the CHR RAM.
		 */
		virtual uint8_t *								DebugChrRam( size_t &_sSize ) override {
			if ( m_vChrRam.empty() ) { return CMapperBase::DebugChrRam( _sSize ); }
			_sSize = m_vChrRam.size();
			return m_vChrRam.data();
		}


	protected :
		// == Members.
		std::vector<uint8_t>							m_vWram;										/**< The 8 KiB WRAM, if any. */
		std::vector<uint8_t>							m_vChrRam;										/**< CHR RAM when there is no CHR ROM. */
		uint8_t *										m_pui8Chr = nullptr;							/**< The CHR ROM or RAM. */
		size_t											m_sChrSize = 0;									/**< The size of the CHR ROM or RAM. */
		CPpuBus *										m_pbPpuBusJy = nullptr;							/**< The PPU bus, for switching the PPU address watcher on and off. */
		uint32_t										m_ui32PgmOffsets[4] = {};						/**< The PGM ROM offsets of the 8 KiB windows at $8000, $A000, $C000, and $E000. */
		uint32_t										m_ui32Pgm6000 = 0;								/**< The PGM ROM offset of the 8 KiB bank at $6000 ($D000 bit 7). */
		uint32_t										m_ui32ChrOffsets[8] = {};						/**< The CHR offsets of the 1 KiB pattern windows. */
		uint32_t										m_ui32NtOffsets[4] = {};						/**< For each nametable, the CIRAM address ($2000 or $2400) or the CHR offset of its ROM nametable. */
		bool											m_bNtRom[4] = {};								/**< For each nametable, true if it comes from CHR rather than CIRAM. */
		uint16_t										m_ui16Product = 0;								/**< The multiplier's product ($5800/$5801 reads). */
		uint8_t											m_ui8PgmRegs[4] = {};							/**< The PGM bank registers ($8000-$8003). */
		uint8_t											m_ui8ChrLo[8] = {};								/**< The CHR bank registers, low bytes ($9000-$9007). */
		uint8_t											m_ui8ChrHi[8] = {};								/**< The CHR bank registers, high bytes ($A000-$A007). */
		uint8_t											m_ui8NtLo[4] = {};								/**< The nametable registers, low bytes ($B000-$B003). */
		uint8_t											m_ui8NtHi[4] = {};								/**< The nametable registers, high bytes ($B004-$B007). */
		uint8_t											m_ui8Mode = 0;									/**< The mode register ($D000). */
		uint8_t											m_ui8Mirror = 0;								/**< The nametable arrangement ($D001). */
		uint8_t											m_ui8PpuControl = 0;							/**< The PPU memory register ($D002). */
		uint8_t											m_ui8Outer = 0;									/**< The outer bank register ($D003). */
		uint8_t											m_ui8IrqMode = 0;								/**< The IRQ mode ($C001). */
		uint8_t											m_ui8IrqPrescaler = 0;							/**< The IRQ prescaler. */
		uint8_t											m_ui8IrqCounter = 0;							/**< The IRQ counter. */
		uint8_t											m_ui8IrqXor = 0;								/**< The value XORed into prescaler and counter writes ($C006). */
		uint8_t											m_ui8Latch[2] = {};								/**< The MMC4-like latches for $0000-$0FFF and $1000-$1FFF (0 = $FD, 1 = $FE). */
		uint8_t											m_ui8Multiplicand = 0;							/**< $5800. */
		uint8_t											m_ui8Multiplier = 0;							/**< $5801. */
		uint8_t											m_ui8Accumulator = 0;							/**< $5802. */
		uint8_t											m_ui8Test = 0;									/**< $5803. */
		uint8_t											m_ui8Dip = 0;									/**< The jumper setting read in bits 7-6 of $5000. */
		bool											m_bIrqEnabled = false;							/**< The IRQ counter is enabled. */
		bool											m_bChrRam = false;								/**< CHR is RAM. */
		bool											m_bBattery = false;								/**< The WRAM is battery-backed. */
		bool											m_bA12 = false;									/**< The last PPU A12 level seen by the watcher. */


		// == Functions.
		/**
		 * Determines whether the board has 8 KiB of WRAM at $6000-$7FFF.
		 *
		 * \return Returns true if the header declares PRG RAM, or if it is an iNES 1.0 header.
		 */
		virtual bool									HasWram() const {
			return !m_prRom->riInfo.bNes20 || m_prRom->i32SaveRamSize > 0 || m_prRom->i32WorkRamSize > 0;
		}

		/**
		 * Determines whether ROM nametables and Extended Mirroring can be enabled ($D000 bit 5, $D001 bit 3).
		 *
		 * \return Returns true.  Mapper 90 returns false.
		 */
		virtual bool									NametableControl() const { return true; }

		/**
		 * Determines whether ROM nametables and Extended Mirroring are always on.
		 *
		 * \return Returns false.  Mapper 211 returns true.
		 */
		virtual bool									NametableControlForced() const { return false; }

		/**
		 * Saves the WRAM to the battery file if it is battery-backed.
		 */
		void											SaveBattery() {
			if ( m_bBattery && m_vWram.size() ) {
				SaveBatteryRam( m_vWram.data(), m_vWram.size() );
			}
		}

		/**
		 * Reverses bits 0-6 of a PGM bank number (PGM mode 3).
		 *
		 * \param _ui8Val The bank number.
		 * \return Returns the bank number with bits 0-6 reversed.
		 */
		static inline uint8_t							Reverse7( uint8_t _ui8Val ) {
			return uint8_t( ((_ui8Val & 0x01) << 6) | ((_ui8Val & 0x02) << 4) | ((_ui8Val & 0x04) << 2) | (_ui8Val & 0x08) |
				((_ui8Val & 0x10) >> 2) | ((_ui8Val & 0x20) >> 4) | ((_ui8Val & 0x40) >> 6) );
		}

		/**
		 * Applies the PGM registers to the PGM windows and the $6000 bank.
		 */
		void											UpdatePgm() {
			const uint8_t ui8Mode = m_ui8Mode & 0b11;
			uint8_t ui8Regs[4];
			for ( size_t I = 0; I < 4; ++I ) {
				ui8Regs[I] = (ui8Mode == 3) ? Reverse7( m_ui8PgmRegs[I] ) : m_ui8PgmRegs[I];
			}
			const bool bLastSwitchable = (m_ui8Mode & 0b00000100) != 0;
			uint32_t ui32Banks[4];
			uint32_t ui32Bank6000;
			switch ( ui8Mode ) {
				case 0 : {
					const uint32_t ui32Base = bLastSwitchable ? uint32_t( ui8Regs[3] ) * 4 : 0x3C;
					for ( uint32_t I = 0; I < 4; ++I ) { ui32Banks[I] = ui32Base + I; }
					ui32Bank6000 = uint32_t( ui8Regs[3] ) * 4 + 3;
					break;
				}
				case 1 : {
					ui32Banks[0] = uint32_t( ui8Regs[1] ) * 2;
					ui32Banks[1] = ui32Banks[0] + 1;
					ui32Banks[2] = bLastSwitchable ? uint32_t( ui8Regs[3] ) * 2 : 0x3E;
					ui32Banks[3] = ui32Banks[2] + 1;
					ui32Bank6000 = uint32_t( ui8Regs[3] ) * 2 + 1;
					break;
				}
				default : {
					ui32Banks[0] = ui8Regs[0];
					ui32Banks[1] = ui8Regs[1];
					ui32Banks[2] = ui8Regs[2];
					ui32Banks[3] = bLastSwitchable ? ui8Regs[3] : 0x3F;
					ui32Bank6000 = ui8Regs[3];
				}
			}
			const uint32_t ui32Outer = uint32_t( (m_ui8Outer >> 1) & 0b11 ) << 6;
			const uint32_t ui32Count = std::max<uint32_t>( uint32_t( m_prRom->vPrgRom.size() / 0x2000 ), 1 );
			for ( size_t I = 0; I < 4; ++I ) {
				m_ui32PgmOffsets[I] = (((ui32Banks[I] & 0x3F) | ui32Outer) % ui32Count) * 0x2000;
			}
			m_ui32Pgm6000 = (((ui32Bank6000 & 0x3F) | ui32Outer) % ui32Count) * 0x2000;
		}

		/**
		 * Gets a CHR bank register (low byte from $9000-$9007, high byte from $A000-$A007).
		 *
		 * \param _sIdx The register index.
		 * \return Returns the 16-bit bank number.
		 */
		inline uint32_t									ChrReg( size_t _sIdx ) const {
			return uint32_t( m_ui8ChrLo[_sIdx] ) | (uint32_t( m_ui8ChrHi[_sIdx] ) << 8);
		}

		/**
		 * Applies the CHR registers, the CHR mode, the outer CHR bank, and the MMC4-like latches to the pattern windows.
		 */
		void											UpdateChr() {
			uint32_t ui32Mask;
			uint32_t ui32Outer;
			if ( m_ui8Outer & 0b00100000 ) {
				ui32Mask = 0x7FFFF;
				ui32Outer = uint32_t( (m_ui8Outer >> 3) & 0b11 ) << 19;
			}
			else {
				ui32Mask = 0x3FFFF;
				ui32Outer = (uint32_t( m_ui8Outer & 0b1 ) << 18) | (uint32_t( (m_ui8Outer >> 3) & 0b11 ) << 19);
			}
			uint32_t ui32Bytes[8];
			switch ( (m_ui8Mode >> 3) & 0b11 ) {
				case 0 : {
					const uint32_t ui32Base = ((ChrReg( 0 ) * 0x2000) & ui32Mask) | ui32Outer;
					for ( uint32_t I = 0; I < 8; ++I ) { ui32Bytes[I] = ui32Base + I * 0x400; }
					break;
				}
				case 1 : {
					const bool bMmc4 = (m_ui8Outer & 0b10000000) != 0;
					const size_t sLo = bMmc4 ? (m_ui8Latch[0] ? 2 : 0) : 0;
					const size_t sHi = bMmc4 ? (m_ui8Latch[1] ? 6 : 4) : 4;
					const uint32_t ui32Lo = ((ChrReg( sLo ) * 0x1000) & ui32Mask) | ui32Outer;
					const uint32_t ui32Hi = ((ChrReg( sHi ) * 0x1000) & ui32Mask) | ui32Outer;
					for ( uint32_t I = 0; I < 4; ++I ) {
						ui32Bytes[I] = ui32Lo + I * 0x400;
						ui32Bytes[I+4] = ui32Hi + I * 0x400;
					}
					break;
				}
				case 2 : {
					for ( uint32_t I = 0; I < 4; ++I ) {
						const uint32_t ui32Base = ((ChrReg( I * 2 ) * 0x800) & ui32Mask) | ui32Outer;
						ui32Bytes[I*2] = ui32Base;
						ui32Bytes[I*2+1] = ui32Base + 0x400;
					}
					break;
				}
				default : {
					for ( uint32_t I = 0; I < 8; ++I ) { ui32Bytes[I] = ((ChrReg( I ) * 0x400) & ui32Mask) | ui32Outer; }
				}
			}
			for ( size_t I = 0; I < 8; ++I ) {
				m_ui32ChrOffsets[I] = uint32_t( ui32Bytes[I] % m_sChrSize );
			}
		}

		/**
		 * Applies $D000-$D002 and $B000-$B007 to the 4 nametables.
		 */
		void											UpdateNametables() {
			const bool bControl = NametableControl();
			const bool bForced = NametableControlForced();
			const bool bRomNt = bForced || (bControl && (m_ui8Mode & 0b00100000));
			const bool bExtended = bForced || (bControl && (m_ui8Mirror & 0b00001000));
			switch ( m_ui8Mirror & 0b11 ) {
				case 0 : {
					m_mmMirror = LSN_MM_VERTICAL;
					break;
				}
				case 1 : {
					m_mmMirror = LSN_MM_HORIZONTAL;
					break;
				}
				case 2 : {
					m_mmMirror = LSN_MM_1_SCREEN_A;
					break;
				}
				default : {
					m_mmMirror = LSN_MM_1_SCREEN_B;
				}
			}
			for ( size_t I = 0; I < 4; ++I ) {
				uint32_t ui32Page;
				switch ( m_ui8Mirror & 0b11 ) {
					case 0 : {
						ui32Page = uint32_t( I & 1 );
						break;
					}
					case 1 : {
						ui32Page = uint32_t( I >> 1 );
						break;
					}
					case 2 : {
						ui32Page = 0;
						break;
					}
					default : {
						ui32Page = 1;
					}
				}
				bool bRom = false;
				if ( bRomNt ) {
					bRom = (m_ui8Mode & 0b01000000) || ((m_ui8NtLo[I] ^ m_ui8PpuControl) & 0x80);
					ui32Page = m_ui8NtLo[I] & 1;
				}
				else if ( bExtended ) {
					ui32Page = m_ui8NtLo[I] & 1;
				}
				m_bNtRom[I] = bRom;
				m_ui32NtOffsets[I] = bRom ?
					uint32_t( ((uint32_t( m_ui8NtLo[I] ) | (uint32_t( m_ui8NtHi[I] ) << 8)) * 0x400) % m_sChrSize ) :
					uint32_t( 0x2000 | (ui32Page << 10) );
			}
		}

		/**
		 * Installs the PPU address watcher if the IRQ counts PPU A12 rises or PPU reads, or removes it.
		 */
		void											UpdateIrqSource() {
			if ( m_pbPpuBusJy ) {
				const uint8_t ui8Source = m_ui8IrqMode & 0b11;
				if ( ui8Source == 1 || ui8Source == 2 ) {
					m_pbPpuBusJy->SetAddressWatcher( &CMapper209::PpuAddressWatcher, this );
				}
				else {
					m_pbPpuBusJy->SetAddressWatcher( nullptr, nullptr );
				}
			}
		}

		/**
		 * Clocks the IRQ prescaler, and the counter when the masked prescaler wraps.  The IRQ fires when the counter wraps.
		 */
		inline void										ClockIrq() {
			if ( !m_bIrqEnabled ) { return; }
			const uint8_t ui8Dir = m_ui8IrqMode >> 6;
			if ( ui8Dir == 0 || ui8Dir == 3 ) { return; }
			const uint8_t ui8Mask = (m_ui8IrqMode & 0b00000100) ? 0x07 : 0xFF;
			bool bClock;
			if ( ui8Dir == 1 ) {
				m_ui8IrqPrescaler = uint8_t( (m_ui8IrqPrescaler & ~ui8Mask) | ((m_ui8IrqPrescaler + 1) & ui8Mask) );
				bClock = (m_ui8IrqPrescaler & ui8Mask) == 0;
			}
			else {
				m_ui8IrqPrescaler = uint8_t( (m_ui8IrqPrescaler & ~ui8Mask) | ((m_ui8IrqPrescaler - 1) & ui8Mask) );
				bClock = (m_ui8IrqPrescaler & ui8Mask) == ui8Mask;
			}
			if ( bClock ) {
				if ( ui8Dir == 1 ) {
					if ( ++m_ui8IrqCounter == 0x00 ) { m_pInterruptable->Irq( LSN_IS_MAPPER ); }
				}
				else {
					if ( --m_ui8IrqCounter == 0xFF ) { m_pInterruptable->Irq( LSN_IS_MAPPER ); }
				}
			}
		}

		/**
		 * Clocks the IRQ for a CPU write to the mapper, if the IRQ source is CPU writes.
		 */
		inline void										CpuWriteIrq() {
			if ( (m_ui8IrqMode & 0b11) == 3 ) {
				ClockIrq();
			}
		}

		/**
		 * Reads PGM ROM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _uWindow The 8 KiB window (0-3).
		 */
		template <unsigned _uWindow>
		static void LSN_FASTCALL						ReadPgm( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper209 * pmThis = reinterpret_cast<CMapper209 *>(_pvParm0);
			_ui8Ret = pmThis->m_prRom->vPrgRom[pmThis->m_ui32PgmOffsets[_uWindow] + _ui16Parm1];
		}

		/**
		 * Reads $6000-$7FFF: a PGM ROM bank ($D000 bit 7), WRAM, or open bus.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read_6000_7FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper209 * pmThis = reinterpret_cast<CMapper209 *>(_pvParm0);
			if ( pmThis->m_ui8Mode & 0b10000000 ) {
				_ui8Ret = pmThis->m_prRom->vPrgRom[pmThis->m_ui32Pgm6000 + _ui16Parm1];
			}
			else if ( pmThis->m_vWram.size() ) {
				_ui8Ret = pmThis->m_vWram[_ui16Parm1];
			}
		}

		/**
		 * Writes WRAM at $6000-$7FFF (ignored while $D000 bit 7 maps ROM there).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write_6000_7FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper209 * pmThis = reinterpret_cast<CMapper209 *>(_pvParm0);
			pmThis->CpuWriteIrq();
			if ( !(pmThis->m_ui8Mode & 0b10000000) && pmThis->m_vWram.size() ) {
				pmThis->m_vWram[_ui16Parm1] = _ui8Val;
			}
		}

		/**
		 * Reads CHR.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadChr( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper209 * pmThis = reinterpret_cast<CMapper209 *>(_pvParm0);
			_ui8Ret = pmThis->m_pui8Chr[pmThis->m_ui32ChrOffsets[_ui16Parm1 >> 10] + (_ui16Parm1 & 0x3FF)];
		}

		/**
		 * Reads CHR and sets the MMC4-like latch for this half of the pattern tables ($0FD8-$0FDF/$1FD8-$1FDF: 0, $0FE8-$0FEF/$1FE8-$1FEF: 1).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _uLatch The latch value.
		 */
		template <unsigned _uLatch>
		static void LSN_FASTCALL						ReadChrLatch( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			CMapper209 * pmThis = reinterpret_cast<CMapper209 *>(_pvParm0);
			ReadChr( _pvParm0, _ui16Parm1, _pui8Data, _ui8Ret );
			const size_t sHalf = _ui16Parm1 >> 12;
			if ( pmThis->m_ui8Latch[sHalf] != _uLatch ) {
				pmThis->m_ui8Latch[sHalf] = _uLatch;
				if ( (pmThis->m_ui8Outer & 0b10000000) && ((pmThis->m_ui8Mode >> 3) & 0b11) == 1 ) {
					pmThis->UpdateChr();
				}
			}
		}

		/**
		 * Writes CHR RAM if $D002 bit 6 enables it.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteChr( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper209 * pmThis = reinterpret_cast<CMapper209 *>(_pvParm0);
			if ( pmThis->m_bChrRam && (pmThis->m_ui8PpuControl & 0b01000000) ) {
				pmThis->m_pui8Chr[pmThis->m_ui32ChrOffsets[_ui16Parm1 >> 10] + (_ui16Parm1 & 0x3FF)] = _ui8Val;
			}
		}

		/**
		 * Reads a nametable from CIRAM or from a ROM nametable.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadNametable( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			CMapper209 * pmThis = reinterpret_cast<CMapper209 *>(_pvParm0);
			const size_t sNt = _ui16Parm1 >> 10;
			if ( pmThis->m_bNtRom[sNt] ) {
				_ui8Ret = pmThis->m_pui8Chr[pmThis->m_ui32NtOffsets[sNt] + (_ui16Parm1 & 0x3FF)];
			}
			else {
				_ui8Ret = _pui8Data[pmThis->m_ui32NtOffsets[sNt] + (_ui16Parm1 & 0x3FF)];
			}
		}

		/**
		 * Writes a nametable to CIRAM (ROM nametables are not writable unless CHR is RAM and $D002 bit 6 is set).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteNametable( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper209 * pmThis = reinterpret_cast<CMapper209 *>(_pvParm0);
			const size_t sNt = _ui16Parm1 >> 10;
			if ( pmThis->m_bNtRom[sNt] ) {
				if ( pmThis->m_bChrRam && (pmThis->m_ui8PpuControl & 0b01000000) ) {
					pmThis->m_pui8Chr[pmThis->m_ui32NtOffsets[sNt] + (_ui16Parm1 & 0x3FF)] = _ui8Val;
				}
			}
			else {
				_pui8Data[pmThis->m_ui32NtOffsets[sNt] + (_ui16Parm1 & 0x3FF)] = _ui8Val;
			}
		}

		/**
		 * Reads the jumper setting ($5000-$57FF and $5C00-$5FFF, bits 7-6; the other bits are open bus).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadDip_5000_5FFF( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper209 * pmThis = reinterpret_cast<CMapper209 *>(_pvParm0);
			_ui8Ret = uint8_t( (_ui8Ret & 0b00111111) | (pmThis->m_ui8Dip << 6) );
		}

		/**
		 * Reads the multiplier, accumulator, and test registers ($5800-$5803, masked with $FC03).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadMath_5800_5BFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper209 * pmThis = reinterpret_cast<CMapper209 *>(_pvParm0);
			switch ( _ui16Parm1 ) {
				case 0 : {
					_ui8Ret = uint8_t( pmThis->m_ui16Product );
					break;
				}
				case 1 : {
					_ui8Ret = uint8_t( pmThis->m_ui16Product >> 8 );
					break;
				}
				case 2 : {
					_ui8Ret = pmThis->m_ui8Accumulator;
					break;
				}
				default : {
					_ui8Ret = pmThis->m_ui8Test;
				}
			}
		}

		/**
		 * Writes the multiplier, accumulator, and test registers ($5800-$5803, masked with $FC03).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteMath_5800_5BFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper209 * pmThis = reinterpret_cast<CMapper209 *>(_pvParm0);
			pmThis->CpuWriteIrq();
			switch ( _ui16Parm1 ) {
				case 0 : {
					pmThis->m_ui8Multiplicand = _ui8Val;
					break;
				}
				case 1 : {
					pmThis->m_ui8Multiplier = _ui8Val;
					pmThis->m_ui16Product = uint16_t( uint16_t( pmThis->m_ui8Multiplicand ) * pmThis->m_ui8Multiplier );
					break;
				}
				case 2 : {
					pmThis->m_ui8Accumulator = uint8_t( pmThis->m_ui8Accumulator + _ui8Val );
					break;
				}
				default : {
					pmThis->m_ui8Accumulator = 0;
					pmThis->m_ui8Test = _ui8Val;
				}
			}
		}

		/**
		 * Handles writes to $5000-$5FFF outside the multiplier registers (they only clock a CPU-write IRQ).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteIgnored( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t /*_ui8Val*/ ) {
			reinterpret_cast<CMapper209 *>(_pvParm0)->CpuWriteIrq();
		}

		/**
		 * Writes the ASIC registers ($8000-$FFFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteRegister( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper209 * pmThis = reinterpret_cast<CMapper209 *>(_pvParm0);
			pmThis->CpuWriteIrq();
			if ( (_ui16Parm1 & 0xF000) == 0xC000 ) {
				switch ( _ui16Parm1 & 0b111 ) {
					case 0 : {
						if ( _ui8Val & 0b1 ) {
							pmThis->m_bIrqEnabled = true;
						}
						else {
							pmThis->m_bIrqEnabled = false;
							pmThis->m_ui8IrqPrescaler = 0;
							pmThis->m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
						}
						break;
					}
					case 1 : {
						pmThis->m_ui8IrqMode = _ui8Val;
						pmThis->UpdateIrqSource();
						break;
					}
					case 2 : {
						pmThis->m_bIrqEnabled = false;
						pmThis->m_ui8IrqPrescaler = 0;
						pmThis->m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
						break;
					}
					case 3 : {
						pmThis->m_bIrqEnabled = true;
						break;
					}
					case 4 : {
						pmThis->m_ui8IrqPrescaler = _ui8Val ^ pmThis->m_ui8IrqXor;
						break;
					}
					case 5 : {
						pmThis->m_ui8IrqCounter = _ui8Val ^ pmThis->m_ui8IrqXor;
						break;
					}
					case 6 : {
						pmThis->m_ui8IrqXor = _ui8Val;
						break;
					}
					default : {}
				}
				return;
			}
			if ( _ui16Parm1 & 0x0800 ) { return; }
			switch ( _ui16Parm1 & 0xF000 ) {
				case 0x8000 : {
					pmThis->m_ui8PgmRegs[_ui16Parm1 & 0b11] = _ui8Val;
					pmThis->UpdatePgm();
					break;
				}
				case 0x9000 : {
					pmThis->m_ui8ChrLo[_ui16Parm1 & 0b111] = _ui8Val;
					pmThis->UpdateChr();
					break;
				}
				case 0xA000 : {
					pmThis->m_ui8ChrHi[_ui16Parm1 & 0b111] = _ui8Val;
					pmThis->UpdateChr();
					break;
				}
				case 0xB000 : {
					if ( _ui16Parm1 & 0b100 ) {
						pmThis->m_ui8NtHi[_ui16Parm1 & 0b11] = _ui8Val;
					}
					else {
						pmThis->m_ui8NtLo[_ui16Parm1 & 0b11] = _ui8Val;
					}
					pmThis->UpdateNametables();
					break;
				}
				case 0xD000 : {
					switch ( _ui16Parm1 & 0b11 ) {
						case 0 : {
							pmThis->m_ui8Mode = _ui8Val;
							break;
						}
						case 1 : {
							pmThis->m_ui8Mirror = _ui8Val;
							break;
						}
						case 2 : {
							pmThis->m_ui8PpuControl = _ui8Val;
							break;
						}
						default : {
							pmThis->m_ui8Outer = _ui8Val;
						}
					}
					pmThis->UpdatePgm();
					pmThis->UpdateChr();
					pmThis->UpdateNametables();
					break;
				}
				default : {}
			}
		}

		/**
		 * Watches the PPU address bus: clocks the IRQ on every PPU A12 rise (source 1, unfiltered) or every PPU access (source 2).
		 *
		 * \param _pvParm0 This object.
		 * \param _ui16Addr The address the PPU put on its bus.
		 */
		static void LSN_FASTCALL						PpuAddressWatcher( void * _pvParm0, uint16_t _ui16Addr ) {
			CMapper209 * pmThis = reinterpret_cast<CMapper209 *>(_pvParm0);
			if ( (pmThis->m_ui8IrqMode & 0b11) == 2 ) {
				pmThis->ClockIrq();
			}
			else {
				const bool bA12 = (_ui16Addr & 0x1000) != 0;
				if ( bA12 && !pmThis->m_bA12 ) {
					pmThis->ClockIrq();
				}
				pmThis->m_bA12 = bA12;
			}
		}
	};

}	// namespace lsn
