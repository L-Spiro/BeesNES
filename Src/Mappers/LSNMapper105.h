/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 105 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper105
	 * \brief Mapper 105 implementation.
	 *
	 * Description: Mapper 105 implementation.
	 */
	class CMapper105 : public CMapperBase {
	public :
		CMapper105() {
		}
		virtual ~CMapper105() {
		}


		// == Enumerations.
		enum : uint32_t {
			LSN_DIP_SWITCHES							= 0b0100,					/**< The DIP switches (bits 28-25 of the IRQ target; only the bit-27 switch closed, as on the tournament carts, for about 6.25 minutes on NTSC). */
			LSN_COUNTER_MASK							= 0x3FFFFFFF,				/**< The 30 bits of the counter. */
		};


		// == Functions.
		/**
		 * Gets the PGM bank size.
		 *
		 * \return Returns the size of the PGM banks.
		 */
		static constexpr uint16_t						PgmBankSize() { return 16 * 1024; }

		/**
		 * Gets the CHR bank size.
		 *
		 * \return Returns the size of the CHR banks.
		 */
		static constexpr uint16_t						ChrBankSize() { return 8 * 1024; }

		/**
		 * Gets the IRQ target:  bit 29 set and bits 28-25 from the DIP switches.
		 *
		 * \return Returns the counter value at which the IRQ fires.
		 */
		static constexpr uint32_t						IrqTarget() { return 0x20000000 | (LSN_DIP_SWITCHES << 25); }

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
			m_vPrgRam.assign( 8 * 1024, 0 );
			m_ui8Control = 0x0C;
			m_ui8ChrReg = 0x10;
			m_ui8PgmReg = 0;
			m_ui8Load = 0;
			m_ui8LoadCnt = 0;
			m_ui64LastWriteCycle = ~uint64_t( 0 );
			Lock();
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
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper105::ReadPgm, this, uint16_t( I - 0x8000 ) );
			}
			// RAM.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper105::ReadWram, this, uint16_t( I - 0x6000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper105::WriteWram, this, uint16_t( I - 0x6000 ) );
			}


			// ================
			// BANK-SELECT
			// ================
			// Control, bank swapping.
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper105::WriteSerial, this, uint16_t( I ) );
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
			if ( !(m_ui8ChrReg & 0b10000) ) {
				m_ui32IrqCounter = (m_ui32IrqCounter + 1) & LSN_COUNTER_MASK;
				if LSN_UNLIKELY( m_ui32IrqCounter == IrqTarget() ) {
					m_pInterruptable->Irq( LSN_IS_MAPPER );
				}
			}
		}

		/**
		 * Called to inform the mapper of a reset.  PRG switching is locked again (the first 32 KiB of the first chip is mapped).
		 */
		virtual void									Reset() override {
			Lock();
		}


	protected :
		// == Members.
		std::vector<uint8_t>							m_vPrgRam;					/**< The 8 KiB of PRG RAM. */
		uint64_t										m_ui64LastWriteCycle = ~uint64_t( 0 );	/**< The CPU cycle of the last serial write (the MMC1 ignores writes on consecutive cycles). */
		size_t											m_sPgmOffset[2] = {};		/**< The ROM offsets mapped at $8000 and $C000. */
		uint32_t										m_ui32IrqCounter = 0;		/**< The 30-bit M2 counter. */
		uint8_t											m_ui8Control = 0x0C;		/**< The MMC1 control register ($8000):  mirroring and PRG mode. */
		uint8_t											m_ui8ChrReg = 0x10;			/**< The repurposed CHR register ($A000):  I, O, and A. */
		uint8_t											m_ui8PgmReg = 0;			/**< The PRG register ($E000):  B and the PRG RAM disable. */
		uint8_t											m_ui8Load = 0;				/**< The MMC1 shift register. */
		uint8_t											m_ui8LoadCnt = 0;			/**< The bits written to the shift register. */
		uint8_t											m_ui8InitState = 0;			/**< 0 until I is written 0, 1 until I is then written 1, and 2 once PRG switching is unlocked. */


		// == Functions.
		/**
		 * Locks PRG switching (the state after power-on or reset) and holds the counter until the game starts it.
		 */
		void											Lock() {
			m_ui8InitState = 0;
			m_ui32IrqCounter = 0;
			UpdateBanks();
		}

		/**
		 * Applies the registers to the PRG banks and the mirroring.
		 */
		void											UpdateBanks() {
			const size_t sSize = std::max<size_t>( m_prRom->vPrgRom.size(), PgmBankSize() * 2 );
			const size_t sChip = 128 * 1024;
			if ( m_ui8InitState < 2 ) {
				m_sPgmOffset[0] = 0;
				m_sPgmOffset[1] = PgmBankSize();
			}
			else if ( !(m_ui8ChrReg & 0b01000) ) {
				const size_t sBase = size_t( (m_ui8ChrReg >> 1) & 0b011 ) * (PgmBankSize() * 2);
				m_sPgmOffset[0] = sBase % sSize;
				m_sPgmOffset[1] = (sBase + PgmBankSize()) % sSize;
			}
			else {
				const size_t sBank = m_ui8PgmReg & 0b0111;
				switch ( (m_ui8Control >> 2) & 0b11 ) {
					case 0 : {} LSN_FALLTHROUGH
					case 1 : {
						m_sPgmOffset[0] = (sChip + (sBank & ~size_t( 1 )) * PgmBankSize()) % sSize;
						m_sPgmOffset[1] = (sChip + (sBank | 1) * PgmBankSize()) % sSize;
						break;
					}
					case 2 : {
						m_sPgmOffset[0] = sChip % sSize;
						m_sPgmOffset[1] = (sChip + sBank * PgmBankSize()) % sSize;
						break;
					}
					default : {
						m_sPgmOffset[0] = (sChip + sBank * PgmBankSize()) % sSize;
						m_sPgmOffset[1] = (sChip + 7 * PgmBankSize()) % sSize;
					}
				}
			}
			switch ( m_ui8Control & 0b11 ) {
				case 0 : { m_mmMirror = LSN_MM_1_SCREEN_A; break; }
				case 1 : { m_mmMirror = LSN_MM_1_SCREEN_B; break; }
				case 2 : { m_mmMirror = LSN_MM_VERTICAL; break; }
				default : { m_mmMirror = LSN_MM_HORIZONTAL; }
			}
		}

		/**
		 * Writes the repurposed CHR register ($A000):  advances the unlock sequence and starts or stops the counter.
		 *
		 * \param _ui8Val The 5-bit value.
		 */
		void											WriteChrReg( uint8_t _ui8Val ) {
			m_ui8ChrReg = _ui8Val;
			if ( m_ui8InitState == 0 && !(_ui8Val & 0b10000) ) { m_ui8InitState = 1; }
			else if ( m_ui8InitState == 1 && (_ui8Val & 0b10000) ) { m_ui8InitState = 2; }
			if ( _ui8Val & 0b10000 ) {
				m_ui32IrqCounter = 0;
				m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
			}
			UpdateBanks();
		}

		/**
		 * Reads PRG ROM ($8000-$FFFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadPgm( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper105 * pmThis = reinterpret_cast<CMapper105 *>(_pvParm0);
			const size_t sOffset = pmThis->m_sPgmOffset[_ui16Parm1>>14] + (_ui16Parm1 & 0x3FFF);
			if LSN_LIKELY( sOffset < pmThis->m_prRom->vPrgRom.size() ) {
				_ui8Ret = pmThis->m_prRom->vPrgRom[sOffset];
			}
		}

		/**
		 * Reads PRG RAM ($6000-$7FFF), unless it is disabled ($E000 bit 4).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper105 * pmThis = reinterpret_cast<CMapper105 *>(_pvParm0);
			if ( !(pmThis->m_ui8PgmReg & 0b10000) ) {
				_ui8Ret = pmThis->m_vPrgRam[_ui16Parm1];
			}
		}

		/**
		 * Writes PRG RAM ($6000-$7FFF), unless it is disabled ($E000 bit 4).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper105 * pmThis = reinterpret_cast<CMapper105 *>(_pvParm0);
			if ( !(pmThis->m_ui8PgmReg & 0b10000) ) {
				pmThis->m_vPrgRam[_ui16Parm1] = _ui8Val;
			}
		}

		/**
		 * Writes the MMC1 serial port ($8000-$FFFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteSerial( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper105 * pmThis = reinterpret_cast<CMapper105 *>(_pvParm0);
			const uint64_t ui64Cycle = pmThis->m_pcbCpu->GetCycleCount();
			const bool bConsecutive = (ui64Cycle - pmThis->m_ui64LastWriteCycle) <= 1;
			pmThis->m_ui64LastWriteCycle = ui64Cycle;
			if ( _ui8Val & 0x80 ) {
				pmThis->m_ui8Load = 0;
				pmThis->m_ui8LoadCnt = 0;
				pmThis->m_ui8Control |= 0x0C;
				pmThis->UpdateBanks();
				return;
			}
			if ( bConsecutive ) { return; }
			pmThis->m_ui8Load = uint8_t( (pmThis->m_ui8Load >> 1) | ((_ui8Val & 1) << 4) );
			if ( ++pmThis->m_ui8LoadCnt < 5 ) { return; }
			const uint8_t ui8Val = pmThis->m_ui8Load;
			pmThis->m_ui8Load = 0;
			pmThis->m_ui8LoadCnt = 0;
			switch ( (_ui16Parm1 >> 13) & 0b11 ) {
				case 0 : {
					pmThis->m_ui8Control = ui8Val;
					pmThis->UpdateBanks();
					break;
				}
				case 1 : {
					pmThis->WriteChrReg( ui8Val );
					break;
				}
				case 2 : { break; }
				default : {
					pmThis->m_ui8PgmReg = ui8Val;
					pmThis->UpdateBanks();
				}
			}
		}
	};

}	// namespace lsn
