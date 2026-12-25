/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 116 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper116
	 * \brief Mapper 116 implementation.
	 *
	 * Description: Mapper 116 implementation.
	 */
	class CMapper116 : public CMapperBase {
	public :
		CMapper116() {
		}
		virtual ~CMapper116() {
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
			m_ui16SubMapper = m_prRom->riInfo.ui16SubMapper;
			m_ui8Game = 0;
			m_bPowerOn = true;
			PowerOnState();
		}

		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) {
			CMapperBase::ApplyMap( _pbCpuBus, _pbPpuBus );
			m_bPowerOn = true;

			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				switch ( (I >> 13) & 3 ) {
					case 0 : { _pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper116::ReadPrg<0>, this, uint16_t( I & 0x1FFF ) ); break; }
					case 1 : { _pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper116::ReadPrg<1>, this, uint16_t( I & 0x1FFF ) ); break; }
					case 2 : { _pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper116::ReadPrg<2>, this, uint16_t( I & 0x1FFF ) ); break; }
					default : { _pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper116::ReadPrg<3>, this, uint16_t( I & 0x1FFF ) ); break; }
				}
			}
			// PPU.
			for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
				switch ( I >> 10 ) {
					case 0 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper116::ReadChr<0>, this, uint16_t( I & 0x3FF ) ); break; }
					case 1 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper116::ReadChr<1>, this, uint16_t( I & 0x3FF ) ); break; }
					case 2 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper116::ReadChr<2>, this, uint16_t( I & 0x3FF ) ); break; }
					case 3 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper116::ReadChr<3>, this, uint16_t( I & 0x3FF ) ); break; }
					case 4 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper116::ReadChr<4>, this, uint16_t( I & 0x3FF ) ); break; }
					case 5 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper116::ReadChr<5>, this, uint16_t( I & 0x3FF ) ); break; }
					case 6 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper116::ReadChr<6>, this, uint16_t( I & 0x3FF ) ); break; }
					default : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper116::ReadChr<7>, this, uint16_t( I & 0x3FF ) ); break; }
				}
				if ( !m_prRom->vChrRom.size() ) {
					switch ( I >> 10 ) {
						case 0 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper116::WriteChr<0>, this, uint16_t( I & 0x3FF ) ); break; }
						case 1 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper116::WriteChr<1>, this, uint16_t( I & 0x3FF ) ); break; }
						case 2 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper116::WriteChr<2>, this, uint16_t( I & 0x3FF ) ); break; }
						case 3 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper116::WriteChr<3>, this, uint16_t( I & 0x3FF ) ); break; }
						case 4 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper116::WriteChr<4>, this, uint16_t( I & 0x3FF ) ); break; }
						case 5 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper116::WriteChr<5>, this, uint16_t( I & 0x3FF ) ); break; }
						case 6 : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper116::WriteChr<6>, this, uint16_t( I & 0x3FF ) ); break; }
						default : { _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper116::WriteChr<7>, this, uint16_t( I & 0x3FF ) ); break; }
					}
				}
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x4020; I < 0x6000; ++I ) {
				if ( (I & 0xE100) == 0x4100 ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper116::WriteSupervisor, this, uint16_t( I ) );
				}
			}
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper116::WriteRegister, this, uint16_t( I ) );
			}


			// ================
			// MIRRORING
			// ================
			ApplyControllableMirrorMap( _pbPpuBus );

			_pbPpuBus->SetAddressWatcher( &CMapper116::PpuAddressWatcher, this );
			m_ui64A12LowSince = 0;
			m_bA12Prev = false;
			m_ui8Game = 0;
			PowerOnState();
		}

		/**
		 * Called to inform the mapper of a reset.  On submapper 3, each reset (not power-on) selects the next game.
		 */
		virtual void									Reset() override {
			if ( m_bPowerOn ) {
				m_bPowerOn = false;
				return;
			}
			if ( m_ui16SubMapper == 3 ) {
				m_ui8Game = uint8_t( (m_ui8Game + 1) % TotalGames() );
				PowerOnState();
			}
		}


	protected :
		// == Members.
		uint32_t										m_ui32PrgOffsets[4] = {};						/**< The PGM ROM offsets of the 4 8 KiB windows. */
		uint32_t										m_ui32ChrOffsets[8] = {};						/**< The CHR offsets of the 8 1 KiB windows. */
		uint64_t										m_ui64A12LowSince = 0;							/**< The PPU cycle on which A12 last went low. */
		uint16_t										m_ui16SubMapper = 0;							/**< The submapper. */
		uint8_t											m_ui8Mode = 0x01;								/**< The supervisor register ($4100): bit 2 = CHR A18, bits 1-0 = mode (VRC2, MMC3, MMC1, MMC1). */
		uint8_t											m_ui8Game = 0;									/**< The game (submapper 3). */
		uint8_t											m_ui8VrcChr[8] = {};							/**< The VRC2 CHR registers. */
		uint8_t											m_ui8VrcPrg[2] = {};							/**< The VRC2 PRG registers. */
		uint8_t											m_ui8VrcMirror = 0;								/**< The VRC2 mirroring register. */
		uint8_t											m_ui8Mmc3Regs[8] = {};							/**< The MMC3 bank registers (R0-R7). */
		uint8_t											m_ui8Mmc3Select = 0;							/**< The MMC3 bank-select register ($8000). */
		uint8_t											m_ui8Mmc3Mirror = 0;							/**< The MMC3 mirroring register ($A000). */
		uint8_t											m_ui8IrqLatch = 0;								/**< The MMC3 IRQ latch. */
		uint8_t											m_ui8IrqCounter = 0;							/**< The MMC3 IRQ counter. */
		uint8_t											m_ui8Mmc1Regs[4] = {};							/**< The MMC1 registers (control, CHR 0, CHR 1, PRG). */
		uint8_t											m_ui8Mmc1Shift = 0;								/**< The MMC1 shift register. */
		uint8_t											m_ui8Mmc1Count = 0;								/**< The number of bits in the MMC1 shift register. */
		bool											m_bIrqReloadPending = false;					/**< The MMC3 IRQ counter reloads on its next clock. */
		bool											m_bIrqEnabled = false;							/**< MMC3 IRQ's are enabled. */
		bool											m_bA12Prev = false;								/**< The last PPU A12 level. */
		bool											m_bPowerOn = true;								/**< The next Reset() call is part of a power-on rather than a reset. */
		static constexpr uint64_t						LSN_MMC3_A12_LOW_DOTS = 10;						/**< A12 must be low this many PPU dots for a rise to clock the MMC3 counter. */


		// == Functions.
		/**
		 * Sets every register to its power-on value.
		 */
		void											PowerOnState() {
			m_ui8Mode = 0x01;
			for ( size_t I = 0; I < 8; ++I ) {
				m_ui8VrcChr[I] = 0xFF;
			}
			m_ui8VrcPrg[0] = 0;
			m_ui8VrcPrg[1] = 1;
			m_ui8VrcMirror = 0;
			const uint8_t ui8Mmc3[8] = { 0, 2, 4, 5, 6, 7, 0, 1 };
			std::memcpy( m_ui8Mmc3Regs, ui8Mmc3, sizeof( m_ui8Mmc3Regs ) );
			m_ui8Mmc3Select = 0;
			m_ui8Mmc3Mirror = 0;
			m_ui8IrqLatch = m_ui8IrqCounter = 0;
			m_bIrqReloadPending = m_bIrqEnabled = false;
			m_ui8Mmc1Regs[0] = 0x0C;
			m_ui8Mmc1Regs[1] = m_ui8Mmc1Regs[2] = m_ui8Mmc1Regs[3] = 0;
			m_ui8Mmc1Shift = m_ui8Mmc1Count = 0;
			if ( m_pInterruptable ) { m_pInterruptable->ClearIrq( LSN_IS_MAPPER ); }
			UpdateBanks();
		}

		/**
		 * Gets the number of games on a submapper-3 multicart (256 KiB for the first game, then 128 KiB per game).
		 *
		 * \return Returns the number of games.
		 */
		size_t											TotalGames() const {
			const size_t sPrg = m_prRom->vPrgRom.size();
			if ( sPrg <= 256 * 1024 ) { return 1; }
			return 1 + (sPrg - 256 * 1024 + 128 * 1024 - 1) / (128 * 1024);
		}

		/**
		 * Gets the size and offset of the current game's PRG or CHR on a submapper-3 multicart.
		 *
		 * \param _sTotal The total size of the PRG or CHR.
		 * \param _sBase Receives the offset of the game.
		 * \return Returns the size of the game.
		 */
		size_t											GameWindow( size_t _sTotal, size_t &_sBase ) const {
			if ( m_ui16SubMapper != 3 || !m_ui8Game ) {
				_sBase = 0;
				return (m_ui16SubMapper == 3) ? std::min<size_t>( _sTotal, 256 * 1024 ) : _sTotal;
			}
			_sBase = 256 * 1024 + size_t( m_ui8Game - 1 ) * 128 * 1024;
			if ( _sBase >= _sTotal ) {
				_sBase = 0;
				return _sTotal;
			}
			return std::min<size_t>( _sTotal - _sBase, 128 * 1024 );
		}

		/**
		 * Applies the registers of the current mode to the PRG and CHR windows and to the mirroring.
		 */
		void											UpdateBanks() {
			if ( !m_prRom ) { return; }
			int32_t i32Prg[4];
			int32_t i32Chr[8];
			switch ( m_ui8Mode & 0x03 ) {
				case 0 : {
					i32Prg[0] = m_ui8VrcPrg[0] & 0x1F;
					i32Prg[1] = m_ui8VrcPrg[1] & 0x1F;
					i32Prg[2] = -2;
					i32Prg[3] = -1;
					for ( size_t I = 0; I < 8; ++I ) { i32Chr[I] = m_ui8VrcChr[I]; }
					m_mmMirror = (m_ui8VrcMirror & 0x01) ? LSN_MM_HORIZONTAL : LSN_MM_VERTICAL;
					break;
				}
				case 1 : {
					const bool bPrgSwap = (m_ui8Mmc3Select & 0x40) != 0;
					i32Prg[0] = bPrgSwap ? -2 : m_ui8Mmc3Regs[6];
					i32Prg[1] = m_ui8Mmc3Regs[7];
					i32Prg[2] = bPrgSwap ? m_ui8Mmc3Regs[6] : -2;
					i32Prg[3] = -1;
					const size_t sXor = (m_ui8Mmc3Select & 0x80) ? 4 : 0;
					i32Chr[0^sXor] = m_ui8Mmc3Regs[0] & 0xFE;
					i32Chr[1^sXor] = m_ui8Mmc3Regs[0] | 0x01;
					i32Chr[2^sXor] = m_ui8Mmc3Regs[1] & 0xFE;
					i32Chr[3^sXor] = m_ui8Mmc3Regs[1] | 0x01;
					i32Chr[4^sXor] = m_ui8Mmc3Regs[2];
					i32Chr[5^sXor] = m_ui8Mmc3Regs[3];
					i32Chr[6^sXor] = m_ui8Mmc3Regs[4];
					i32Chr[7^sXor] = m_ui8Mmc3Regs[5];
					m_mmMirror = (m_ui8Mmc3Mirror & 0x01) ? LSN_MM_HORIZONTAL : LSN_MM_VERTICAL;
					break;
				}
				default : {
					const int32_t i32Bank = (m_ui16SubMapper == 2) ? ((m_ui8Mmc1Regs[3] & 0x1F) >> 1) : (m_ui8Mmc1Regs[3] & 0x0F);
					int32_t i32Lo16, i32Hi16;
					if ( m_ui8Mmc1Regs[0] & 0x08 ) {
						if ( m_ui8Mmc1Regs[0] & 0x04 ) {
							i32Lo16 = i32Bank;
							i32Hi16 = -1;
						}
						else {
							i32Lo16 = 0;
							i32Hi16 = i32Bank;
						}
					}
					else {
						i32Lo16 = i32Bank & ~1;
						i32Hi16 = i32Bank | 1;
					}
					i32Prg[0] = i32Lo16 < 0 ? -2 : i32Lo16 * 2;
					i32Prg[1] = i32Lo16 < 0 ? -1 : i32Lo16 * 2 + 1;
					i32Prg[2] = i32Hi16 < 0 ? -2 : i32Hi16 * 2;
					i32Prg[3] = i32Hi16 < 0 ? -1 : i32Hi16 * 2 + 1;
					int32_t i32Chr0, i32Chr1;
					if ( m_ui8Mmc1Regs[0] & 0x10 ) {
						i32Chr0 = m_ui8Mmc1Regs[1] & 0x1F;
						i32Chr1 = m_ui8Mmc1Regs[2] & 0x1F;
					}
					else {
						i32Chr0 = m_ui8Mmc1Regs[1] & 0x1E;
						i32Chr1 = i32Chr0 | 1;
					}
					for ( int32_t I = 0; I < 4; ++I ) {
						i32Chr[I] = i32Chr0 * 4 + I;
						i32Chr[I+4] = i32Chr1 * 4 + I;
					}
					switch ( m_ui8Mmc1Regs[0] & 0x03 ) {
						case 0 : { m_mmMirror = LSN_MM_1_SCREEN_A; break; }
						case 1 : { m_mmMirror = LSN_MM_1_SCREEN_B; break; }
						case 2 : { m_mmMirror = LSN_MM_VERTICAL; break; }
						default : { m_mmMirror = LSN_MM_HORIZONTAL; break; }
					}
				}
			}

			size_t sPrgBase;
			const size_t sPrgSize = GameWindow( m_prRom->vPrgRom.size(), sPrgBase );
			const size_t sPrgBanks = std::max<size_t>( sPrgSize / PgmBankSize(), 1 );
			for ( size_t I = 0; I < 4; ++I ) {
				const size_t sBank = (i32Prg[I] < 0) ? (sPrgBanks - size_t( -i32Prg[I] ) % sPrgBanks) % sPrgBanks : size_t( i32Prg[I] ) % sPrgBanks;
				m_ui32PrgOffsets[I] = uint32_t( (sPrgBase + sBank * PgmBankSize()) % std::max<size_t>( m_prRom->vPrgRom.size(), 1 ) );
			}

			size_t sChrBase;
			const size_t sChrSize = GameWindow( m_sChrDataSize, sChrBase );
			const size_t sChrBanks = std::max<size_t>( sChrSize / ChrBankSize(), 1 );
			const size_t sOuter = (m_ui8Mode & 0x04) ? 256 : 0;
			for ( size_t I = 0; I < 8; ++I ) {
				const size_t sBank = (sOuter + size_t( i32Chr[I] )) % sChrBanks;
				m_ui32ChrOffsets[I] = uint32_t( (sChrBase + sBank * ChrBankSize()) % std::max<size_t>( m_sChrDataSize, 1 ) );
			}
		}

		/**
		 * Reads PGM ROM through one of the 8 KiB windows.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _uWindow The window.
		 */
		template <unsigned _uWindow>
		static void LSN_FASTCALL						ReadPrg( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper116 * pmThis = reinterpret_cast<CMapper116 *>(_pvParm0);
			_ui8Ret = pmThis->m_prRom->vPrgRom.data()[pmThis->m_ui32PrgOffsets[_uWindow]+_ui16Parm1];
		}

		/**
		 * Reads CHR through one of the 1 KiB windows.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _uWindow The window.
		 */
		template <unsigned _uWindow>
		static void LSN_FASTCALL						ReadChr( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper116 * pmThis = reinterpret_cast<CMapper116 *>(_pvParm0);
			_ui8Ret = pmThis->m_pui8ChrData[pmThis->m_ui32ChrOffsets[_uWindow]+_ui16Parm1];
		}

		/**
		 * Writes CHR RAM through one of the 1 KiB windows.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 * \tparam _uWindow The window.
		 */
		template <unsigned _uWindow>
		static void LSN_FASTCALL						WriteChr( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper116 * pmThis = reinterpret_cast<CMapper116 *>(_pvParm0);
			pmThis->m_pui8ChrData[pmThis->m_ui32ChrOffsets[_uWindow]+_ui16Parm1] = _ui8Val;
		}

		/**
		 * Writes the supervisor register ((address & $E100) == $4100).  Except on submapper 1, switching to MMC1 mode resets the MMC1 shift
		 *	register as a write with bit 7 set does.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteSupervisor( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper116 * pmThis = reinterpret_cast<CMapper116 *>(_pvParm0);
			const bool bWasMmc1 = (pmThis->m_ui8Mode & 0x02) != 0;
			pmThis->m_ui8Mode = _ui8Val;
			if ( (_ui8Val & 0x02) && !bWasMmc1 && pmThis->m_ui16SubMapper != 1 ) {
				pmThis->m_ui8Mmc1Regs[0] |= 0x0C;
				pmThis->m_ui8Mmc1Shift = pmThis->m_ui8Mmc1Count = 0;
			}
			pmThis->UpdateBanks();
		}

		/**
		 * Writes the registers of the current mode ($8000-$FFFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteRegister( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper116 * pmThis = reinterpret_cast<CMapper116 *>(_pvParm0);
			switch ( pmThis->m_ui8Mode & 0x03 ) {
				case 0 : {
					pmThis->WriteVrc2( _ui16Parm1, _ui8Val );
					break;
				}
				case 1 : {
					pmThis->WriteMmc3( _ui16Parm1, _ui8Val );
					break;
				}
				default : {
					pmThis->WriteMmc1( _ui16Parm1, _ui8Val );
				}
			}
		}

		/**
		 * Handles a VRC2 (A0/A1, as on the VRC2b) register write.  CHR registers respond at $B000-$E003; PRG and mirroring registers respond
		 *	throughout $8xxx, $Axxx, and $9xxx.
		 *
		 * \param _ui16Addr The address.
		 * \param _ui8Val The value written.
		 */
		void											WriteVrc2( uint16_t _ui16Addr, uint8_t _ui8Val ) {
			if ( _ui16Addr >= 0xB000 && _ui16Addr <= 0xE003 ) {
				const size_t sReg = size_t( ((((_ui16Addr & 0x2) | (_ui16Addr >> 10)) >> 1) + 2) & 7 );
				if ( _ui16Addr & 0x1 ) {
					m_ui8VrcChr[sReg] = uint8_t( (m_ui8VrcChr[sReg] & 0x0F) | ((_ui8Val & 0x0F) << 4) );
				}
				else {
					m_ui8VrcChr[sReg] = uint8_t( (m_ui8VrcChr[sReg] & 0xF0) | (_ui8Val & 0x0F) );
				}
			}
			else {
				switch ( _ui16Addr & 0xF000 ) {
					case 0x8000 : {
						m_ui8VrcPrg[0] = _ui8Val;
						break;
					}
					case 0x9000 : {
						m_ui8VrcMirror = _ui8Val;
						break;
					}
					case 0xA000 : {
						m_ui8VrcPrg[1] = _ui8Val;
						break;
					}
					default : { return; }
				}
			}
			UpdateBanks();
		}

		/**
		 * Handles an MMC3 register write.
		 *
		 * \param _ui16Addr The address.
		 * \param _ui8Val The value written.
		 */
		void											WriteMmc3( uint16_t _ui16Addr, uint8_t _ui8Val ) {
			switch ( _ui16Addr & 0xE001 ) {
				case 0x8000 : {
					m_ui8Mmc3Select = _ui8Val;
					break;
				}
				case 0x8001 : {
					m_ui8Mmc3Regs[m_ui8Mmc3Select&7] = _ui8Val;
					break;
				}
				case 0xA000 : {
					m_ui8Mmc3Mirror = _ui8Val;
					break;
				}
				case 0xC000 : {
					// IRQ.
					m_ui8IrqLatch = _ui8Val;
					return;
				}
				case 0xC001 : {
					m_ui8IrqCounter = 0;
					m_bIrqReloadPending = true;
					return;
				}
				case 0xE000 : {
					m_bIrqEnabled = false;
					m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
					return;
				}
				case 0xE001 : {
					m_bIrqEnabled = true;
					return;
				}
				default : { return; }
			}
			UpdateBanks();
		}

		/**
		 * Handles an MMC1 serial register write.
		 *
		 * \param _ui16Addr The address.
		 * \param _ui8Val The value written.
		 */
		void											WriteMmc1( uint16_t _ui16Addr, uint8_t _ui8Val ) {
			if ( _ui8Val & 0x80 ) {
				m_ui8Mmc1Regs[0] |= 0x0C;
				m_ui8Mmc1Shift = m_ui8Mmc1Count = 0;
				UpdateBanks();
				return;
			}
			m_ui8Mmc1Shift |= uint8_t( (_ui8Val & 0x01) << m_ui8Mmc1Count );
			if ( ++m_ui8Mmc1Count == 5 ) {
				m_ui8Mmc1Regs[(_ui16Addr>>13)&3] = m_ui8Mmc1Shift;
				m_ui8Mmc1Shift = m_ui8Mmc1Count = 0;
				UpdateBanks();
			}
		}

		/**
		 * Watches the PPU address bus (see CBus::SetAddressWatcher()).
		 *
		 * \param _pvParm0 The mapper.
		 * \param _ui16Addr The address on the PPU bus.
		 */
		static void LSN_FASTCALL						PpuAddressWatcher( void * _pvParm0, uint16_t _ui16Addr ) {
			reinterpret_cast<CMapper116 *>(_pvParm0)->OnPpuA12( _ui16Addr );
		}

		/**
		 * Clocks the MMC3 IRQ counter (in MMC3 mode only) when PPU A12 rises after having been low for at least LSN_MMC3_A12_LOW_DOTS dots.
		 *
		 * \param _ui16PpuAddr The address on the PPU bus.
		 */
		inline void										OnPpuA12( uint16_t _ui16PpuAddr ) {
			const bool bA12 = (_ui16PpuAddr & 0x1000) != 0;
			if ( bA12 != m_bA12Prev ) {
				const uint64_t ui64Now = m_ppbPpu ? m_ppbPpu->GetCycleCount() : 0;
				if ( !bA12 ) {
					m_ui64A12LowSince = ui64Now;
				}
				else if ( (ui64Now - m_ui64A12LowSince) >= LSN_MMC3_A12_LOW_DOTS || !m_ppbPpu ) {
					if ( (m_ui8Mode & 0x03) == 1 ) {
						ClockIrqCounter();
					}
				}
				m_bA12Prev = bA12;
			}
		}

		/**
		 * Clocks the MMC3 IRQ counter: it reloads from the latch when 0 or after a $C001 write, otherwise decrements, and raises an IRQ
		 *	when it is 0 with IRQ's enabled.
		 */
		inline void										ClockIrqCounter() {
			if ( m_bIrqReloadPending || m_ui8IrqCounter == 0 ) {
				m_ui8IrqCounter = m_ui8IrqLatch;
				m_bIrqReloadPending = false;
			}
			else {
				--m_ui8IrqCounter;
			}
			if ( m_bIrqEnabled && m_ui8IrqCounter == 0 ) {
				m_pInterruptable->Irq( LSN_IS_MAPPER );
			}
		}
	};

}	// namespace lsn
