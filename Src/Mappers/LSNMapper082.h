/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 082 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper082
	 * \brief Mapper 082 implementation.
	 *
	 * Description: Mapper 082 implementation.
	 */
	class CMapper082 : public CMapperBase {
	public :
		CMapper082() {
		}
		virtual ~CMapper082() {
			SaveWram();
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
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) {
			CMapperBase::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			SanitizeRegs<PgmBankSize(), ChrBankSize()>();
			SetPgmBank<0, PgmBankSize()>( 0 );
			SetPgmBank<1, PgmBankSize()>( 1 );
			SetPgmBank<2, PgmBankSize()>( 2 );
			SetPgmBank<3, PgmBankSize()>( -1 );
			std::memset( m_ui8ChrRegs, 0, sizeof( m_ui8ChrRegs ) );
			m_ui8ChrMode = 0;
			std::memset( m_bWramEnabled, 0, sizeof( m_bWramEnabled ) );
			std::memset( m_ui8Wram, 0, sizeof( m_ui8Wram ) );
			m_bBattery = _rRom.riInfo.bBattery;
			if ( m_bBattery ) {
				LoadBatteryRam( m_ui8Wram, sizeof( m_ui8Wram ) );
			}
			m_mmMirror = _rRom.riInfo.mmMirroring == LSN_MM_HORIZONTAL ? LSN_MM_HORIZONTAL : LSN_MM_VERTICAL;
			UpdateChr();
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
			for ( uint32_t I = 0xE000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<3, PgmBankSize()>, this, uint16_t( I - 0xE000 ) );
			}
			// RAM.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper082::ReadWram, this, uint16_t( I - 0x6000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper082::WriteWram, this, uint16_t( I - 0x6000 ) );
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
			for ( uint32_t I = 0x7EF0; I < 0x7F00; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper082::WriteRegister, this, uint16_t( I ) );
			}


			// ================
			// MIRRORING
			// ================
			ApplyControllableMirrorMap( _pbPpuBus );
		}

		/**
		 * Called to inform the mapper of a reset.
		 **/
		virtual void									Reset() {
			SaveWram();
			CMapperBase::Reset();
		}


	protected :
		// == Members.
		/** The 5 kilobytes of PGM RAM at $6000-$73FF. */
		uint8_t											m_ui8Wram[5*1024];
		/** The raw CHR registers ($7EF0-$7EF5). */
		uint8_t											m_ui8ChrRegs[6];
		/** $7EF6. */
		uint8_t											m_ui8ChrMode = 0;
		/** The enables of the $6000-$67FF, $6800-$6FFF, and $7000-$73FF PGM RAM regions. */
		bool											m_bWramEnabled[3];
		/** PGM RAM is battery-backed. */
		bool											m_bBattery = false;


		// == Functions.
		/**
		 * Saves the battery-backed PGM RAM, if any.
		 */
		void											SaveWram() {
			if ( m_bBattery ) {
				SaveBatteryRam( m_ui8Wram, sizeof( m_ui8Wram ) );
			}
		}

		/**
		 * Applies the CHR registers and CHR A12 inversion to the 1-kilobyte CHR windows.
		 */
		void											UpdateChr() {
			const uint16_t ui16Swap = (m_ui8ChrMode & 0x02) ? 4 : 0;
			SetChrBank<ChrBankSize()>( uint16_t( 0 ^ ui16Swap ), m_ui8ChrRegs[0] & 0xFE );
			SetChrBank<ChrBankSize()>( uint16_t( 1 ^ ui16Swap ), m_ui8ChrRegs[0] | 0x01 );
			SetChrBank<ChrBankSize()>( uint16_t( 2 ^ ui16Swap ), m_ui8ChrRegs[1] & 0xFE );
			SetChrBank<ChrBankSize()>( uint16_t( 3 ^ ui16Swap ), m_ui8ChrRegs[1] | 0x01 );
			for ( uint16_t I = 0; I < 4; ++I ) {
				SetChrBank<ChrBankSize()>( uint16_t( (4 + I) ^ ui16Swap ), m_ui8ChrRegs[2 + I] );
			}
		}

		/**
		 * Gets the PGM RAM region of an offset from $6000, or 3 if the offset is outside the PGM RAM.
		 *
		 * \param _ui16Off The offset from $6000.
		 * \return Returns the region index (0-2) or 3.
		 */
		static inline size_t							WramRegion( uint16_t _ui16Off ) {
			if ( _ui16Off < 0x0800 ) { return 0; }
			if ( _ui16Off < 0x1000 ) { return 1; }
			if ( _ui16Off < 0x1400 ) { return 2; }
			return 3;
		}

		/**
		 * Reads from PGM RAM.  Disabled RAM and the rest of $6000-$7FFF read 0.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper082 * pmThis = reinterpret_cast<CMapper082 *>(_pvParm0);
			size_t sRegion = WramRegion( _ui16Parm1 );
			_ui8Ret = (sRegion < 3 && pmThis->m_bWramEnabled[sRegion]) ? pmThis->m_ui8Wram[_ui16Parm1] : 0;
		}

		/**
		 * Writes to PGM RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper082 * pmThis = reinterpret_cast<CMapper082 *>(_pvParm0);
			size_t sRegion = WramRegion( _ui16Parm1 );
			if ( sRegion < 3 && pmThis->m_bWramEnabled[sRegion] ) {
				pmThis->m_ui8Wram[_ui16Parm1] = _ui8Val;
			}
		}

		/**
		 * Writes a register ($7EF0-$7EFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteRegister( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper082 * pmThis = reinterpret_cast<CMapper082 *>(_pvParm0);
			switch ( _ui16Parm1 ) {
				case 0x7EF0 : {}
				case 0x7EF1 : {}
				case 0x7EF2 : {}
				case 0x7EF3 : {}
				case 0x7EF4 : {}
				case 0x7EF5 : {
					pmThis->m_ui8ChrRegs[_ui16Parm1 - 0x7EF0] = _ui8Val;
					pmThis->UpdateChr();
					break;
				}
				case 0x7EF6 : {
					pmThis->m_ui8ChrMode = _ui8Val;
					pmThis->m_mmMirror = (_ui8Val & 0x01) ? LSN_MM_VERTICAL : LSN_MM_HORIZONTAL;
					pmThis->UpdateChr();
					break;
				}
				case 0x7EF7 : {
					pmThis->m_bWramEnabled[0] = _ui8Val == 0xCA;
					break;
				}
				case 0x7EF8 : {
					pmThis->m_bWramEnabled[1] = _ui8Val == 0x69;
					break;
				}
				case 0x7EF9 : {
					pmThis->m_bWramEnabled[2] = _ui8Val == 0x84;
					break;
				}
				case 0x7EFA : {}
				case 0x7EFB : {}
				case 0x7EFC : {
					pmThis->SetPgmBank<PgmBankSize()>( uint16_t( _ui16Parm1 - 0x7EFA ), (_ui8Val >> 2) & 0x0F );
					break;
				}
				default : {}
			}
		}
	};

}	// namespace lsn
