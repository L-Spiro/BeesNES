/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 068 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper068
	 * \brief Mapper 068 implementation.
	 *
	 * Description: Mapper 068 implementation.
	 */
	class CMapper068 : public CMapperBase {
	public :
		CMapper068() {
		}
		virtual ~CMapper068() {
			SaveWram();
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
		static constexpr uint16_t						ChrBankSize() { return 2 * 1024; }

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
			for ( uint16_t I = 0; I < 4; ++I ) {
				SetChrBank<ChrBankSize()>( I, I );
			}
			m_ui8NtBanks[0] = m_ui8NtBanks[1] = 0x80;
			m_bChrNametables = false;
			m_bWramEnabled = false;
			m_mmMirror = _rRom.riInfo.mmMirroring == LSN_MM_HORIZONTAL ? LSN_MM_HORIZONTAL : LSN_MM_VERTICAL;
			std::memset( m_ui8Wram, 0, sizeof( m_ui8Wram ) );
			m_bBattery = _rRom.riInfo.bBattery;
			if ( m_bBattery ) {
				LoadBatteryRam( m_ui8Wram, sizeof( m_ui8Wram ) );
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
			// FIXED BANKS
			// ================
			// CPU.
			m_stFixedOffset = std::max<size_t>( m_prRom->vPrgRom.size(), PgmBankSize() ) - PgmBankSize();
			for ( uint32_t I = 0xC000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead_Fixed, this, uint16_t( (I - 0xC000) % (m_prRom->vPrgRom.size() - m_stFixedOffset) ) );
			}
			// RAM.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper068::ReadWram, this, uint16_t( I - 0x6000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper068::WriteWram, this, uint16_t( I - 0x6000 ) );
			}


			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x8000; I < 0xC000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<0, PgmBankSize()>, this, uint16_t( I - 0x8000 ) );
			}
			// PPU.
			if ( m_prRom->vChrRom.size() ) {
				for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
					switch ( I >> 11 ) {
						case 0 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<0, ChrBankSize()>, this, uint16_t( I & 0x7FF ) ); break; }
						case 1 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<1, ChrBankSize()>, this, uint16_t( I & 0x7FF ) ); break; }
						case 2 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<2, ChrBankSize()>, this, uint16_t( I & 0x7FF ) ); break; }
						case 3 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<3, ChrBankSize()>, this, uint16_t( I & 0x7FF ) ); break; }
					}
				}
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper068::WriteRegister, this, uint16_t( I & 0xF000 ) );
			}


			// ================
			// MIRRORING
			// ================
			for ( uint32_t I = LSN_PPU_NAMETABLES; I < LSN_PPU_MEM_FULL_SIZE; ++I ) {
				uint16_t ui16Root = uint16_t( (I - LSN_PPU_NAMETABLES) % LSN_PPU_NAMETABLES_SIZE );
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper068::Read_Nametable, this, ui16Root );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper068::Write_Nametable, this, ui16Root );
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
		/** The 8 kilobytes of PGM RAM. */
		uint8_t											m_ui8Wram[8*1024];
		/** The 1-kilobyte CHR-ROM banks used as nametables for CIRAM pages 0 and 1 ($C000/$D000, bit 7 forced on). */
		uint8_t											m_ui8NtBanks[2];
		/** Nametables come from CHR ROM ($E000 bit 4). */
		bool											m_bChrNametables = false;
		/** PGM RAM is enabled ($F000 bit 4). */
		bool											m_bWramEnabled = false;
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
		 * Reads from PGM RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper068 * pmThis = reinterpret_cast<CMapper068 *>(_pvParm0);
			if ( pmThis->m_bWramEnabled ) {
				_ui8Ret = pmThis->m_ui8Wram[_ui16Parm1];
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
			CMapper068 * pmThis = reinterpret_cast<CMapper068 *>(_pvParm0);
			if ( pmThis->m_bWramEnabled ) {
				pmThis->m_ui8Wram[_ui16Parm1] = _ui8Val;
			}
		}

		/**
		 * Gets the CIRAM page (0 or 1) that a nametable address uses under the current mirroring.
		 *
		 * \param _ui16Root The address relative to $2000 ($000-$FFF).
		 * \return Returns 0 or 1.
		 */
		inline uint16_t									CiramPage( uint16_t _ui16Root ) const {
			return uint16_t( (MirrorAddress( _ui16Root, m_mmMirror ) >> 10) & 0x01 );
		}

		/**
		 * Handles reads from $2000-$3FFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read_Nametable( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			CMapper068 * pmThis = reinterpret_cast<CMapper068 *>(_pvParm0);
			uint16_t ui16Page = pmThis->CiramPage( _ui16Parm1 );
			if ( pmThis->m_bChrNametables && pmThis->m_prRom->vChrRom.size() ) {
				size_t sIdx = size_t( pmThis->m_ui8NtBanks[ui16Page] ) * 1024 + (_ui16Parm1 & 0x03FF);
				_ui8Ret = pmThis->m_prRom->vChrRom[sIdx % pmThis->m_prRom->vChrRom.size()];
			}
			else {
				_ui8Ret = _pui8Data[LSN_PPU_NAMETABLES | (ui16Page << 10) | (_ui16Parm1 & 0x03FF)];
			}
		}

		/**
		 * Handles writes to $2000-$3FFF.  Writes are ignored while the nametables come from CHR ROM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write_Nametable( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper068 * pmThis = reinterpret_cast<CMapper068 *>(_pvParm0);
			if ( !pmThis->m_bChrNametables || !pmThis->m_prRom->vChrRom.size() ) {
				_pui8Data[LSN_PPU_NAMETABLES | (pmThis->CiramPage( _ui16Parm1 ) << 10) | (_ui16Parm1 & 0x03FF)] = _ui8Val;
			}
		}

		/**
		 * Writes a register ($8000-$FFFF, decoded by A15-A12).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteRegister( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper068 * pmThis = reinterpret_cast<CMapper068 *>(_pvParm0);
			switch ( _ui16Parm1 ) {
				case 0x8000 : {}
				case 0x9000 : {}
				case 0xA000 : {}
				case 0xB000 : {
					pmThis->SetChrBank<ChrBankSize()>( uint16_t( (_ui16Parm1 - 0x8000) >> 12 ), _ui8Val );
					break;
				}
				case 0xC000 : {}
				case 0xD000 : {
					pmThis->m_ui8NtBanks[(_ui16Parm1 >> 12) & 1] = _ui8Val | 0x80;
					break;
				}
				case 0xE000 : {
					switch ( _ui8Val & 0x03 ) {
						case 0 : {
							pmThis->m_mmMirror = LSN_MM_VERTICAL;
							break;
						}
						case 1 : {
							pmThis->m_mmMirror = LSN_MM_HORIZONTAL;
							break;
						}
						case 2 : {
							pmThis->m_mmMirror = LSN_MM_1_SCREEN_A;
							break;
						}
						default : {
							pmThis->m_mmMirror = LSN_MM_1_SCREEN_B;
						}
					}
					pmThis->m_bChrNametables = (_ui8Val & 0x10) != 0;
					break;
				}
				default : {
					pmThis->SetPgmBank<0, PgmBankSize()>( _ui8Val & 0x0F );
					pmThis->m_bWramEnabled = (_ui8Val & 0x10) != 0;
				}
			}
		}
	};

}	// namespace lsn
