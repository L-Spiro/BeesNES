/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 083 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

#include <vector>

namespace lsn {

	/**
	 * Class CMapper083
	 * \brief Mapper 083 implementation.
	 *
	 * Description: Mapper 083 implementation.
	 */
	class CMapper083 : public CMapperBase {
	public :
		CMapper083() {
		}
		virtual ~CMapper083() {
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
			m_ui16SubMapper = m_prRom->riInfo.bNes20 ? m_prRom->riInfo.ui16SubMapper : uint16_t( m_prRom->vChrRom.size() >= 512 * 1024 ? 1 : 0 );
			m_vRam.clear();
			if ( m_ui16SubMapper == 2 ) {
				m_vRam.resize( 32 * 1024 );
				LoadBatteryRam( m_vRam.data(), m_vRam.size() );
			}
			else if ( m_ui16SubMapper != 3 && (!m_prRom->riInfo.bNes20 || m_prRom->i32WorkRamSize > 0 || m_prRom->i32SaveRamSize > 0) ) {
				m_vRam.resize( 8 * 1024 );
			}
			std::memset( m_ui8PgmRegs, 0, sizeof( m_ui8PgmRegs ) );
			std::memset( m_ui8ChrRegs, 0, sizeof( m_ui8ChrRegs ) );
			std::memset( m_ui8Scratch, 0, sizeof( m_ui8Scratch ) );
			m_ui8Base = m_ui8Mode = 0;
			m_ui16IrqCounter = 0;
			m_bIrqCounting = false;
			m_bIrqA12 = false;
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
			m_pbPpuBusCony = _pbPpuBus;

			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x8000; I < 0xA000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper083::ReadPgm<0>, this, uint16_t( I - 0x8000 ) );
			}
			for ( uint32_t I = 0xA000; I < 0xC000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper083::ReadPgm<1>, this, uint16_t( I - 0xA000 ) );
			}
			for ( uint32_t I = 0xC000; I < 0xE000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper083::ReadPgm<2>, this, uint16_t( I - 0xC000 ) );
			}
			for ( uint32_t I = 0xE000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper083::ReadPgm<3>, this, uint16_t( I - 0xE000 ) );
			}
			// PPU.
			if ( m_prRom->vChrRom.size() ) {
				for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
					_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper083::ReadChr, this, uint16_t( I ) );
				}
			}
			// RAM.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper083::Read_6000_7FFF, this, uint16_t( I - 0x6000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper083::Write_6000_7FFF, this, uint16_t( I - 0x6000 ) );
			}
			for ( uint32_t I = 0x5000; I < 0x6000; ++I ) {
				if ( (I & 0xF100) == 0x5100 ) {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper083::ReadScratch_5100, this, uint16_t( I & 0b11 ) );
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper083::WriteScratch_5100, this, uint16_t( I & 0b11 ) );
				}
				else {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper083::ReadPad_5000, this, 0 );
				}
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper083::WriteRegister, this, uint16_t( I ) );
			}


			// ================
			// MIRRORING
			// ================
			ApplyControllableMirrorMap( _pbPpuBus );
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
			if ( m_bIrqCounting && !m_bIrqA12 ) {
				ClockIrq();
			}
		}


	protected :
		// == Members.
		std::vector<uint8_t>							m_vRam;											/**< 8 KiB WRAM, or the 32 KiB PRG-NVRAM of submapper 2. */
		CPpuBus *										m_pbPpuBusCony = nullptr;						/**< The PPU bus, for switching the A12 watcher on and off. */
		uint16_t										m_ui16SubMapper = 0;							/**< The board: 0 = standard, 1 = 2 KiB CHR banks (512 KiB CHR), 2 = 4-in-1 with PRG-NVRAM, 3 = 4-in-1 without PRG RAM. */
		uint16_t										m_ui16IrqCounter = 0;							/**< The 16-bit IRQ counter. */
		uint8_t											m_ui8PgmRegs[4] = {};							/**< The 8 KiB PGM bank registers ($8300-$8303). */
		uint8_t											m_ui8ChrRegs[8] = {};							/**< The CHR bank registers ($8310-$8317). */
		uint8_t											m_ui8Scratch[4] = {};							/**< The scratch RAM ($5100-$5103). */
		uint8_t											m_ui8Base = 0;									/**< The PGM base register ($8000). */
		uint8_t											m_ui8Mode = 0;									/**< The mode register ($8100): bit 7 = IRQ enable, bit 6 = count down, bit 5 = ROM at $6000, bits 4-3 = PGM mode, bits 1-0 = mirroring. */
		uint8_t											m_ui8Pad = 0;									/**< The solder pad value read at $5000. */
		bool											m_bIrqCounting = false;							/**< The IRQ counter is counting. */
		bool											m_bIrqA12 = false;								/**< The IRQ counter is clocked by PPU A12 rises rather than M2 ($8318). */
		bool											m_bA12 = false;									/**< The last PPU A12 level seen. */
		uint32_t										m_ui32Rom6000 = 0;								/**< The PGM ROM offset of the 8 KiB window at $6000. */
		uint32_t										m_ui32PgmOffsets[4] = {};						/**< The PGM ROM offsets of the 8 KiB windows at $8000, $A000, $C000, and $E000. */
		uint32_t										m_ui32ChrOffsets[8] = {};						/**< The CHR ROM offsets of the 1 KiB pattern windows. */


		// == Functions.
		/**
		 * Saves the PRG-NVRAM of submapper 2.
		 */
		void											SaveBattery() {
			if ( m_ui16SubMapper == 2 && m_vRam.size() ) {
				SaveBatteryRam( m_vRam.data(), m_vRam.size() );
			}
		}

		/**
		 * Applies the PGM base, the mode, and the bank registers to the PGM and CHR windows and the mirroring.
		 */
		void											UpdateBanks() {
			uint32_t ui32Base16;
			uint32_t ui32ChrOuter = 0;
			switch ( m_ui16SubMapper ) {
				case 2 : {
					ui32Base16 = m_ui8Base & 0x3F;
					ui32ChrOuter = uint32_t( (m_ui8Base >> 4) & 0b11 ) << 8;
					break;
				}
				case 3 : {
					ui32Base16 = m_ui8Base & 0x3F;
					ui32ChrOuter = uint32_t( (m_ui8Base >> 6) & 0b11 ) << 8;
					break;
				}
				default : {
					ui32Base16 = m_ui8Base;
				}
			}
			const bool bA17 = m_ui16SubMapper != 3;
			const uint32_t ui32Inner16 = bA17 ? 0x0F : 0x07;
			const uint32_t ui32Inner8 = bA17 ? 0x1F : 0x0F;
			const uint32_t ui32Outer8 = (ui32Base16 << 1) & ~ui32Inner8;
			uint32_t ui32Banks[4];
			switch ( (m_ui8Mode >> 3) & 0b11 ) {
				case 0 : {
					ui32Banks[0] = ui32Base16 << 1;
					ui32Banks[1] = ui32Banks[0] + 1;
					ui32Banks[2] = (ui32Base16 | ui32Inner16) << 1;
					ui32Banks[3] = ui32Banks[2] + 1;
					break;
				}
				case 1 : {
					ui32Banks[0] = ui32Banks[2] = ui32Base16 << 1;
					ui32Banks[1] = ui32Banks[3] = (ui32Base16 << 1) + 1;
					break;
				}
				default : {
					for ( size_t I = 0; I < 3; ++I ) {
						ui32Banks[I] = ui32Outer8 | (m_ui8PgmRegs[I] & ui32Inner8);
					}
					ui32Banks[3] = ui32Outer8 | ui32Inner8;
				}
			}
			const uint32_t ui32Count = std::max<uint32_t>( uint32_t( m_prRom->vPrgRom.size() / 0x2000 ), 1 );
			for ( size_t I = 0; I < 4; ++I ) {
				m_ui32PgmOffsets[I] = (ui32Banks[I] % ui32Count) * 0x2000;
			}
			m_ui32Rom6000 = ((ui32Outer8 | (m_ui8PgmRegs[3] & ui32Inner8)) % ui32Count) * 0x2000;

			const uint32_t ui32ChrCount = std::max<uint32_t>( uint32_t( m_prRom->vChrRom.size() / 0x400 ), 1 );
			if ( m_ui16SubMapper == 1 ) {
				static const size_t sRegs[4] = { 0, 1, 6, 7 };
				for ( size_t I = 0; I < 4; ++I ) {
					const uint32_t ui32Bank = uint32_t( m_ui8ChrRegs[sRegs[I]] ) << 1;
					m_ui32ChrOffsets[I*2] = (ui32Bank % ui32ChrCount) * 0x400;
					m_ui32ChrOffsets[I*2+1] = ((ui32Bank + 1) % ui32ChrCount) * 0x400;
				}
			}
			else {
				for ( size_t I = 0; I < 8; ++I ) {
					m_ui32ChrOffsets[I] = ((ui32ChrOuter | m_ui8ChrRegs[I]) % ui32ChrCount) * 0x400;
				}
			}

			switch ( m_ui8Mode & 0b11 ) {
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
		}

		/**
		 * Installs the PPU A12 watcher if the IRQ counts PPU A12 rises, or removes it.
		 */
		void											UpdateIrqSource() {
			if ( m_pbPpuBusCony ) {
				if ( m_bIrqA12 ) {
					m_pbPpuBusCony->SetAddressWatcher( &CMapper083::PpuAddressWatcher, this );
				}
				else {
					m_pbPpuBusCony->SetAddressWatcher( nullptr, nullptr );
				}
			}
		}

		/**
		 * Counts the IRQ counter up or down ($8100 bit 6).  Reaching 0 stops counting and raises the IRQ.
		 */
		inline void										ClockIrq() {
			m_ui16IrqCounter = (m_ui8Mode & 0b01000000) ? uint16_t( m_ui16IrqCounter - 1 ) : uint16_t( m_ui16IrqCounter + 1 );
			if ( m_ui16IrqCounter == 0 ) {
				m_bIrqCounting = false;
				m_pInterruptable->Irq( LSN_IS_MAPPER );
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
			CMapper083 * pmThis = reinterpret_cast<CMapper083 *>(_pvParm0);
			_ui8Ret = pmThis->m_prRom->vPrgRom[pmThis->m_ui32PgmOffsets[_uWindow] + _ui16Parm1];
		}

		/**
		 * Reads CHR ROM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadChr( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper083 * pmThis = reinterpret_cast<CMapper083 *>(_pvParm0);
			_ui8Ret = pmThis->m_prRom->vChrRom[pmThis->m_ui32ChrOffsets[_ui16Parm1 >> 10] + (_ui16Parm1 & 0x3FF)];
		}

		/**
		 * Reads $6000-$7FFF: a PGM ROM bank ($8100 bit 5), the PRG RAM, or open bus.  Submapper 2 always maps its PRG-NVRAM, banked by
		 *	$8000 bits 7-6.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read_6000_7FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper083 * pmThis = reinterpret_cast<CMapper083 *>(_pvParm0);
			if ( pmThis->m_ui16SubMapper == 2 ) {
				_ui8Ret = pmThis->m_vRam[(size_t( pmThis->m_ui8Base >> 6 ) << 13) + _ui16Parm1];
			}
			else if ( pmThis->m_ui8Mode & 0b00100000 ) {
				_ui8Ret = pmThis->m_prRom->vPrgRom[pmThis->m_ui32Rom6000 + _ui16Parm1];
			}
			else if ( pmThis->m_vRam.size() ) {
				_ui8Ret = pmThis->m_vRam[_ui16Parm1];
			}
		}

		/**
		 * Writes the PRG RAM at $6000-$7FFF (ignored while ROM is mapped there).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write_6000_7FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper083 * pmThis = reinterpret_cast<CMapper083 *>(_pvParm0);
			if ( pmThis->m_ui16SubMapper == 2 ) {
				pmThis->m_vRam[(size_t( pmThis->m_ui8Base >> 6 ) << 13) + _ui16Parm1] = _ui8Val;
			}
			else if ( !(pmThis->m_ui8Mode & 0b00100000) && pmThis->m_vRam.size() ) {
				pmThis->m_vRam[_ui16Parm1] = _ui8Val;
			}
		}

		/**
		 * Reads the solder pad ($5000, masked with $F100; bits 1-0, the other bits are open bus).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadPad_5000( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper083 * pmThis = reinterpret_cast<CMapper083 *>(_pvParm0);
			_ui8Ret = uint8_t( (_ui8Ret & 0b11111100) | (pmThis->m_ui8Pad & 0b11) );
		}

		/**
		 * Reads the scratch RAM ($5100-$5103, masked with $F103).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadScratch_5100( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			_ui8Ret = reinterpret_cast<CMapper083 *>(_pvParm0)->m_ui8Scratch[_ui16Parm1];
		}

		/**
		 * Writes the scratch RAM ($5100-$5103, masked with $F103).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteScratch_5100( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			reinterpret_cast<CMapper083 *>(_pvParm0)->m_ui8Scratch[_ui16Parm1] = _ui8Val;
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
			CMapper083 * pmThis = reinterpret_cast<CMapper083 *>(_pvParm0);
			switch ( _ui16Parm1 & 0x8300 ) {
				case 0x8000 : {
					pmThis->m_ui8Base = _ui8Val;
					pmThis->UpdateBanks();
					break;
				}
				case 0x8100 : {
					pmThis->m_ui8Mode = _ui8Val;
					pmThis->UpdateBanks();
					break;
				}
				case 0x8200 : {
					if ( _ui16Parm1 & 0b1 ) {
						pmThis->m_ui16IrqCounter = uint16_t( (pmThis->m_ui16IrqCounter & 0x00FF) | (uint16_t( _ui8Val ) << 8) );
						pmThis->m_bIrqCounting = (pmThis->m_ui8Mode & 0b10000000) != 0;
					}
					else {
						pmThis->m_ui16IrqCounter = uint16_t( (pmThis->m_ui16IrqCounter & 0xFF00) | _ui8Val );
						pmThis->m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
					}
					break;
				}
				case 0x8300 : {
					if ( (_ui16Parm1 & 0x8318) == 0x8318 ) {
						pmThis->m_bIrqA12 = _ui8Val != 0;
						pmThis->UpdateIrqSource();
					}
					else if ( _ui16Parm1 & 0x0010 ) {
						pmThis->m_ui8ChrRegs[_ui16Parm1 & 0b111] = _ui8Val;
						pmThis->UpdateBanks();
					}
					else {
						pmThis->m_ui8PgmRegs[_ui16Parm1 & 0b11] = _ui8Val;
						pmThis->UpdateBanks();
					}
					break;
				}
				default : {}
			}
		}

		/**
		 * Watches the PPU address bus and clocks the IRQ counter on every PPU A12 rise (unfiltered).
		 *
		 * \param _pvParm0 This object.
		 * \param _ui16Addr The address the PPU put on its bus.
		 */
		static void LSN_FASTCALL						PpuAddressWatcher( void * _pvParm0, uint16_t _ui16Addr ) {
			CMapper083 * pmThis = reinterpret_cast<CMapper083 *>(_pvParm0);
			const bool bA12 = (_ui16Addr & 0x1000) != 0;
			if ( bA12 && !pmThis->m_bA12 && pmThis->m_bIrqCounting ) {
				pmThis->ClockIrq();
			}
			pmThis->m_bA12 = bA12;
		}
	};

}	// namespace lsn
