/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 176 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004.h"

namespace lsn {

	/**
	 * Class CMapper176
	 * \brief Mapper 176 implementation.
	 *
	 * Description: Mapper 176 implementation.
	 */
	class CMapper176 : public CMapper004 {
	public :
		CMapper176() {}
		virtual ~CMapper176() {
			SaveWram();
		}


		// == Functions.
		/**
		 * Initializes the mapper with the ROM data.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 * \param _ppbPpuBase A pointer to the PPU.
		 * \param _piInter A pointer to the interruptable device.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) override {
			CMapper004::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			m_ui16Sub = _rRom.riInfo.ui16SubMapper;
			static const uint8_t ui8PowerOn[12] = { 0x00, 0x02, 0x04, 0x05, 0x06, 0x07, 0x00, 0x01, 0xFE, 0xFF, 0xFF, 0xFF };
			std::memcpy( m_ui8Regs, ui8PowerOn, sizeof( m_ui8Regs ) );
			ResetOuter();
			size_t sChrRam = size_t( std::max( _rRom.i32ChrRamSize, 0 ) ) + size_t( std::max( _rRom.i32SaveChrRamSize, 0 ) );
			m_vChrRam.assign( std::max<size_t>( sChrRam, 8 * 1024 ), 0 );
			m_bSubclassBattery = m_ui16Sub == 2;
			if ( m_bSubclassBattery ) {
				std::memset( m_ui8Wram, 0, sizeof( m_ui8Wram ) );
				LoadBatteryRam( m_ui8Wram, sizeof( m_ui8Wram ) );
			}
		}

		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) override {
			CMapper004::ApplyMap( _pbCpuBus, _pbPpuBus );

			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				switch ( (I >> 13) & 0x03 ) {
					case 0 : { _pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper176::Read_PGM<0>, this, uint16_t( I & 0x1FFF ) ); break; }
					case 1 : { _pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper176::Read_PGM<1>, this, uint16_t( I & 0x1FFF ) ); break; }
					case 2 : { _pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper176::Read_PGM<2>, this, uint16_t( I & 0x1FFF ) ); break; }
					case 3 : { _pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper176::Read_PGM<3>, this, uint16_t( I & 0x1FFF ) ); break; }
				}
			}
			// PPU.
			for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper176::Read_CHR, this, uint16_t( I ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper176::Write_CHR, this, uint16_t( I ) );
			}
			// RAM.
			if ( m_ui16Sub == 2 ) {
				for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper176::ReadWram, this, uint16_t( I - 0x6000 ) );
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper176::WriteWram, this, uint16_t( I - 0x6000 ) );
				}
			}


			// ================
			// BANK-SELECT
			// ================
			// Outer-bank registers.
			for ( uint32_t I = 0x5000; I < 0x6000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper176::WriteOuter, this, uint16_t( I ) );
			}
			if ( m_ui16Sub == 5 ) {
				for ( uint32_t I = 0x4800; I < 0x5000; ++I ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper176::Write4800, this, 0 );
				}
			}
			// MMC3 registers.
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper176::WriteMmc3, this, uint16_t( I & 0xE001 ) );
			}
		}

		/**
		 * Called to inform the mapper of a reset.
		 **/
		virtual void									Reset() override {
			SaveWram();
			CMapper004::Reset();
			ResetOuter();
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
		/** The CHR RAM (at least 8 kilobytes). */
		std::vector<uint8_t>							m_vChrRam;
		/** The 32 kilobytes of WRAM used by submapper 2. */
		uint8_t											m_ui8Wram[32*1024];
		/** The raw MMC3 bank registers R0-R11. */
		uint8_t											m_ui8Regs[12];
		/** The outer-bank registers $5xx0-$5xx7. */
		uint8_t											m_ui8Outer[8];
		/** The $4800 register (submapper 5). */
		uint8_t											m_ui8Reg4800 = 0;
		/** The UNROM/CNROM latch ($8000-$FFFF). */
		uint8_t											m_ui8Latch = 0;
		/** The last value written to $A001. */
		uint8_t											m_ui8A001 = 0;
		/** The NES 2.0 submapper. */
		uint16_t										m_ui16Sub = 0;


		// == Functions.
		/**
		 * Returns the outer-bank registers, the latch, and the RAM configuration to their power-on state.
		 */
		void											ResetOuter() {
			std::memset( m_ui8Outer, 0, sizeof( m_ui8Outer ) );
			m_ui8Reg4800 = 0;
			m_ui8Latch = 0;
			m_ui8A001 = 0;
		}

		/**
		 * Saves the submapper-2 WRAM to the battery file.
		 */
		void											SaveWram() {
			if ( m_bSubclassBattery ) {
				SaveBatteryRam( m_ui8Wram, sizeof( m_ui8Wram ) );
			}
		}

		/**
		 * Determines whether Extended MMC3 mode (R8-R11) is enabled.
		 *
		 * \return Returns true if Extended MMC3 mode is enabled.
		 */
		inline bool										Extended() const {
			return (m_ui16Sub == 1 || m_ui16Sub == 2) && (m_ui8Outer[3] & 0x02);
		}

		/**
		 * Determines whether the submapper-2 RAM configuration register ($A001 bit 5) is enabled.
		 *
		 * \return Returns true if the RAM configuration register is enabled.
		 */
		inline bool										RamConfig() const {
			return m_ui16Sub == 2 && (m_ui8A001 & 0x20);
		}

		/**
		 * Gets PGM A14 and up from the outer-bank registers, in 16-kilobyte units.
		 *
		 * \return Returns the PGM base.
		 */
		inline uint32_t									PgmBase() const {
			uint32_t ui32Base;
			if ( m_ui16Sub == 5 ) {
				ui32Base = uint32_t( m_ui8Outer[1] & 0x1F ) | (uint32_t( m_ui8Reg4800 & 0x3F ) << 5);
			}
			else {
				ui32Base = m_ui8Outer[1] & 0x7F;
			}
			switch ( m_ui16Sub ) {
				case 2 : {
					uint32_t ui32High = ((m_ui8Outer[0] >> 3) & 0x01) | (((m_ui8Outer[0] >> 7) & 0x01) << 1) |
						(((m_ui8Outer[2] >> 6) & 0x03) << 2) | (((m_ui8Outer[2] >> 5) & 0x01) << 4);
					ui32Base |= ui32High << 7;
					break;
				}
				case 3 : {
					ui32Base |= uint32_t( m_ui8Outer[5] & 0x0F ) << 7;
					break;
				}
				case 4 : {
					ui32Base |= uint32_t( (m_ui8Outer[2] >> 7) & 0x01 ) << 7;
					break;
				}
				default : {}
			}
			return ui32Base;
		}

		/**
		 * Gets CHR A13 and up from the outer-bank registers, in 8-kilobyte units.
		 *
		 * \return Returns the CHR base.
		 */
		inline uint32_t									ChrBase() const {
			switch ( m_ui16Sub ) {
				case 2 : { return m_ui8Outer[2] & 0x1F; }
				case 3 : { return uint32_t( m_ui8Outer[2] ) | (uint32_t( m_ui8Outer[6] & 0x0F ) << 8); }
				case 4 : { return m_ui8Outer[2] & 0x7F; }
				default : { return m_ui8Outer[2]; }
			}
		}

		/**
		 * Gets the 8-kilobyte PGM bank mapped to a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the 8-kilobyte PGM bank.
		 */
		inline uint32_t									PgmBank( unsigned _uWindow ) const {
			const uint32_t ui32Base = PgmBase();
			switch ( m_ui8Outer[0] & 0x07 ) {
				case 3 : {
					return (ui32Base << 1) | (_uWindow & 1);
				}
				case 4 : {
					return ((ui32Base & ~uint32_t( 1 )) << 1) | _uWindow;
				}
				case 5 : {
					uint32_t ui32Inner = _uWindow < 2 ? uint32_t( m_ui8Latch & 0x07 ) : 0x07;
					return (((ui32Base & ~uint32_t( 7 )) | ui32Inner) << 1) | (_uWindow & 1);
				}
				default : {}
			}
			const bool bInv = (m_ui8Reg0 & 0x40) != 0;
			const bool bExt = Extended();
			uint32_t ui32Mmc3;
			switch ( _uWindow ) {
				case 0 : { ui32Mmc3 = bInv ? (bExt ? m_ui8Regs[8] : 0xFE) : m_ui8Regs[6]; break; }
				case 1 : { ui32Mmc3 = m_ui8Regs[7]; break; }
				case 2 : { ui32Mmc3 = bInv ? m_ui8Regs[6] : (bExt ? m_ui8Regs[8] : 0xFE); break; }
				default : { ui32Mmc3 = bExt ? m_ui8Regs[9] : 0xFF; }
			}
			uint32_t ui32Inner;
			switch ( m_ui8Outer[0] & 0x07 ) {
				case 1 : { ui32Inner = 0x1F; break; }
				case 2 : { ui32Inner = 0x0F; break; }
				default : { ui32Inner = (m_ui16Sub == 1 || m_ui16Sub == 3) ? 0xFF : 0x3F; }
			}
			return (ui32Mmc3 & ui32Inner) | ((ui32Base << 1) & ~ui32Inner);
		}

		/**
		 * Translates a PPU pattern-table address to a CHR address.
		 *
		 * \param _ui16Addr The PPU address ($0000-$1FFF).
		 * \return Returns the CHR address (ROM or RAM, see UsesChrRam()).
		 */
		inline uint32_t									ChrAddr( uint16_t _ui16Addr ) const {
			const uint32_t ui32Base = ChrBase();
			if ( m_ui8Outer[0] & 0x40 ) {
				uint32_t ui32Bank = ui32Base;
				if ( m_ui16Sub == 1 && !(m_ui8Outer[0] & 0x20) ) {
					uint32_t ui32Mask = (m_ui8Outer[0] & 0x10) ? 0x01 : 0x03;
					ui32Bank = (ui32Base & ~ui32Mask) | (m_ui8Latch & ui32Mask);
				}
				return ui32Bank * 0x2000 + (_ui16Addr & 0x1FFF);
			}
			unsigned uSlot = (_ui16Addr >> 10) ^ ((m_ui8Reg0 & 0x80) ? 4 : 0);
			uint32_t ui32Mmc3;
			if ( Extended() ) {
				static const uint8_t ui8Map[4] = { 0, 10, 1, 11 };
				ui32Mmc3 = uSlot < 4 ? m_ui8Regs[ui8Map[uSlot]] : m_ui8Regs[uSlot - 2];
			}
			else if ( uSlot < 4 ) {
				ui32Mmc3 = (m_ui8Regs[uSlot >> 1] & 0xFE) | (uSlot & 1);
			}
			else {
				ui32Mmc3 = m_ui8Regs[uSlot - 2];
			}
			const uint32_t ui32Inner = (m_ui8Outer[0] & 0x10) ? 0x7F : 0xFF;
			uint32_t ui32Bank = (ui32Mmc3 & ui32Inner) | ((ui32Base << 3) & ~ui32Inner);
			return ui32Bank * 0x400 + (_ui16Addr & 0x3FF);
		}

		/**
		 * Determines whether a CHR address is in CHR RAM.
		 *
		 * \param _ui32Chr The CHR address from ChrAddr().
		 * \return Returns true if the address is in CHR RAM.
		 */
		inline bool										UsesChrRam( uint32_t _ui32Chr ) const {
			if ( !m_prRom->vChrRom.size() ) { return true; }
			if ( m_ui16Sub == 2 ) { return RamConfig() && (m_ui8A001 & 0x04) && _ui32Chr < 0x2000; }
			if ( m_ui16Sub == 0 || (m_ui16Sub == 1 && !(m_ui8Outer[0] & 0x40)) ) { return (m_ui8Outer[0] & 0x20) != 0; }
			return false;
		}

		/**
		 * Reads PGM ROM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _uWindow The CPU window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 */
		template <unsigned _uWindow>
		static void LSN_FASTCALL						Read_PGM( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper176 * pmThis = reinterpret_cast<CMapper176 *>(_pvParm0);
			const size_t sSize = pmThis->m_prRom->vPrgRom.size();
			_ui8Ret = pmThis->m_prRom->vPrgRom[(size_t( pmThis->PgmBank( _uWindow ) ) * 0x2000 + _ui16Parm1) % sSize];
		}

		/**
		 * Reads a pattern table.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read_CHR( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper176 * pmThis = reinterpret_cast<CMapper176 *>(_pvParm0);
			uint32_t ui32Chr = pmThis->ChrAddr( _ui16Parm1 );
			if ( pmThis->UsesChrRam( ui32Chr ) ) {
				_ui8Ret = pmThis->m_vChrRam[ui32Chr % pmThis->m_vChrRam.size()];
			}
			else {
				_ui8Ret = pmThis->m_prRom->vChrRom[ui32Chr % pmThis->m_prRom->vChrRom.size()];
			}
		}

		/**
		 * Writes a pattern table (CHR RAM only).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write_CHR( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper176 * pmThis = reinterpret_cast<CMapper176 *>(_pvParm0);
			uint32_t ui32Chr = pmThis->ChrAddr( _ui16Parm1 );
			if ( pmThis->UsesChrRam( ui32Chr ) ) {
				pmThis->m_vChrRam[ui32Chr % pmThis->m_vChrRam.size()] = _ui8Val;
			}
		}

		/**
		 * Reads submapper-2 WRAM.  With the RAM configuration register enabled, $A001 bits 1-0 select one of four 8-kilobyte banks and bit 7
		 *	enables it; otherwise the first 8 kilobytes behave as MMC3 PGM RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper176 * pmThis = reinterpret_cast<CMapper176 *>(_pvParm0);
			if ( pmThis->m_ui8A001 & 0x80 ) {
				size_t sBank = pmThis->RamConfig() ? (pmThis->m_ui8A001 & 0x03) : 0;
				_ui8Ret = pmThis->m_ui8Wram[sBank * 0x2000 + _ui16Parm1];
			}
		}

		/**
		 * Writes submapper-2 WRAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper176 * pmThis = reinterpret_cast<CMapper176 *>(_pvParm0);
			if ( !(pmThis->m_ui8A001 & 0x80) ) { return; }
			if ( pmThis->RamConfig() ) {
				pmThis->m_ui8Wram[(pmThis->m_ui8A001 & 0x03) * 0x2000 + _ui16Parm1] = _ui8Val;
			}
			else if ( !(pmThis->m_ui8A001 & 0x40) ) {
				pmThis->m_ui8Wram[_ui16Parm1] = _ui8Val;
			}
		}

		/**
		 * Writes an outer-bank register ($5xx0-$5xx3, or $5xx0-$5xx7 on submapper 3).  The solder pad is taken to be 0, so A4 must be set.
		 *	On submapper 2 the registers are disabled while the RAM configuration register is enabled with $A001 bit 6 clear.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteOuter( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper176 * pmThis = reinterpret_cast<CMapper176 *>(_pvParm0);
			if ( !(_ui16Parm1 & 0x0010) ) { return; }
			if ( pmThis->RamConfig() && !(pmThis->m_ui8A001 & 0x40) ) { return; }
			pmThis->m_ui8Outer[_ui16Parm1 & ((pmThis->m_ui16Sub == 3) ? 0x07 : 0x03)] = _ui8Val;
		}

		/**
		 * Writes the submapper-5 PGM base register ($4800-$4FFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write4800( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper176 * pmThis = reinterpret_cast<CMapper176 *>(_pvParm0);
			pmThis->m_ui8Reg4800 = _ui8Val;
		}

		/**
		 * Writes an MMC3 register ($8000-$FFFF, decoded by A15-A13 and A0).  Every write also loads the UNROM/CNROM latch.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteMmc3( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper176 * pmThis = reinterpret_cast<CMapper176 *>(_pvParm0);
			CMapper004 * pmMmc3 = static_cast<CMapper004 *>(pmThis);
			pmThis->m_ui8Latch = _ui8Val;
			switch ( _ui16Parm1 ) {
				case 0x8000 : {
					CMapper004::SelectBank8000_9FFE( pmMmc3, _ui16Parm1, _pui8Data, _ui8Val );
					break;
				}
				case 0x8001 : {
					uint8_t ui8Idx = pmThis->Extended() ? (pmThis->m_ui8Reg0 & 0x0F) : (pmThis->m_ui8Reg0 & 0x07);
					if ( ui8Idx < 12 ) {
						pmThis->m_ui8Regs[ui8Idx] = _ui8Val;
					}
					break;
				}
				case 0xA000 : {
					CMapper004::SelectBankA000_BFFE( pmMmc3, _ui16Parm1, _pui8Data, _ui8Val );
					if ( pmThis->RamConfig() && (_ui8Val & 0x02) ) {
						pmThis->m_mmMirror = (_ui8Val & 0x01) ? LSN_MM_1_SCREEN_B : LSN_MM_1_SCREEN_A;
					}
					break;
				}
				case 0xA001 : {
					CMapper004::SelectBankA001_BFFF( pmMmc3, _ui16Parm1, _pui8Data, _ui8Val );
					pmThis->m_ui8A001 = _ui8Val;
					break;
				}
				case 0xC000 : {
					CMapper004::Write_C000_DFFE( pmMmc3, _ui16Parm1, _pui8Data, _ui8Val );
					break;
				}
				case 0xC001 : {
					CMapper004::Write_C001_DFFF( pmMmc3, _ui16Parm1, _pui8Data, _ui8Val );
					break;
				}
				case 0xE000 : {
					CMapper004::Write_E000_FFFE( pmMmc3, _ui16Parm1, _pui8Data, _ui8Val );
					break;
				}
				default : {
					CMapper004::Write_E001_FFFF( pmMmc3, _ui16Parm1, _pui8Data, _ui8Val );
				}
			}
		}
	};

}	// namespace lsn
