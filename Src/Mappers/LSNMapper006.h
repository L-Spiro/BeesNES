/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 006 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

#include <vector>

namespace lsn {

	/**
	 * Class CMapper006
	 * \brief Mapper 006 implementation.
	 *
	 * Description: Mapper 006 implementation.
	 */
	class CMapper006 : public CMapperBase {
	public :
		CMapper006() {
		}
		virtual ~CMapper006() {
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
			PowerOn();
		}

		/**
		 * Applies mapping to the CPU and PPU busses.  This happens on every hard reset, which reloads the PGM and CHR memory, restores the
		 *	power-on registers, and copies the trainer.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) {
			CMapperBase::ApplyMap( _pbCpuBus, _pbPpuBus );
			m_pbPpuBusFfe = _pbPpuBus;
			PowerOn();

			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x8000; I < 0xA000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper006::ReadPgm<0>, this, uint16_t( I & 0x1FFF ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper006::WritePgm<0>, this, uint16_t( I & 0x1FFF ) );
			}
			for ( uint32_t I = 0xA000; I < 0xC000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper006::ReadPgm<1>, this, uint16_t( I & 0x1FFF ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper006::WritePgm<1>, this, uint16_t( I & 0x1FFF ) );
			}
			for ( uint32_t I = 0xC000; I < 0xE000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper006::ReadPgm<2>, this, uint16_t( I & 0x1FFF ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper006::WritePgm<2>, this, uint16_t( I & 0x1FFF ) );
			}
			for ( uint32_t I = 0xE000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper006::ReadPgm<3>, this, uint16_t( I & 0x1FFF ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper006::WritePgm<3>, this, uint16_t( I & 0x1FFF ) );
			}
			_pbCpuBus->SetReadFunc( 0xFFFC, &CMapper006::ReadResetVector<false>, this, uint16_t( 0xFFFC & 0x1FFF ) );
			_pbCpuBus->SetReadFunc( 0xFFFD, &CMapper006::ReadResetVector<true>, this, uint16_t( 0xFFFD & 0x1FFF ) );
			_pbCpuBus->SetDebugReadFunc( 0xFFFC, &CMapper006::DebugReadResetVector<false>, this, uint16_t( 0xFFFC & 0x1FFF ) );
			_pbCpuBus->SetDebugReadFunc( 0xFFFD, &CMapper006::DebugReadResetVector<true>, this, uint16_t( 0xFFFD & 0x1FFF ) );
			// PPU.
			for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper006::ReadChr, this, uint16_t( I ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper006::WriteChr, this, uint16_t( I ) );
			}
			// RAM.
			for ( uint32_t I = 0x5000; I < 0x6000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper006::ReadScratch, this, uint16_t( I - 0x5000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper006::WriteScratch, this, uint16_t( I - 0x5000 ) );
			}
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper006::ReadWram, this, uint16_t( I - 0x6000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper006::WriteWram, this, uint16_t( I - 0x6000 ) );
			}
			for ( uint32_t I = 0x4800; I < 0x4800 + sizeof( m_ui8BootStub ); ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper006::ReadBootStub, this, uint16_t( I - 0x4800 ) );
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x42FC; I <= 0x42FF; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper006::Write1M_42FC_42FF, this, uint16_t( I & 0b11 ) );
			}
			for ( uint32_t I = 0x43FC; I <= 0x43FF; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper006::Write2M4M_43FC_43FF, this, uint16_t( I & 0b11 ) );
			}
			for ( uint32_t I = 0x4500; I <= 0x451B; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper006::Write_4500_451B, this, uint16_t( I - 0x4500 ) );
			}
			_pbCpuBus->SetReadFunc( 0x4500, &CMapper006::ReadState_4500_4501, this, 0 );
			_pbCpuBus->SetReadFunc( 0x4501, &CMapper006::ReadState_4500_4501, this, 1 );
			_pbCpuBus->SetWriteFunc( 0x4024, &CMapper006::WriteFdsData_4024, this, 0 );
			_pbCpuBus->SetWriteFunc( 0x4025, &CMapper006::WriteFdsControl_4025, this, 0 );


			// ================
			// MIRRORING
			// ================
			for ( uint32_t I = 0x2000; I < 0x3F00; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper006::ReadNametable, this, uint16_t( (I - 0x2000) % 0x1000 ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper006::WriteNametable, this, uint16_t( (I - 0x2000) % 0x1000 ) );
			}
			UpdateIrqSource();
		}

		/**
		 * Ticks with the CPU.
		 */
		virtual void									Tick() {
			if ( m_bIrqEnabled && !(m_ui8Mode4500 & 0b00001000) ) {
				ClockIrq();
			}
			if ( m_bFdsIrqEnabled ) {
				m_ui16FdsTimer += 3;
				if LSN_UNLIKELY( m_ui16FdsTimer >= 448 ) {
					m_ui16FdsTimer -= 448;
					m_pInterruptable->Irq( LSN_IS_FDS );
				}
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
		std::vector<uint8_t>							m_vPgm;											/**< The 512 KiB PGM DRAM (the ROM image is loaded into it). */
		std::vector<uint8_t>							m_vChrRam;										/**< The 256 KiB CHR RAM. */
		std::vector<uint8_t>							m_vWram;										/**< The 32 KiB WRAM (4 banks of 8 KiB). */
		std::vector<uint8_t>							m_vScratch;										/**< The 4 KiB scratch RAM at $5000-$5FFF. */
		CPpuBus *										m_pbPpuBusFfe = nullptr;						/**< The PPU bus, for switching the PA12 watcher on and off. */
		uint32_t										m_ui32PgmOffsets[4] = {};						/**< The DRAM offsets of the 8 KiB PGM windows at $8000, $A000, $C000, and $E000. */
		uint32_t										m_ui32ChrOffsets[8] = {};						/**< The CHR RAM offsets of the 1 KiB pattern windows. */
		uint32_t										m_ui32NtOffsets[4] = {};						/**< The CHR RAM offsets of the 4 nametables when they come from CHR RAM. */
		uint32_t										m_ui32WramOffset = 0;							/**< The offset of the 8 KiB WRAM bank at $6000. */
		uint16_t										m_ui16IrqCounter = 0;							/**< The 16-bit up-counting IRQ counter. */
		uint16_t										m_ui16FdsTimer = 0;								/**< The FDS-style timer, in thirds of a CPU cycle. */
		uint16_t										m_ui16BootAddr = 0;								/**< The address the reset vector reads return while a trainer boot is pending. */
		uint8_t											m_ui8BootStub[6] = { 0x20, 0x03, 0x70, 0x6C, 0xFC, 0xFF };	/**< JSR $7003, JMP ($FFFC): calls the trainer, then starts the game. */
		uint8_t											m_ui8Latch = 0;									/**< The 6-bit latch ($8000-$FFFF writes while PGM is write-protected). */
		uint8_t											m_ui8LatchMode = 0;								/**< The latch-based banking mode ($42FC-$42FF D7-D5). */
		uint8_t											m_ui8Mirror = 0;								/**< The mirroring selection: A0 of $42FC-$42FF times 2 plus D4. */
		uint8_t											m_ui8Mode4500 = 0;								/**< The $4500 register. */
		uint8_t											m_ui8Chr2M4M = 0;								/**< The 8 KiB CHR bank from $43FC-$43FF. */
		uint8_t											m_ui8Pgm4M[4] = {};								/**< The 4M-mode PGM banks ($4504-$4507). */
		uint8_t											m_ui8Pgm2M[4] = {};								/**< The 2M-mode PGM banks ($8000, $A000, $C000, $E000). */
		uint8_t											m_ui8Chr1K[8] = {};								/**< The 1 KiB CHR banks ($4510-$4517). */
		uint8_t											m_ui8Nt1K[4] = {};								/**< The 1 KiB nametable banks ($4518-$451B). */
		uint8_t											m_ui8Boot = 0;									/**< 0 = normal, 1 = the reset vector reads are redirected, 2 = the boot stub at $4800 is running. */
		bool											m_bPgmProtect = false;							/**< PGM is write-protected and the latch is enabled ($42FC-$42FF A1). */
		bool											m_b2M4M = false;								/**< 2M/4M PGM banking is enabled ($43FC-$43FF A0 = 0). */
		bool											m_b2M = false;									/**< 2M (rather than 4M) PGM banking ($43FC-$43FF A1). */
		bool											m_bChrProtect = false;							/**< CHR RAM is write-protected (latch modes 4-7). */
		bool											m_bIrqEnabled = false;							/**< The IRQ counter is counting. */
		bool											m_bA12 = false;									/**< The last PPU A12 level seen by the watcher. */
		bool											m_bFdsIrqEnabled = false;						/**< The FDS-style timer IRQ is enabled ($4025 bit 7). */


		// == Functions.
		/**
		 * Sets the board-specific power-on registers: the Magic Card 1M/2M state for mapper 6.  The NES 2.0 submapper selects the latch
		 *	mode; NES 1.0 images use mode 1.
		 */
		virtual void									PowerOnRegisters() {
			Write4500( 0x42 );
			const uint8_t ui8Mode = uint8_t( m_prRom->riInfo.bNes20 ? (m_prRom->riInfo.ui16SubMapper & 0b111) : 1 );
			Write1M( 0b11, uint8_t( (ui8Mode << 5) | (m_prRom->riInfo.mmMirroring == LSN_MM_VERTICAL ? 0x00 : 0x10) ) );
			Write2M4M( 0b11, 0x00 );
		}

		/**
		 * Gets the trainer's load address.
		 *
		 * \return Returns the CPU address to which the 512-byte trainer is copied.
		 */
		virtual uint16_t								TrainerAddress() const { return 0x7000; }

		/**
		 * Determines whether the trainer is called (JSR $7003, then the game's reset vector) or jumped to (its first byte) on a hard reset.
		 *
		 * \return Returns true if the trainer is called.
		 */
		virtual bool									TrainerIsCalled() const { return true; }

		/**
		 * Reloads the PGM and CHR memory, clears the RAM, restores the power-on registers, and copies the trainer.
		 */
		void											PowerOn() {
			const size_t sPgmSize = std::max<size_t>( (m_prRom->vPrgRom.size() + 0x1FFF) & ~size_t( 0x1FFF ), 0x2000 );
			m_vPgm.assign( std::min<size_t>( sPgmSize, 512 * 1024 ), 0 );
			std::memcpy( m_vPgm.data(), m_prRom->vPrgRom.data(), std::min( m_prRom->vPrgRom.size(), m_vPgm.size() ) );
			m_vChrRam.assign( 256 * 1024, 0 );
			std::memcpy( m_vChrRam.data(), m_prRom->vChrRom.data(), std::min( m_prRom->vChrRom.size(), m_vChrRam.size() ) );
			m_vWram.assign( 32 * 1024, 0 );
			m_vScratch.assign( 4 * 1024, 0 );

			m_ui8Latch = 0;
			m_ui16IrqCounter = 0;
			m_ui16FdsTimer = 0;
			m_bIrqEnabled = false;
			m_bFdsIrqEnabled = false;
			m_bA12 = false;
			for ( uint8_t I = 0; I < 4; ++I ) {
				m_ui8Pgm2M[I] = I;
				m_ui8Nt1K[I] = I;
			}
			const uint32_t ui32Banks = uint32_t( m_vPgm.size() / 0x2000 );
			for ( uint8_t I = 0; I < 4; ++I ) {
				m_ui8Pgm4M[I] = uint8_t( (ui32Banks + 0x40 - 4 + I) & 0x3F );
			}
			for ( uint8_t I = 0; I < 8; ++I ) {
				m_ui8Chr1K[I] = I;
			}
			PowerOnRegisters();

			m_ui8Boot = 0;
			if ( m_prRom->vTrainerData.size() >= 512 ) {
				const uint16_t ui16Addr = TrainerAddress();
				for ( uint16_t I = 0; I < 512; ++I ) {
					PokeRam( uint16_t( ui16Addr + I ), m_prRom->vTrainerData[I] );
				}
				m_ui8Boot = 1;
				m_ui16BootAddr = TrainerIsCalled() ? 0x4800 : ui16Addr;
			}
		}

		/**
		 * Writes a byte to the scratch RAM or WRAM bank 0 by CPU address (used to copy the trainer).
		 *
		 * \param _ui16Addr The CPU address ($5000-$7FFF).
		 * \param _ui8Val The value to write.
		 */
		void											PokeRam( uint16_t _ui16Addr, uint8_t _ui8Val ) {
			if ( _ui16Addr >= 0x5000 && _ui16Addr < 0x6000 ) {
				m_vScratch[_ui16Addr - 0x5000] = _ui8Val;
			}
			else if ( _ui16Addr >= 0x6000 && _ui16Addr < 0x8000 ) {
				m_vWram[_ui16Addr - 0x6000] = _ui8Val;
			}
		}

		/**
		 * Handles a write to $42FC-$42FF (1M banking mode).
		 *
		 * \param _ui8Addr The low 2 bits of the address (A1 = PGM write-protect, A0 = mirroring type).
		 * \param _ui8Val The value written (D7-D5 = latch mode, D4 = mirroring setting).
		 */
		void											Write1M( uint8_t _ui8Addr, uint8_t _ui8Val ) {
			m_bPgmProtect = (_ui8Addr & 0b10) != 0;
			m_ui8Mirror = uint8_t( ((_ui8Addr & 0b01) << 1) | ((_ui8Val >> 4) & 1) );
			m_ui8LatchMode = uint8_t( _ui8Val >> 5 );
			switch ( m_ui8Mirror ) {
				case 0 : {
					m_mmMirror = LSN_MM_1_SCREEN_A;
					break;
				}
				case 1 : {
					m_mmMirror = LSN_MM_1_SCREEN_B;
					break;
				}
				case 2 : {
					m_mmMirror = LSN_MM_VERTICAL;
					break;
				}
				default : {
					m_mmMirror = LSN_MM_HORIZONTAL;
				}
			}
			UpdateBanks();
		}

		/**
		 * Handles a write to $43FC-$43FF (2M/4M banking mode).
		 *
		 * \param _ui8Addr The low 2 bits of the address (A0 = 0 enables 2M/4M banking, A1 selects 2M).
		 * \param _ui8Val The value written (D1-D0 = 8 KiB CHR bank).
		 */
		void											Write2M4M( uint8_t _ui8Addr, uint8_t _ui8Val ) {
			m_b2M4M = (_ui8Addr & 0b01) == 0;
			m_b2M = (_ui8Addr & 0b10) != 0;
			m_ui8Chr2M4M = _ui8Val & 0b11;
			UpdateBanks();
		}

		/**
		 * Handles a write to $4500.
		 *
		 * \param _ui8Val The value written.
		 */
		void											Write4500( uint8_t _ui8Val ) {
			m_ui8Mode4500 = _ui8Val;
			m_ui32WramOffset = uint32_t( (_ui8Val >> 4) & 0b11 ) * 0x2000;
			UpdateBanks();
			UpdateIrqSource();
		}

		/**
		 * Installs the PPU A12 watcher if the IRQ counter counts PA12 rises ($4500 bit 3), or removes it.
		 */
		void											UpdateIrqSource() {
			if ( m_pbPpuBusFfe ) {
				if ( m_ui8Mode4500 & 0b00001000 ) {
					m_pbPpuBusFfe->SetAddressWatcher( &CMapper006::PpuAddressWatcher, this );
				}
				else {
					m_pbPpuBusFfe->SetAddressWatcher( nullptr, nullptr );
				}
			}
		}

		/**
		 * Advances the IRQ counter.  The IRQ fires, and counting stops, when it wraps from $FFFF to $0000.
		 */
		inline void										ClockIrq() {
			if LSN_UNLIKELY( ++m_ui16IrqCounter == 0 ) {
				m_bIrqEnabled = false;
				m_pInterruptable->Irq( LSN_IS_MAPPER );
			}
		}

		/**
		 * Applies the banking registers to the PGM, CHR, and nametable windows.
		 */
		void											UpdateBanks() {
			uint8_t ui8Pgm[4];
			uint8_t ui8Chr8 = 0;
			switch ( m_ui8LatchMode ) {
				case 0 : {
					Pgm16( ui8Pgm, m_ui8Latch & 0b111, 7 );
					break;
				}
				case 1 : {
					Pgm16( ui8Pgm, (m_ui8Latch >> 2) & 0b1111, 7 );
					ui8Chr8 = m_ui8Latch & 0b11;
					break;
				}
				case 2 : {
					Pgm16( ui8Pgm, m_ui8Latch & 0b1111, 15 );
					break;
				}
				case 3 : {
					Pgm16( ui8Pgm, 15, m_ui8Latch & 0b1111 );
					ui8Chr8 = (m_ui8Latch >> 4) & 0b11;
					break;
				}
				case 4 : {
					Pgm32( ui8Pgm, (m_ui8Latch >> 4) & 0b11 );
					ui8Chr8 = m_ui8Latch & 0b11;
					break;
				}
				case 5 : {
					Pgm32( ui8Pgm, 3 );
					ui8Chr8 = m_ui8Latch & 0b11;
					break;
				}
				case 6 : {
					Pgm32( ui8Pgm, 3 );
					ui8Chr8 = m_ui8Latch & 0b1;
					break;
				}
				default : {
					Pgm32( ui8Pgm, 3 );
				}
			}
			m_bChrProtect = m_ui8LatchMode >= 4;
			if ( m_b2M4M ) {
				for ( uint8_t I = 0; I < 4; ++I ) {
					ui8Pgm[I] = m_b2M ? (m_ui8Pgm2M[I] & 0x1F) : (m_ui8Pgm4M[I] & 0x3F);
				}
				ui8Chr8 = m_ui8Chr2M4M;
			}

			const uint32_t ui32Banks = uint32_t( m_vPgm.size() / 0x2000 );
			for ( uint8_t I = 0; I < 4; ++I ) {
				m_ui32PgmOffsets[I] = (ui8Pgm[I] % ui32Banks) * 0x2000;
			}
			const uint32_t ui32ChrMask = uint32_t( m_vChrRam.size() - 1 );
			for ( uint8_t I = 0; I < 8; ++I ) {
				m_ui32ChrOffsets[I] = (m_ui8Mode4500 & 0b00000001) ?
					((uint32_t( m_ui8Chr1K[I] ) * 0x400) & ui32ChrMask) :
					((uint32_t( ui8Chr8 ) * 0x2000 + I * 0x400) & ui32ChrMask);
			}
			for ( uint8_t I = 0; I < 4; ++I ) {
				m_ui32NtOffsets[I] = (uint32_t( m_ui8Nt1K[I] ) * 0x400) & ui32ChrMask;
			}
		}

		/**
		 * Fills the 4 PGM windows with two 16 KiB banks.
		 *
		 * \param _pui8Pgm The 4 8-KiB window banks to fill.
		 * \param _ui8Lo The 16 KiB bank at $8000.
		 * \param _ui8Hi The 16 KiB bank at $C000.
		 */
		static void										Pgm16( uint8_t * _pui8Pgm, uint8_t _ui8Lo, uint8_t _ui8Hi ) {
			_pui8Pgm[0] = uint8_t( _ui8Lo * 2 );
			_pui8Pgm[1] = uint8_t( _ui8Lo * 2 + 1 );
			_pui8Pgm[2] = uint8_t( _ui8Hi * 2 );
			_pui8Pgm[3] = uint8_t( _ui8Hi * 2 + 1 );
		}

		/**
		 * Fills the 4 PGM windows with one 32 KiB bank.
		 *
		 * \param _pui8Pgm The 4 8-KiB window banks to fill.
		 * \param _ui8Bank The 32 KiB bank.
		 */
		static void										Pgm32( uint8_t * _pui8Pgm, uint8_t _ui8Bank ) {
			for ( uint8_t I = 0; I < 4; ++I ) {
				_pui8Pgm[I] = uint8_t( _ui8Bank * 4 + I );
			}
		}

		/**
		 * Reads PGM DRAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _uWindow The 8 KiB window (0-3).
		 */
		template <unsigned _uWindow>
		static void LSN_FASTCALL						ReadPgm( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			_ui8Ret = pmThis->m_vPgm[pmThis->m_ui32PgmOffsets[_uWindow] + _ui16Parm1];
		}

		/**
		 * Writes PGM DRAM while it is writable, otherwise the latch and the 2M bank register for the window.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 * \tparam _uWindow The 8 KiB window (0-3).
		 */
		template <unsigned _uWindow>
		static void LSN_FASTCALL						WritePgm( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			if ( pmThis->m_bPgmProtect ) {
				pmThis->m_ui8Latch = _ui8Val & 0x3F;
				pmThis->m_ui8Pgm2M[_uWindow] = _ui8Val;
				pmThis->UpdateBanks();
			}
			else {
				pmThis->m_vPgm[pmThis->m_ui32PgmOffsets[_uWindow] + _ui16Parm1] = _ui8Val;
			}
		}

		/**
		 * Debug read of the reset vector:  the value ReadResetVector() would return, without advancing the boot sequence.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _bHi True for $FFFD, false for $FFFC.
		 */
		template <bool _bHi>
		static void LSN_FASTCALL						DebugReadResetVector( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			const CMapper006 * pmThis = reinterpret_cast<const CMapper006 *>(_pvParm0);
			if ( pmThis->m_ui8Boot == 1 ) {
				_ui8Ret = _bHi ? uint8_t( pmThis->m_ui16BootAddr >> 8 ) : uint8_t( pmThis->m_ui16BootAddr );
				return;
			}
			ReadPgm<3>( _pvParm0, _ui16Parm1, _pui8Data, _ui8Ret );
		}

		/**
		 * Reads the reset vector.  After a hard reset with a trainer, the first fetch returns the boot address instead.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _bHi True for $FFFD, false for $FFFC.
		 */
		template <bool _bHi>
		static void LSN_FASTCALL						ReadResetVector( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			if ( pmThis->m_ui8Boot == 1 ) {
				_ui8Ret = _bHi ? uint8_t( pmThis->m_ui16BootAddr >> 8 ) : uint8_t( pmThis->m_ui16BootAddr );
				if ( _bHi ) {
					pmThis->m_ui8Boot = (pmThis->m_ui16BootAddr == 0x4800) ? 2 : 0;
				}
				return;
			}
			ReadPgm<3>( _pvParm0, _ui16Parm1, _pui8Data, _ui8Ret );
			if ( _bHi && pmThis->m_ui8Boot == 2 ) {
				pmThis->m_ui8Boot = 0;
			}
		}

		/**
		 * Reads the boot stub at $4800 while it is running (open bus otherwise).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadBootStub( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			if ( pmThis->m_ui8Boot == 2 ) {
				_ui8Ret = pmThis->m_ui8BootStub[_ui16Parm1];
			}
		}

		/**
		 * Reads CHR RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadChr( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			_ui8Ret = pmThis->m_vChrRam[pmThis->m_ui32ChrOffsets[_ui16Parm1 >> 10] + (_ui16Parm1 & 0x3FF)];
		}

		/**
		 * Writes CHR RAM unless it is write-protected.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteChr( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			if ( !pmThis->m_bChrProtect ) {
				pmThis->m_vChrRam[pmThis->m_ui32ChrOffsets[_ui16Parm1 >> 10] + (_ui16Parm1 & 0x3FF)] = _ui8Val;
			}
		}

		/**
		 * Reads a nametable from CIRAM (with the $42FC-$42FF mirroring) or from CHR RAM ($4500 bit 1 = 0).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadNametable( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			if ( pmThis->m_ui8Mode4500 & 0b00000010 ) {
				CMapperBase::Read_ControllableMirror( _pvParm0, _ui16Parm1, _pui8Data, _ui8Ret );
			}
			else {
				_ui8Ret = pmThis->m_vChrRam[pmThis->m_ui32NtOffsets[_ui16Parm1 >> 10] + (_ui16Parm1 & 0x3FF)];
			}
		}

		/**
		 * Writes a nametable to CIRAM (with the $42FC-$42FF mirroring) or to CHR RAM ($4500 bit 1 = 0).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteNametable( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			if ( pmThis->m_ui8Mode4500 & 0b00000010 ) {
				CMapperBase::Write_ControllableMirror( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
			}
			else {
				pmThis->m_vChrRam[pmThis->m_ui32NtOffsets[_ui16Parm1 >> 10] + (_ui16Parm1 & 0x3FF)] = _ui8Val;
			}
		}

		/**
		 * Reads the scratch RAM ($5000-$5FFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadScratch( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			_ui8Ret = reinterpret_cast<CMapper006 *>(_pvParm0)->m_vScratch[_ui16Parm1];
		}

		/**
		 * Writes the scratch RAM ($5000-$5FFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteScratch( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			reinterpret_cast<CMapper006 *>(_pvParm0)->m_vScratch[_ui16Parm1] = _ui8Val;
		}

		/**
		 * Reads the WRAM bank at $6000-$7FFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			_ui8Ret = pmThis->m_vWram[pmThis->m_ui32WramOffset + _ui16Parm1];
		}

		/**
		 * Writes the WRAM bank at $6000-$7FFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			pmThis->m_vWram[pmThis->m_ui32WramOffset + _ui16Parm1] = _ui8Val;
		}

		/**
		 * Writes the 1M banking register ($42FC-$42FF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write1M_42FC_42FF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			reinterpret_cast<CMapper006 *>(_pvParm0)->Write1M( uint8_t( _ui16Parm1 ), _ui8Val );
		}

		/**
		 * Writes the 2M/4M banking register ($43FC-$43FF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write2M4M_43FC_43FF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			reinterpret_cast<CMapper006 *>(_pvParm0)->Write2M4M( uint8_t( _ui16Parm1 ), _ui8Val );
		}

		/**
		 * Writes the Super Magic Card registers ($4500-$451B).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write_4500_451B( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			switch ( _ui16Parm1 ) {
				case 0x00 : {
					pmThis->Write4500( _ui8Val );
					break;
				}
				case 0x01 : {
					pmThis->m_bIrqEnabled = false;
					pmThis->m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
					break;
				}
				case 0x02 : {
					pmThis->m_ui16IrqCounter = uint16_t( (pmThis->m_ui16IrqCounter & 0xFF00) | _ui8Val );
					pmThis->m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
					break;
				}
				case 0x03 : {
					pmThis->m_ui16IrqCounter = uint16_t( (pmThis->m_ui16IrqCounter & 0x00FF) | (uint16_t( _ui8Val ) << 8) );
					pmThis->m_bIrqEnabled = true;
					pmThis->m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
					break;
				}
				case 0x04 : {}
				case 0x05 : {}
				case 0x06 : {}
				case 0x07 : {
					pmThis->m_ui8Pgm4M[_ui16Parm1 - 0x04] = _ui8Val & 0x3F;
					pmThis->UpdateBanks();
					break;
				}
				case 0x10 : {}
				case 0x11 : {}
				case 0x12 : {}
				case 0x13 : {}
				case 0x14 : {}
				case 0x15 : {}
				case 0x16 : {}
				case 0x17 : {
					pmThis->m_ui8Chr1K[_ui16Parm1 - 0x10] = _ui8Val;
					pmThis->UpdateBanks();
					break;
				}
				case 0x18 : {}
				case 0x19 : {}
				case 0x1A : {}
				case 0x1B : {
					pmThis->m_ui8Nt1K[_ui16Parm1 - 0x18] = _ui8Val;
					pmThis->UpdateBanks();
					break;
				}
				default : {}
			}
		}

		/**
		 * Reads the state registers ($4500 and $4501).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadState_4500_4501( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			if ( _ui16Parm1 == 0 ) {
				_ui8Ret = uint8_t( (pmThis->m_ui8Mirror >> 1) |
					(pmThis->m_bPgmProtect ? 0b10 : 0) |
					((pmThis->m_ui8Mirror & 1) << 2) |
					(pmThis->m_ui8LatchMode << 3) |
					0b01000000 );
			}
			else {
				_ui8Ret = uint8_t( ((pmThis->m_b2M4M && pmThis->m_b2M) ? 0b01 : 0) |
					((pmThis->m_b2M4M && !pmThis->m_b2M) ? 0b10 : 0) |
					(pmThis->m_ui8Latch << 2) );
			}
		}

		/**
		 * Acknowledges the FDS-style timer IRQ ($4024).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteFdsData_4024( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t /*_ui8Val*/ ) {
			reinterpret_cast<CMapper006 *>(_pvParm0)->m_pInterruptable->ClearIrq( LSN_IS_FDS );
		}

		/**
		 * Enables (bit 7) or disables the FDS-style timer IRQ, which fires every 1,792 master cycles (149 1/3 CPU cycles) ($4025).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteFdsControl_4025( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			const bool bEnable = (_ui8Val & 0b10000000) != 0;
			if ( bEnable && !pmThis->m_bFdsIrqEnabled ) {
				pmThis->m_ui16FdsTimer = 0;
			}
			pmThis->m_bFdsIrqEnabled = bEnable;
			if ( !bEnable ) {
				pmThis->m_pInterruptable->ClearIrq( LSN_IS_FDS );
			}
		}

		/**
		 * Watches the PPU address bus and clocks the IRQ counter on every PA12 rise ($4500 bit 3 = 1; unfiltered).
		 *
		 * \param _pvParm0 This object.
		 * \param _ui16Addr The address the PPU put on its bus.
		 */
		static void LSN_FASTCALL						PpuAddressWatcher( void * _pvParm0, uint16_t _ui16Addr ) {
			CMapper006 * pmThis = reinterpret_cast<CMapper006 *>(_pvParm0);
			const bool bA12 = (_ui16Addr & 0x1000) != 0;
			if ( bA12 && !pmThis->m_bA12 && pmThis->m_bIrqEnabled ) {
				pmThis->ClockIrq();
			}
			pmThis->m_bA12 = bA12;
		}
	};

}	// namespace lsn
