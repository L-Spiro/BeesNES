/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 016 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "../EEPROM/LSNI2cEeprom24C0X.h"
#include "LSNMapperBase.h"

#include <filesystem>
#include <memory>
#include <random>

namespace lsn {

	/**
	 * Class CMapper016
	 * \brief Mapper 016 implementation.
	 *
	 * Description: Mapper 016 implementation.
	 */
	class CMapper016 : public CMapperBase {
	public :
		CMapper016() {
		}
		virtual ~CMapper016() {
			SaveBattery();
		}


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
			Configure();
			std::memset( m_ui8ChrRegs, 0, sizeof( m_ui8ChrRegs ) );
			m_ui8PgmReg = 0;
			m_ui16Counter = 0;
			m_ui16Latch = 0;
			m_bIrqEnabled = false;
			m_bWramEnabled = false;
			for ( uint8_t I = 0; I < 8; ++I ) {
				SetChrBank<ChrBankSize()>( I, 0 );
			}
			UpdatePgm();

			m_bBatteryLoaded = false;
			if ( m_peEeprom ) {
				std::vector<uint8_t> & vData = m_peEeprom->Data();
				m_bBatteryLoaded = LoadBatteryRam( vData.data(), vData.size() );
				if ( !m_bBatteryLoaded ) {
					std::fill( vData.begin(), vData.end(), uint8_t( 0xFF ) );
				}
				m_peEeprom->ClearDirty();
			}
			m_bBattery2Loaded = false;
			if ( m_peEeprom2 ) {
				std::vector<uint8_t> & vData = m_peEeprom2->Data();
				std::fill( vData.begin(), vData.end(), uint8_t( 0xFF ) );
				std::vector<uint8_t> vTmp;
				const std::filesystem::path pPath = Eeprom2Path();
				if ( !pPath.empty() && std::filesystem::exists( pPath ) && CStdFile::LoadToMemory( pPath.native().c_str(), vTmp ) ) {
					std::memcpy( vData.data(), vTmp.data(), std::min( vTmp.size(), vData.size() ) );
					m_bBattery2Loaded = true;
				}
				m_peEeprom2->ClearDirty();
			}
			m_bScl2 = false;
			m_bSda = false;
			if ( m_vWram.size() ) {
				m_bBatteryLoaded = LoadBatteryRam( m_vWram.data(), m_vWram.size() );
				if ( !m_bBatteryLoaded ) {
					std::random_device rdDev;
					std::mt19937 mGen( rdDev() );
					std::uniform_int_distribution<int> uidDist( 0, 255 );
					for ( auto & ui8Byte : m_vWram ) {
						ui8Byte = uint8_t( uidDist( mGen ) );
					}
				}
			}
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
			for ( uint32_t I = 0x8000; I < 0xC000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<0, PgmBankSize()>, this, uint16_t( I - 0x8000 ) );
			}
			for ( uint32_t I = 0xC000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<1, PgmBankSize()>, this, uint16_t( I - 0xC000 ) );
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
			// RAM.
			if ( m_vWram.size() ) {
				for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper016::ReadWram_6000_7FFF, this, uint16_t( I - 0x6000 ) );
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper016::WriteWram_6000_7FFF, this, uint16_t( I - 0x6000 ) );
				}
			}
			else if ( m_peEeprom || m_peEeprom2 ) {
				for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper016::ReadEeprom_6000_7FFF, this, 0 );
				}
			}


			// ================
			// BANK-SELECT
			// ================
			// FCG-1/2.
			if ( m_bFcgRegs ) {
				for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper016::WriteRegister, this, uint16_t( I & 0x000F ) );
				}
			}
			// LZ93D50.
			if ( m_bLzRegs ) {
				for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper016::WriteRegister, this, uint16_t( I & 0x000F ) );
				}
			}


			// ================
			// MIRRORING
			// ================
			ApplyControllableMirrorMap( _pbPpuBus );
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
			if ( m_bIrqEnabled ) {
				if LSN_UNLIKELY( m_ui16Counter == 0 ) {
					m_pInterruptable->Irq( LSN_IS_MAPPER );
				}
				--m_ui16Counter;
			}
		}


	protected :
		// == Members.
		std::unique_ptr<CI2cEeprom24C0X>				m_peEeprom;										/**< The serial EEPROM, if any (clocked by $800D bit 5). */
		std::unique_ptr<CI2cEeprom24C0X>				m_peEeprom2;									/**< The second serial EEPROM, if any (clocked by bit 3 of $x0-$x3; mapper 157's cartridge X24C01). */
		std::vector<uint8_t>							m_vWram;										/**< The 8 KiB battery-backed WRAM (mapper 153). */
		uint16_t										m_ui16Counter = 0;								/**< The IRQ counter. */
		uint16_t										m_ui16Latch = 0;								/**< The IRQ latch (LZ93D50). */
		uint8_t											m_ui8ChrRegs[8] = {};							/**< The CHR registers ($x0-$x7). */
		uint8_t											m_ui8PgmReg = 0;								/**< The PGM register ($x8). */
		bool											m_bIrqEnabled = false;							/**< The IRQ counter is counting ($xA bit 0). */
		bool											m_bWramEnabled = false;							/**< The WRAM chip enable ($xD bit 5, mapper 153). */
		bool											m_bFcgRegs = true;								/**< The registers respond at $6000-$7FFF (FCG-1/2). */
		bool											m_bLzRegs = true;								/**< The registers respond at $8000-$FFFF (LZ93D50). */
		bool											m_bLatchedIrq = true;							/**< $xA copies the IRQ latch to the counter (LZ93D50). */
		bool											m_bDirectIrq = true;							/**< $xB/$xC write the IRQ counter directly (FCG-1/2). */
		bool											m_bOuterPgm = false;							/**< Bit 0 of $x0-$x3 selects a 256 KiB outer PGM bank (mapper 153). */
		bool											m_bBatteryLoaded = false;						/**< A battery file was loaded. */
		bool											m_bBattery2Loaded = false;						/**< A battery file was loaded for the second EEPROM. */
		bool											m_bScl2 = false;								/**< The second EEPROM's SCL level. */
		bool											m_bSda = false;									/**< The SDA level last written to $xD (shared by both EEPROMs). */


		// == Functions.
		/**
		 * Selects the board features from the submapper.  Submapper 0 emulates both the FCG-1/2 and the LZ93D50 with a 24C02.
		 */
		virtual void									Configure() {
			m_peEeprom.reset();
			m_peEeprom2.reset();
			m_vWram.clear();
			m_bFcgRegs = m_bLzRegs = m_bLatchedIrq = m_bDirectIrq = true;
			m_bOuterPgm = false;
			switch ( m_prRom->riInfo.ui16SubMapper ) {
				case 1 : {
					ConfigureLz93d50();
					m_peEeprom = std::make_unique<CI2cEeprom24C01>();
					break;
				}
				case 3 : {
					ConfigureLz93d50();
					ConfigureWram();
					break;
				}
				case 4 : {
					m_bLzRegs = false;
					m_bLatchedIrq = false;
					break;
				}
				case 5 : {
					ConfigureLz93d50();
					if ( m_prRom->i32SaveRamSize >= 256 ) {
						m_peEeprom = std::make_unique<CI2cEeprom24C02>();
					}
					break;
				}
				default : {
					m_peEeprom = std::make_unique<CI2cEeprom24C02>();
				}
			}
		}

		/**
		 * Configures the LZ93D50: registers at $8000-$FFFF and a latched IRQ counter.
		 */
		void											ConfigureLz93d50() {
			m_bFcgRegs = false;
			m_bDirectIrq = false;
		}

		/**
		 * Configures 8 KiB of WRAM and the outer PGM bank (mapper 153).
		 */
		void											ConfigureWram() {
			m_vWram.resize( 8 * 1024 );
			m_bOuterPgm = true;
		}

		/**
		 * Gets the path to the second EEPROM's battery file.
		 *
		 * \return Returns the battery-file path with the extension ".24c01.bat", or an empty path if there is no battery path.
		 */
		std::filesystem::path							Eeprom2Path() const {
			std::filesystem::path pPath = BatteryBackedPath();
			if ( pPath.empty() ) { return pPath; }
			return pPath.replace_extension( ".24c01.bat" );
		}

		/**
		 * Saves the EEPROMs (each if it has been loaded or written) or the WRAM to their battery files.
		 */
		void											SaveBattery() {
			if ( m_peEeprom && (m_bBatteryLoaded || m_peEeprom->Dirty()) ) {
				std::vector<uint8_t> & vData = m_peEeprom->Data();
				SaveBatteryRam( vData.data(), vData.size() );
			}
			if ( m_peEeprom2 && (m_bBattery2Loaded || m_peEeprom2->Dirty()) ) {
				const std::filesystem::path pPath = Eeprom2Path();
				if ( !pPath.empty() ) {
					std::error_code ecError;
					std::filesystem::create_directories( std::filesystem::path( pPath ).remove_filename(), ecError );
					std::vector<uint8_t> & vData = m_peEeprom2->Data();
					CStdFile::WriteToFile( pPath.native().c_str(), vData.data(), vData.size() );
				}
			}
			if ( m_vWram.size() ) {
				SaveBatteryRam( m_vWram.data(), m_vWram.size() );
			}
		}

		/**
		 * Applies the PGM register and the outer PGM bank.
		 */
		void											UpdatePgm() {
			if ( m_bOuterPgm ) {
				const uint8_t ui8Outer = uint8_t( ((m_ui8ChrRegs[0] | m_ui8ChrRegs[1] | m_ui8ChrRegs[2] | m_ui8ChrRegs[3]) & 0b1) << 4 );
				SetPgmBank<0, PgmBankSize()>( int16_t( (m_ui8PgmReg & 0b1111) | ui8Outer ) );
				SetPgmBank<1, PgmBankSize()>( int16_t( 0b1111 | ui8Outer ) );
			}
			else {
				SetPgmBank<0, PgmBankSize()>( int16_t( m_ui8PgmReg & 0b1111 ) );
				SetPgmBank<1, PgmBankSize()>( -1 );
			}
		}

		/**
		 * Writes a register ($6000-$7FFF on FCG-1/2, $8000-$FFFF on LZ93D50, masked with $000F).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteRegister( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper016 * pmThis = reinterpret_cast<CMapper016 *>(_pvParm0);
			switch ( _ui16Parm1 ) {
				case 0x0 : {}
				case 0x1 : {}
				case 0x2 : {}
				case 0x3 : {}
				case 0x4 : {}
				case 0x5 : {}
				case 0x6 : {}
				case 0x7 : {
					pmThis->m_ui8ChrRegs[_ui16Parm1] = _ui8Val;
					if ( pmThis->m_peEeprom2 && _ui16Parm1 < 4 ) {
						pmThis->m_bScl2 = (_ui8Val & 0b00001000) != 0;
						pmThis->m_peEeprom2->Write( pmThis->m_bScl2, pmThis->m_bSda );
					}
					if ( pmThis->m_bOuterPgm ) {
						pmThis->UpdatePgm();
					}
					else {
						pmThis->SetChrBank<ChrBankSize()>( _ui16Parm1, _ui8Val );
					}
					break;
				}
				case 0x8 : {
					pmThis->m_ui8PgmReg = _ui8Val;
					pmThis->UpdatePgm();
					break;
				}
				case 0x9 : {
					switch ( _ui8Val & 0b11 ) {
						case 0b00 : {
							pmThis->m_mmMirror = LSN_MM_VERTICAL;
							break;
						}
						case 0b01 : {
							pmThis->m_mmMirror = LSN_MM_HORIZONTAL;
							break;
						}
						case 0b10 : {
							pmThis->m_mmMirror = LSN_MM_1_SCREEN_A;
							break;
						}
						case 0b11 : {
							pmThis->m_mmMirror = LSN_MM_1_SCREEN_B;
							break;
						}
					}
					break;
				}
				case 0xA : {
					pmThis->m_bIrqEnabled = (_ui8Val & 0b00000001) != 0;
					if ( pmThis->m_bLatchedIrq ) {
						pmThis->m_ui16Counter = pmThis->m_ui16Latch;
					}
					pmThis->m_pInterruptable->ClearIrq( LSN_IS_MAPPER );
					break;
				}
				case 0xB : {
					pmThis->m_ui16Latch = uint16_t( (pmThis->m_ui16Latch & 0xFF00) | _ui8Val );
					if ( pmThis->m_bDirectIrq ) {
						pmThis->m_ui16Counter = uint16_t( (pmThis->m_ui16Counter & 0xFF00) | _ui8Val );
					}
					break;
				}
				case 0xC : {
					pmThis->m_ui16Latch = uint16_t( (pmThis->m_ui16Latch & 0x00FF) | (uint16_t( _ui8Val ) << 8) );
					if ( pmThis->m_bDirectIrq ) {
						pmThis->m_ui16Counter = uint16_t( (pmThis->m_ui16Counter & 0x00FF) | (uint16_t( _ui8Val ) << 8) );
					}
					break;
				}
				case 0xD : {
					pmThis->m_bSda = (_ui8Val & 0b01000000) != 0;
					if ( pmThis->m_peEeprom ) {
						pmThis->m_peEeprom->Write( (_ui8Val & 0b00100000) != 0, pmThis->m_bSda );
					}
					if ( pmThis->m_peEeprom2 ) {
						pmThis->m_peEeprom2->Write( pmThis->m_bScl2, pmThis->m_bSda );
					}
					if ( pmThis->m_vWram.size() ) {
						pmThis->m_bWramEnabled = (_ui8Val & 0b00100000) != 0;
					}
					break;
				}
				default : {}
			}
		}

		/**
		 * Reads the EEPROMs' data line ($6000-$7FFF, bit 4, the AND of the EEPROM outputs; the other bits are open bus).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadEeprom_6000_7FFF( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper016 * pmThis = reinterpret_cast<CMapper016 *>(_pvParm0);
			uint8_t ui8Sda = 1;
			if ( pmThis->m_peEeprom ) { ui8Sda &= pmThis->m_peEeprom->Read(); }
			if ( pmThis->m_peEeprom2 ) { ui8Sda &= pmThis->m_peEeprom2->Read(); }
			_ui8Ret = uint8_t( (_ui8Ret & ~0b00010000) | (ui8Sda << 4) );
		}

		/**
		 * Reads WRAM ($6000-$7FFF, open bus while disabled).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadWram_6000_7FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper016 * pmThis = reinterpret_cast<CMapper016 *>(_pvParm0);
			if ( pmThis->m_bWramEnabled ) {
				_ui8Ret = pmThis->m_vWram[_ui16Parm1];
			}
		}

		/**
		 * Writes WRAM ($6000-$7FFF, ignored while disabled).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteWram_6000_7FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper016 * pmThis = reinterpret_cast<CMapper016 *>(_pvParm0);
			if ( pmThis->m_bWramEnabled ) {
				pmThis->m_vWram[_ui16Parm1] = _ui8Val;
			}
		}
	};

}	// namespace lsn
