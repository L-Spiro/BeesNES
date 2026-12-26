/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 029 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper029
	 * \brief Mapper 029 implementation.
	 *
	 * Description: Mapper 029 implementation.
	 */
	class CMapper029 : public CMapperBase {
	public :
		CMapper029() {
		}
		virtual ~CMapper029() {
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
			SetPgmBank<0, PgmBankSize()>( 0 );
			m_ui8ChrRamBank = 0;
			std::memset( m_ui8ChrRam, 0, sizeof( m_ui8ChrRam ) );
			std::memset( m_ui8Wram, 0, sizeof( m_ui8Wram ) );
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
			// RAM.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper029::ReadWram, this, uint16_t( I - 0x6000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper029::WriteWram, this, uint16_t( I - 0x6000 ) );
			}


			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			// Set the reads of the selectable bank.
			for ( uint32_t I = 0x8000; I < 0xC000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<0, PgmBankSize()>, this, uint16_t( I - 0x8000 ) );
			}
			// PPU.
			for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper029::ChrRamRead, this, uint16_t( I ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper029::ChrRamWrite, this, uint16_t( I ) );
			}


			// ================
			// BANK-SELECT
			// ================
			// PGM/CHR bank-select.
			// Writes to the whole area are used to select a bank.
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper029::SelectBank, this, uint16_t( I ) );
			}
		}

		/**
		 * Gets the CHR RAM, for a debugger.
		 *
		 * \param _sSize Receives the size of the CHR RAM in bytes.
		 * \return Returns the CHR RAM.
		 */
		virtual uint8_t *								DebugChrRam( size_t &_sSize ) override {
			_sSize = sizeof( m_ui8ChrRam );
			return m_ui8ChrRam;
		}


	protected :
		// == Members.
		/** The 32 kilobytes of CHR RAM. */
		uint8_t											m_ui8ChrRam[32*1024];
		/** The 8 kilobytes of WRAM. */
		uint8_t											m_ui8Wram[8*1024];
		/** The CHR RAM bank. */
		uint8_t											m_ui8ChrRamBank = 0;


		// == Functions.
		/**
		 * Reads from the selected 8-kilobyte CHR RAM bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ChrRamRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper029 * pmThis = reinterpret_cast<CMapper029 *>(_pvParm0);
			_ui8Ret = pmThis->m_ui8ChrRam[size_t( pmThis->m_ui8ChrRamBank ) * ChrBankSize() + _ui16Parm1];
		}

		/**
		 * Writes to the selected 8-kilobyte CHR RAM bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						ChrRamWrite( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper029 * pmThis = reinterpret_cast<CMapper029 *>(_pvParm0);
			pmThis->m_ui8ChrRam[size_t( pmThis->m_ui8ChrRamBank ) * ChrBankSize() + _ui16Parm1] = _ui8Val;
		}

		/**
		 * Reads from WRAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper029 * pmThis = reinterpret_cast<CMapper029 *>(_pvParm0);
			_ui8Ret = pmThis->m_ui8Wram[_ui16Parm1];
		}

		/**
		 * Writes to WRAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteWram( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper029 * pmThis = reinterpret_cast<CMapper029 *>(_pvParm0);
			pmThis->m_ui8Wram[_ui16Parm1] = _ui8Val;
		}

		/**
		 * Selects the PGM and CHR banks.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						SelectBank( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper029 * pmThis = reinterpret_cast<CMapper029 *>(_pvParm0);
			pmThis->SetPgmBank<0, PgmBankSize()>( (_ui8Val >> 2) & 0x07 );
			pmThis->m_ui8ChrRamBank = _ui8Val & 0x03;
		}
	};

}	// namespace lsn
