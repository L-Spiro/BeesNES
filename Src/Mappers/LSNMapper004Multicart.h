/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: A base class for MMC3 multicarts, which translate the MMC3's PGM and CHR banks through outer-bank registers.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004.h"

namespace lsn {

	/**
	 * Class CMapper004Multicart
	 * \brief A base class for MMC3 multicarts.
	 *
	 * Description: A base class for MMC3 multicarts, which translate the MMC3's PGM and CHR banks through outer-bank registers.  Subclasses
	 *	override PgmBank() and ChrBank() and call UpdateBanks() whenever an outer-bank register changes.  The translated offsets are cached,
	 *	so reads cost the same as on a plain MMC3.
	 */
	class CMapper004Multicart : public CMapper004 {
	public :
		CMapper004Multicart() {}
		virtual ~CMapper004Multicart() {}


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
			static const uint8_t ui8PowerOn[8] = { 0x00, 0x02, 0x04, 0x05, 0x06, 0x07, 0x00, 0x01 };
			std::memcpy( m_ui8Mmc3Regs, ui8PowerOn, sizeof( m_ui8Mmc3Regs ) );
			size_t sChrRam = size_t( std::max( _rRom.i32ChrRamSize, 0 ) ) + size_t( std::max( _rRom.i32SaveChrRamSize, 0 ) );
			m_vChrRam.assign( std::max<size_t>( sChrRam, 8 * 1024 ), 0 );
			m_bPgmReadsConstant = false;
			m_ui8PgmConstant = 0;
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
					case 0 : { _pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper004Multicart::Read_PGM<0>, this, uint16_t( I & 0x1FFF ) ); break; }
					case 1 : { _pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper004Multicart::Read_PGM<1>, this, uint16_t( I & 0x1FFF ) ); break; }
					case 2 : { _pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper004Multicart::Read_PGM<2>, this, uint16_t( I & 0x1FFF ) ); break; }
					case 3 : { _pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper004Multicart::Read_PGM<3>, this, uint16_t( I & 0x1FFF ) ); break; }
				}
			}
			// PPU.
			for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
				switch ( I >> 10 ) {
					case 0 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper004Multicart::Read_CHR<0>, this, uint16_t( I & 0x3FF ) ); _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<0>, this, uint16_t( I & 0x3FF ) ); break; }
					case 1 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper004Multicart::Read_CHR<1>, this, uint16_t( I & 0x3FF ) ); _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<1>, this, uint16_t( I & 0x3FF ) ); break; }
					case 2 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper004Multicart::Read_CHR<2>, this, uint16_t( I & 0x3FF ) ); _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<2>, this, uint16_t( I & 0x3FF ) ); break; }
					case 3 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper004Multicart::Read_CHR<3>, this, uint16_t( I & 0x3FF ) ); _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<3>, this, uint16_t( I & 0x3FF ) ); break; }
					case 4 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper004Multicart::Read_CHR<4>, this, uint16_t( I & 0x3FF ) ); _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<4>, this, uint16_t( I & 0x3FF ) ); break; }
					case 5 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper004Multicart::Read_CHR<5>, this, uint16_t( I & 0x3FF ) ); _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<5>, this, uint16_t( I & 0x3FF ) ); break; }
					case 6 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper004Multicart::Read_CHR<6>, this, uint16_t( I & 0x3FF ) ); _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<6>, this, uint16_t( I & 0x3FF ) ); break; }
					case 7 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper004Multicart::Read_CHR<7>, this, uint16_t( I & 0x3FF ) ); _pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper004Multicart::Write_CHR<7>, this, uint16_t( I & 0x3FF ) ); break; }
				}
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x8000; I < 0xA000; ++I ) {
				if ( (I & 1) == 0 ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper004Multicart::SelectBank8000_9FFE_Multi, this, 0 );
				}
				else {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper004Multicart::SelectBank8001_9FFF_Multi, this, 0 );
				}
			}
			UpdateBanks();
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
		/** The byte offsets into PGM ROM of the four 8-kilobyte CPU windows. */
		size_t											m_sPgmOffsets[4] = {};
		/** The byte offsets into CHR ROM or RAM of the eight 1-kilobyte PPU windows. */
		size_t											m_sChrOffsets[8] = {};
		/** Whether each PPU window is mapped to CHR RAM. */
		bool											m_bChrRamWindow[8] = {};
		/** The raw MMC3 bank registers R0-R7. */
		uint8_t											m_ui8Mmc3Regs[8];
		/** When true, $8000-$FFFF reads return m_ui8PgmConstant (used to read solder pads). */
		bool											m_bPgmReadsConstant = false;
		/** The value $8000-$FFFF reads return while m_bPgmReadsConstant is set. */
		uint8_t											m_ui8PgmConstant = 0;


		// == Functions.
		/**
		 * Gets the MMC3's raw 8-kilobyte PGM bank for a CPU window, including the fixed banks ($FE and $FF).
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the MMC3's PGM bank.
		 */
		inline uint32_t									Mmc3PgmBank( unsigned _uWindow ) const {
			const bool bInv = (m_ui8Reg0 & 0x40) != 0;
			switch ( _uWindow ) {
				case 0 : { return bInv ? 0xFE : m_ui8Mmc3Regs[6]; }
				case 1 : { return m_ui8Mmc3Regs[7]; }
				case 2 : { return bInv ? m_ui8Mmc3Regs[6] : 0xFE; }
				default : { return 0xFF; }
			}
		}

		/**
		 * Gets the MMC3's raw 1-kilobyte CHR bank for a PPU window.
		 *
		 * \param _uSlot The PPU window (0-7, $0000-$1C00).
		 * \return Returns the MMC3's CHR bank.
		 */
		inline uint32_t									Mmc3ChrBank( unsigned _uSlot ) const {
			unsigned uSlot = _uSlot ^ ((m_ui8Reg0 & 0x80) ? 4 : 0);
			if ( uSlot < 4 ) {
				return (m_ui8Mmc3Regs[uSlot >> 1] & 0xFE) | (uSlot & 1);
			}
			return m_ui8Mmc3Regs[uSlot - 2];
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.  The default is the MMC3's bank.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const {
			return Mmc3PgmBank( _uWindow );
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.  The default is the MMC3's bank.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const {
			return Mmc3ChrBank( _uSlot );
		}

		/**
		 * Determines whether a PPU window is mapped to CHR RAM.  The default is CHR RAM only when there is no CHR ROM.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns true if the window is CHR RAM.
		 */
		virtual bool									ChrIsRam( unsigned /*_uSlot*/ ) const {
			return m_prRom->vChrRom.size() == 0;
		}

		/**
		 * Writes an MMC3 register by its index (0-7 = $8000, $8001, $A000, $A001, $C000, $C001, $E000, $E001).  Used by boards that
		 *	scramble the MMC3's addresses or data.
		 *
		 * \param _uReg The MMC3 register index.
		 * \param _ui8Val The value to write.
		 */
		void											Mmc3Write( unsigned _uReg, uint8_t _ui8Val ) {
			switch ( _uReg & 0x07 ) {
				case 0 : { SelectBank8000_9FFE_Multi( this, 0, nullptr, _ui8Val ); break; }
				case 1 : { SelectBank8001_9FFF_Multi( this, 0, nullptr, _ui8Val ); break; }
				case 2 : {
					if ( m_prRom->riInfo.mmMirroring != LSN_MM_4_SCREENS ) {
						CMapper004::SelectBankA000_BFFE( static_cast<CMapper004 *>(this), 0, nullptr, _ui8Val );
					}
					break;
				}
				case 3 : { CMapper004::SelectBankA001_BFFF( static_cast<CMapper004 *>(this), 0, nullptr, _ui8Val ); break; }
				case 4 : { CMapper004::Write_C000_DFFE( static_cast<CMapper004 *>(this), 0, nullptr, _ui8Val ); break; }
				case 5 : { CMapper004::Write_C001_DFFF( static_cast<CMapper004 *>(this), 0, nullptr, _ui8Val ); break; }
				case 6 : { CMapper004::Write_E000_FFFE( static_cast<CMapper004 *>(this), 0, nullptr, _ui8Val ); break; }
				case 7 : { CMapper004::Write_E001_FFFF( static_cast<CMapper004 *>(this), 0, nullptr, _ui8Val ); break; }
			}
		}

		/**
		 * Recomputes the cached PGM and CHR offsets.  Call after any register that affects banking changes.
		 */
		void											UpdateBanks() {
			const size_t sPgmBanks = std::max<size_t>( m_prRom->vPrgRom.size() / 0x2000, 1 );
			for ( unsigned I = 0; I < 4; ++I ) {
				m_sPgmOffsets[I] = (size_t( PgmBank( I ) ) % sPgmBanks) * 0x2000;
			}
			const size_t sChrRomBanks = std::max<size_t>( m_prRom->vChrRom.size() / 0x400, 1 );
			const size_t sChrRamBanks = std::max<size_t>( m_vChrRam.size() / 0x400, 1 );
			for ( unsigned I = 0; I < 8; ++I ) {
				m_bChrRamWindow[I] = ChrIsRam( I );
				m_sChrOffsets[I] = (size_t( ChrBank( I ) ) % (m_bChrRamWindow[I] ? sChrRamBanks : sChrRomBanks)) * 0x400;
			}
		}

		/**
		 * Determines whether MMC3 PGM RAM is enabled and writable ($A001 = %10xx xxxx), the write condition of most outer-bank registers.
		 *
		 * \return Returns true if PGM RAM is enabled and not write-protected.
		 */
		inline bool										Mmc3WramWritable() const {
			return (m_ui8Reg1 & 0xC0) == 0x80;
		}

		/**
		 * Reads PGM ROM through the cached window offset.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _uWindow The CPU window (0-3).
		 */
		template <unsigned _uWindow>
		static void LSN_FASTCALL						Read_PGM( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper004Multicart * pmThis = reinterpret_cast<CMapper004Multicart *>(_pvParm0);
			if LSN_UNLIKELY( pmThis->m_bPgmReadsConstant ) {
				_ui8Ret = pmThis->m_ui8PgmConstant;
				return;
			}
			_ui8Ret = pmThis->m_prRom->vPrgRom[(pmThis->m_sPgmOffsets[_uWindow] + _ui16Parm1) % pmThis->m_prRom->vPrgRom.size()];
		}

		/**
		 * Reads CHR ROM or RAM through the cached window offset.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _uSlot The PPU window (0-7).
		 */
		template <unsigned _uSlot>
		static void LSN_FASTCALL						Read_CHR( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper004Multicart * pmThis = reinterpret_cast<CMapper004Multicart *>(_pvParm0);
			if ( pmThis->m_bChrRamWindow[_uSlot] ) {
				_ui8Ret = pmThis->m_vChrRam[pmThis->m_sChrOffsets[_uSlot] + _ui16Parm1];
			}
			else {
				_ui8Ret = pmThis->m_prRom->vChrRom[(pmThis->m_sChrOffsets[_uSlot] + _ui16Parm1) % pmThis->m_prRom->vChrRom.size()];
			}
		}

		/**
		 * Writes CHR RAM (writes to CHR ROM are ignored).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 * \tparam _uSlot The PPU window (0-7).
		 */
		template <unsigned _uSlot>
		static void LSN_FASTCALL						Write_CHR( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper004Multicart * pmThis = reinterpret_cast<CMapper004Multicart *>(_pvParm0);
			if ( pmThis->m_bChrRamWindow[_uSlot] ) {
				pmThis->m_vChrRam[pmThis->m_sChrOffsets[_uSlot] + _ui16Parm1] = _ui8Val;
			}
		}

		/**
		 * Bank select ($8000-$9FFE, even).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						SelectBank8000_9FFE_Multi( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper004Multicart * pmThis = reinterpret_cast<CMapper004Multicart *>(_pvParm0);
			CMapper004::SelectBank8000_9FFE( static_cast<CMapper004 *>(pmThis), _ui16Parm1, _pui8Data, _ui8Val );
			pmThis->UpdateBanks();
		}

		/**
		 * Bank data ($8001-$9FFF, odd).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						SelectBank8001_9FFF_Multi( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper004Multicart * pmThis = reinterpret_cast<CMapper004Multicart *>(_pvParm0);
			CMapper004::SelectBank8001_9FFF( static_cast<CMapper004 *>(pmThis), _ui16Parm1, _pui8Data, _ui8Val );
			pmThis->m_ui8Mmc3Regs[pmThis->m_ui8Reg0 & 0x07] = _ui8Val;
			pmThis->UpdateBanks();
		}
	};

}	// namespace lsn
