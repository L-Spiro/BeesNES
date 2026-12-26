/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 030 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNFlashSst39.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper030
	 * \brief Mapper 030 implementation.
	 *
	 * Description: Mapper 030 implementation.
	 */
	class CMapper030 : public CMapperBase {
	public :
		CMapper030() {
		}
		virtual ~CMapper030() {
			SaveFlash();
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
		static constexpr uint16_t						ChrBankSize() { return 8 * 1024; }

		/**
		 * Initializes the mapper with the ROM data.  This is usually to allow the mapper to extract information such as the number of banks it has, as well as make copies of any data it needs to run.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) {
			CMapperBase::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			SanitizeRegs<PgmBankSize(), ChrBankSize()>();
			const uint16_t ui16Sub = _rRom.riInfo.ui16SubMapper;
			const bool bBattery = _rRom.riInfo.bBattery;
			m_bFlashable = bBattery && (ui16Sub == 0 || ui16Sub == 1 || ui16Sub == 4);
			m_bBusConflicts = (ui16Sub == 0 && !bBattery) || ui16Sub == 2;
			m_bFullDecode = m_bBusConflicts;
			m_bMirrorHv = ui16Sub == 3;
			m_bFourScreen = !m_bMirrorHv && _rRom.riInfo.mmMirroring == LSN_MM_4_SCREENS && _rRom.riInfo.bHeaderMirrorBit;
			m_bOneScreen = !m_bMirrorHv && _rRom.riInfo.mmMirroring == LSN_MM_4_SCREENS && !_rRom.riInfo.bHeaderMirrorBit;
			size_t sChrRam = size_t( std::max( _rRom.i32ChrRamSize, 0 ) ) + size_t( std::max( _rRom.i32SaveChrRamSize, 0 ) );
			if ( !_rRom.riInfo.bNes20 || sChrRam < ChrBankSize() ) { sChrRam = 32 * 1024; }
			m_vChrRam.assign( std::min<size_t>( sChrRam, 32 * 1024 ), 0 );
			m_ui8Latch = 0;
			m_fFlash.Reset();
			m_fFlash.ClearModified();
			SetPgmBank<0, PgmBankSize()>( 0 );
			UpdateLatch();
			if ( m_bFlashable ) {
				std::error_code ecError;
				auto pPath = BatteryBackedPath();
				if ( std::filesystem::exists( pPath, ecError ) && std::filesystem::file_size( pPath, ecError ) == _rRom.vPrgRom.size() ) {
					std::vector<uint8_t> vSaved( _rRom.vPrgRom.size() );
					if ( LoadBatteryRam( vSaved.data(), vSaved.size() ) ) {
						std::memcpy( _rRom.vPrgRom.data(), vSaved.data(), vSaved.size() );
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
			// FIXED BANKS
			// ================
			// Set the reads of the fixed bank at the end.
			m_stFixedOffset = std::max<size_t>( m_prRom->vPrgRom.size(), PgmBankSize() ) - PgmBankSize();
			for ( uint32_t I = 0xC000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead_Fixed, this, uint16_t( (I - 0xC000) % (m_prRom->vPrgRom.size() - m_stFixedOffset) ) );
			}


			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x8000; I < 0xC000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<0, PgmBankSize()>, this, uint16_t( I - 0x8000 ) );
			}
			// PPU.
			for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper030::ChrRamRead, this, uint16_t( I ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper030::ChrRamWrite, this, uint16_t( I ) );
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				if ( I >= 0xC000 || m_bFullDecode ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper030::SelectBank, this, uint16_t( I ) );
				}
				else if ( m_bFlashable ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper030::WriteFlash, this, uint16_t( I - 0x8000 ) );
				}
				else {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CCpuBus::NoWrite, this, 0 );
				}
			}


			// ================
			// MIRRORING
			// ================
			if ( m_bFourScreen ) {
				for ( uint32_t I = LSN_PPU_NAMETABLES; I < LSN_PPU_PALETTE_MEMORY; ++I ) {
					_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper030::ChrRamNtRead, this, uint16_t( I & 0x1FFF ) );
					_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper030::ChrRamNtWrite, this, uint16_t( I & 0x1FFF ) );
				}
			}
			else if ( m_bOneScreen || m_bMirrorHv ) {
				ApplyControllableMirrorMap( _pbPpuBus );
			}
		}

		/**
		 * Called to inform the mapper of a reset.
		 **/
		virtual void									Reset() {
			SaveFlash();
			m_fFlash.Reset();
			CMapperBase::Reset();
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
		/** The CHR RAM (8, 16, or 32 kilobytes). */
		std::vector<uint8_t>							m_vChrRam;
		/** The flash command decoder. */
		CFlashSst39										m_fFlash;
		/** The last value written to the latch. */
		uint8_t											m_ui8Latch = 0;
		/** The offset of the selected CHR RAM bank. */
		size_t											m_sChrOffset = 0;
		/** The board can program its own PGM flash. */
		bool											m_bFlashable = false;
		/** Writes to the latch have bus conflicts. */
		bool											m_bBusConflicts = true;
		/** The latch is decoded across $8000-$FFFF rather than $C000-$FFFF. */
		bool											m_bFullDecode = true;
		/** Latch bit 7 selects horizontal/vertical mirroring (submapper 3). */
		bool											m_bMirrorHv = false;
		/** Latch bit 7 selects the one-screen page. */
		bool											m_bOneScreen = false;
		/** The nametables come from the last 8 kilobytes of CHR RAM. */
		bool											m_bFourScreen = false;


		// == Functions.
		/**
		 * Applies m_ui8Latch to the PGM bank, CHR RAM bank, and mirroring.
		 */
		void											UpdateLatch() {
			SetPgmBank<0, PgmBankSize()>( m_ui8Latch & 0x1F );
			size_t sBanks = std::max<size_t>( m_vChrRam.size() / ChrBankSize(), 1 );
			m_sChrOffset = (size_t( (m_ui8Latch >> 5) & 0x03 ) % sBanks) * ChrBankSize();
			if ( m_bMirrorHv ) {
				m_mmMirror = (m_ui8Latch & 0x80) ? LSN_MM_VERTICAL : LSN_MM_HORIZONTAL;
			}
			else if ( m_bOneScreen ) {
				m_mmMirror = (m_ui8Latch & 0x80) ? LSN_MM_1_SCREEN_B : LSN_MM_1_SCREEN_A;
			}
		}

		/**
		 * Saves the PGM flash to the battery file if it has been changed.
		 */
		void											SaveFlash() {
			if ( m_bFlashable && m_fFlash.Modified() && m_prRom ) {
				SaveBatteryRam( m_prRom->vPrgRom.data(), m_prRom->vPrgRom.size() );
				m_fFlash.ClearModified();
			}
		}

		/**
		 * Reads from the selected CHR RAM bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ChrRamRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper030 * pmThis = reinterpret_cast<CMapper030 *>(_pvParm0);
			_ui8Ret = pmThis->m_vChrRam[(pmThis->m_sChrOffset + _ui16Parm1) % pmThis->m_vChrRam.size()];
		}

		/**
		 * Writes to the selected CHR RAM bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						ChrRamWrite( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper030 * pmThis = reinterpret_cast<CMapper030 *>(_pvParm0);
			pmThis->m_vChrRam[(pmThis->m_sChrOffset + _ui16Parm1) % pmThis->m_vChrRam.size()] = _ui8Val;
		}

		/**
		 * Reads a nametable from the last 8 kilobytes of CHR RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ChrRamNtRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper030 * pmThis = reinterpret_cast<CMapper030 *>(_pvParm0);
			_ui8Ret = pmThis->m_vChrRam[(pmThis->m_vChrRam.size() - ChrBankSize() + _ui16Parm1) % pmThis->m_vChrRam.size()];
		}

		/**
		 * Writes a nametable to the last 8 kilobytes of CHR RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						ChrRamNtWrite( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper030 * pmThis = reinterpret_cast<CMapper030 *>(_pvParm0);
			pmThis->m_vChrRam[(pmThis->m_vChrRam.size() - ChrBankSize() + _ui16Parm1) % pmThis->m_vChrRam.size()] = _ui8Val;
		}

		/**
		 * Writes the latch.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						SelectBank( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper030 * pmThis = reinterpret_cast<CMapper030 *>(_pvParm0);
			if ( pmThis->m_bBusConflicts ) {
				size_t sIdx;
				if ( _ui16Parm1 < 0xC000 ) {
					sIdx = size_t( _ui16Parm1 - 0x8000 ) + size_t( pmThis->m_ui8PgmBanks[0] ) * PgmBankSize();
				}
				else {
					sIdx = size_t( _ui16Parm1 - 0xC000 ) + pmThis->m_stFixedOffset;
				}
				_ui8Val &= pmThis->m_prRom->vPrgRom[sIdx % pmThis->m_prRom->vPrgRom.size()];
			}
			pmThis->m_ui8Latch = _ui8Val;
			pmThis->UpdateLatch();
		}

		/**
		 * Writes to the flash chip through the $8000-$BFFF window.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteFlash( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper030 * pmThis = reinterpret_cast<CMapper030 *>(_pvParm0);
			uint32_t ui32Chip = uint32_t( pmThis->m_ui8PgmBanks[0] ) * PgmBankSize() + _ui16Parm1;
			pmThis->m_fFlash.Write( pmThis->m_prRom->vPrgRom.data(), pmThis->m_prRom->vPrgRom.size(), ui32Chip, _ui8Val );
		}
	};

}	// namespace lsn
