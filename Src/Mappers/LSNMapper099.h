/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 099 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper099
	 * \brief Mapper 099 implementation.
	 *
	 * Description: Mapper 099 implementation.
	 */
	class CMapper099 : public CMapperBase {
	public :
		CMapper099() {
		}
		virtual ~CMapper099() {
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
		static constexpr uint16_t						ChrBankSize() { return 8 * 1024; }

		/**
		 * Initializes the mapper with the ROM data.  This is usually to allow the mapper to extract information such as the number of banks it has, as well as make copies of any data it needs to run.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) {
			CMapperBase::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			m_ui8Bank = 0;
			m_pfPrev4016 = nullptr;
			m_pvPrev4016Parm0 = nullptr;
			m_ui16Prev4016Parm1 = 0;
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
			// CPU.
			for ( uint32_t I = 0xA000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper099::PgmRead, this, uint16_t( I - 0x8000 ) );
			}
			// RAM.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper099::ReadWram, this, uint16_t( I & 0x07FF ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper099::WriteWram, this, uint16_t( I & 0x07FF ) );
			}


			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x8000; I < 0xA000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper099::PgmRead8000, this, uint16_t( I - 0x8000 ) );
			}
			// PPU.
			if ( m_prRom->vChrRom.size() ) {
				for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
					_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper099::ChrRead, this, uint16_t( I ) );
				}
			}


			// ================
			// BANK-SELECT
			// ================
			{
				const CCpuBus::LSN_ADDR_ACCESSOR & aaAcc = _pbCpuBus->GetAccessor( 0x4016 );
				if ( aaAcc.pfWriter != &CMapper099::Write4016 ) {
					m_pfPrev4016 = aaAcc.pfWriter;
					m_pvPrev4016Parm0 = aaAcc.pvWriterParm0;
					m_ui16Prev4016Parm1 = aaAcc.ui16WriterParm1;
				}
				_pbCpuBus->SetWriteFunc( 0x4016, &CMapper099::Write4016, this, 0 );
			}


			// ================
			// MIRRORING
			// ================
			ApplyMirroring( LSN_MM_4_SCREENS, _pbPpuBus, nullptr );
		}


	protected :
		// == Members.
		/** The 2 kilobytes of PGM RAM, mirrored through $6000-$7FFF. */
		uint8_t											m_ui8Wram[2*1024];
		/** The original $4016 write function. */
		CCpuBus::PfWriteFunc							m_pfPrev4016 = nullptr;
		/** The original $4016 write function's first parameter. */
		void *											m_pvPrev4016Parm0 = nullptr;
		/** The original $4016 write function's second parameter. */
		uint16_t										m_ui16Prev4016Parm1 = 0;
		/** The bank bit ($4016 bit 2). */
		uint8_t											m_ui8Bank = 0;


		// == Functions.
		/**
		 * Reads from the fixed PGM ROM at $A000-$FFFF.  An undersized image reads open bus rather than mirroring.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						PgmRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper099 * pmThis = reinterpret_cast<CMapper099 *>(_pvParm0);
			if ( _ui16Parm1 < pmThis->m_prRom->vPrgRom.size() ) {
				_ui8Ret = pmThis->m_prRom->vPrgRom[_ui16Parm1];
			}
		}

		/**
		 * Reads from the switchable PGM ROM at $8000-$9FFF (bank 4 when the bank bit is set on a ROM larger than 32 kilobytes).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						PgmRead8000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper099 * pmThis = reinterpret_cast<CMapper099 *>(_pvParm0);
			size_t sIdx = _ui16Parm1;
			if ( pmThis->m_ui8Bank && pmThis->m_prRom->vPrgRom.size() > 32 * 1024 ) { sIdx += 4 * PgmBankSize(); }
			if ( sIdx < pmThis->m_prRom->vPrgRom.size() ) {
				_ui8Ret = pmThis->m_prRom->vPrgRom[sIdx];
			}
		}

		/**
		 * Reads from CHR ROM.  An undersized image reads open bus rather than mirroring.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ChrRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper099 * pmThis = reinterpret_cast<CMapper099 *>(_pvParm0);
			size_t sIdx = size_t( pmThis->m_ui8Bank ) * ChrBankSize() + _ui16Parm1;
			if ( sIdx < pmThis->m_prRom->vChrRom.size() ) {
				_ui8Ret = pmThis->m_prRom->vChrRom[sIdx];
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
			CMapper099 * pmThis = reinterpret_cast<CMapper099 *>(_pvParm0);
			_ui8Ret = pmThis->m_ui8Wram[_ui16Parm1];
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
			CMapper099 * pmThis = reinterpret_cast<CMapper099 *>(_pvParm0);
			pmThis->m_ui8Wram[_ui16Parm1] = _ui8Val;
		}

		/**
		 * Handles writes to $4016: passes them to the controller port, then takes bit 2 as the PGM/CHR bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write4016( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper099 * pmThis = reinterpret_cast<CMapper099 *>(_pvParm0);
			if ( pmThis->m_pfPrev4016 ) {
				pmThis->m_pfPrev4016( pmThis->m_pvPrev4016Parm0, pmThis->m_ui16Prev4016Parm1, _pui8Data, _ui8Val );
			}
			pmThis->m_ui8Bank = (_ui8Val >> 2) & 0x01;
		}
	};

}	// namespace lsn
