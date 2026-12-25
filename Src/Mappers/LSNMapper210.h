/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 210 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper210
	 * \brief Mapper 210 implementation.
	 *
	 * Description: Mapper 210 implementation.
	 */
	class CMapper210 : public CMapperBase {
	public :
		CMapper210() {
		}
		virtual ~CMapper210() {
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
			for ( uint16_t I = 0; I < 8; ++I ) {
				SetChrBank<ChrBankSize()>( I, I );
			}
			switch ( _rRom.riInfo.ui16SubMapper ) {
				case 1 : {
					m_bNamco175 = true;
					break;
				}
				case 2 : {
					m_bNamco175 = false;
					break;
				}
				default : {
					m_bNamco175 = _rRom.riInfo.bBattery;
				}
			}
			m_bWramEnabled = false;
			m_bBatteryWram = false;
			m_vWram.clear();
			if ( m_bNamco175 ) {
				size_t sSize = size_t( std::max( _rRom.i32WorkRamSize, 0 ) ) + size_t( std::max( _rRom.i32SaveRamSize, 0 ) );
				if ( !_rRom.riInfo.bNes20 && _rRom.riInfo.bBattery ) { sSize = 8 * 1024; }
				sSize = std::min<size_t>( sSize, 8 * 1024 );
				if ( sSize ) {
					m_vWram.resize( sSize );
					m_bBatteryWram = _rRom.riInfo.bBattery;
					if ( m_bBatteryWram ) {
						LoadBatteryRam( m_vWram.data(), m_vWram.size() );
					}
				}
			}
			m_mmMirror = _rRom.riInfo.mmMirroring;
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
			if ( m_vWram.size() ) {
				for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper210::ReadWram, this, uint16_t( (I - 0x6000) % m_vWram.size() ) );
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper210::WriteWram, this, uint16_t( (I - 0x6000) % m_vWram.size() ) );
				}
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


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper210::WriteRegister, this, uint16_t( I & 0xF800 ) );
			}


			// ================
			// MIRRORING
			// ================
			if ( !m_bNamco175 ) {
				ApplyControllableMirrorMap( _pbPpuBus );
			}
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
		/** The PGM RAM (Namco 175 only). */
		std::vector<uint8_t>							m_vWram;
		/** The chip is a Namco 175 (WRAM enable, fixed mirroring) rather than a Namco 340 (selectable mirroring). */
		bool											m_bNamco175 = false;
		/** PGM RAM is enabled ($C000 bit 0). */
		bool											m_bWramEnabled = false;
		/** PGM RAM is battery-backed. */
		bool											m_bBatteryWram = false;


		// == Functions.
		/**
		 * Saves the battery-backed PGM RAM, if any.
		 */
		void											SaveWram() {
			if ( m_bBatteryWram && m_vWram.size() ) {
				SaveBatteryRam( m_vWram.data(), m_vWram.size() );
			}
		}

		/**
		 * Reads from PGM RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper210 * pmThis = reinterpret_cast<CMapper210 *>(_pvParm0);
			if ( pmThis->m_bWramEnabled ) {
				_ui8Ret = pmThis->m_vWram[_ui16Parm1];
			}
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
			CMapper210 * pmThis = reinterpret_cast<CMapper210 *>(_pvParm0);
			if ( pmThis->m_bWramEnabled ) {
				pmThis->m_vWram[_ui16Parm1] = _ui8Val;
			}
		}

		/**
		 * Writes a register ($8000-$FFFF, decoded by A15-A11).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteRegister( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper210 * pmThis = reinterpret_cast<CMapper210 *>(_pvParm0);
			if ( _ui16Parm1 < 0xC000 ) {
				pmThis->SetChrBank<ChrBankSize()>( uint16_t( (_ui16Parm1 - 0x8000) >> 11 ), _ui8Val );
				return;
			}
			switch ( _ui16Parm1 ) {
				case 0xC000 : {
					if ( pmThis->m_bNamco175 ) {
						pmThis->m_bWramEnabled = (_ui8Val & 0x01) != 0;
					}
					break;
				}
				case 0xE000 : {
					pmThis->SetPgmBank<0, PgmBankSize()>( _ui8Val & 0x3F );
					if ( !pmThis->m_bNamco175 ) {
						switch ( _ui8Val >> 6 ) {
							case 0 : {
								pmThis->m_mmMirror = LSN_MM_1_SCREEN_A;
								break;
							}
							case 1 : {
								pmThis->m_mmMirror = LSN_MM_VERTICAL;
								break;
							}
							case 2 : {
								pmThis->m_mmMirror = LSN_MM_1_SCREEN_B;
								break;
							}
							default : {
								pmThis->m_mmMirror = LSN_MM_HORIZONTAL;
							}
						}
					}
					break;
				}
				case 0xE800 : {
					pmThis->SetPgmBank<1, PgmBankSize()>( _ui8Val & 0x3F );
					break;
				}
				case 0xF000 : {
					pmThis->SetPgmBank<2, PgmBankSize()>( _ui8Val & 0x3F );
					break;
				}
				default : {}
			}
		}
	};

}	// namespace lsn
