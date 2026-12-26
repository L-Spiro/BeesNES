/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 096 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper096
	 * \brief Mapper 096 implementation.
	 *
	 * Description: Mapper 096 implementation.
	 */
	class CMapper096 : public CMapperBase {
	public :
		CMapper096() {
		}
		virtual ~CMapper096() {
		}


		// == Functions.
		/**
		 * Gets the PGM bank size.
		 *
		 * \return Returns the size of the PGM banks.
		 */
		static constexpr uint16_t						PgmBankSize() { return 32 * 1024; }

		/**
		 * Gets the CHR bank size.
		 *
		 * \return Returns the size of the CHR banks.
		 */
		static constexpr uint16_t						ChrBankSize() { return 4 * 1024; }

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
			m_ui8OuterChr = 0;
			m_ui8InnerChr = 0;
			m_ui8LastDd = 0;
			m_bConflicts = _rRom.riInfo.bBusConficts;
			std::memset( m_ui8ChrRam, 0, sizeof( m_ui8ChrRam ) );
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
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<0, PgmBankSize()>, this, uint16_t( I - 0x8000 ) );
			}
			// PPU.
			for ( uint32_t I = 0x0000; I < 0x1000; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper096::ChrRamRead<false>, this, uint16_t( I ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper096::ChrRamWrite<false>, this, uint16_t( I ) );
			}
			for ( uint32_t I = 0x1000; I < 0x2000; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper096::ChrRamRead<true>, this, uint16_t( I - 0x1000 ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper096::ChrRamWrite<true>, this, uint16_t( I - 0x1000 ) );
			}


			// ================
			// BANK-SELECT
			// ================
			// PGM bank-select and outer CHR bank-select.
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper096::SelectBank8000_FFFF, this, uint16_t( I - 0x8000 ) );
			}
			// Inner CHR bank-select.
			_pbPpuBus->SetAddressWatcher( &CMapper096::PpuAddressWatcher, this );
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
		/** The outer 16-kilobyte CHR bank. */
		uint8_t											m_ui8OuterChr = 0;
		/** The inner 4-kilobyte CHR bank at $0000-$0FFF, latched from PPU A9-A8. */
		uint8_t											m_ui8InnerChr = 0;
		/** The last value of PPU A13-A12. */
		uint8_t											m_ui8LastDd = 0;
		/** Bus conflicts? */
		bool											m_bConflicts = true;


		// == Functions.
		/**
		 * Gets the offset into m_ui8ChrRam of a 4-kilobyte PPU window.
		 *
		 * \tparam _bUpper True for $1000-$1FFF (semi-fixed to inner bank 3), false for $0000-$0FFF.
		 * \return Returns the offset of the window's bank.
		 */
		template <bool _bUpper>
		inline size_t									ChrOffset() const {
			size_t sInner = _bUpper ? 3 : m_ui8InnerChr;
			return ((size_t( m_ui8OuterChr ) << 2) | sInner) * ChrBankSize();
		}

		/**
		 * Reads from CHR RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _bUpper True for $1000-$1FFF, false for $0000-$0FFF.
		 */
		template <bool _bUpper>
		static void LSN_FASTCALL						ChrRamRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper096 * pmThis = reinterpret_cast<CMapper096 *>(_pvParm0);
			_ui8Ret = pmThis->m_ui8ChrRam[pmThis->ChrOffset<_bUpper>() + _ui16Parm1];
		}

		/**
		 * Writes to CHR RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 * \tparam _bUpper True for $1000-$1FFF, false for $0000-$0FFF.
		 */
		template <bool _bUpper>
		static void LSN_FASTCALL						ChrRamWrite( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper096 * pmThis = reinterpret_cast<CMapper096 *>(_pvParm0);
			pmThis->m_ui8ChrRam[pmThis->ChrOffset<_bUpper>() + _ui16Parm1] = _ui8Val;
		}

		/**
		 * Selects the PGM bank and the outer CHR bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						SelectBank8000_FFFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper096 * pmThis = reinterpret_cast<CMapper096 *>(_pvParm0);
			if LSN_LIKELY( pmThis->m_bConflicts ) {
				size_t sIdx = size_t( _ui16Parm1 ) + size_t( pmThis->m_ui8PgmBanks[0] ) * PgmBankSize();
				_ui8Val &= pmThis->m_prRom->vPrgRom[sIdx % pmThis->m_prRom->vPrgRom.size()];
			}
			pmThis->SetPgmBank<0, PgmBankSize()>( _ui8Val & 0x03 );
			pmThis->m_ui8OuterChr = (_ui8Val >> 2) & 0x01;
		}

		/**
		 * Watches the PPU address bus and latches PPU A9-A8 into the inner CHR bank when A13-A12 change to %10 from any other value.
		 *
		 * \param _pvParm0 This object.
		 * \param _ui16Addr The address the PPU put on its bus.
		 */
		static void LSN_FASTCALL						PpuAddressWatcher( void * _pvParm0, uint16_t _ui16Addr ) {
			CMapper096 * pmThis = reinterpret_cast<CMapper096 *>(_pvParm0);
			uint8_t ui8Dd = uint8_t( (_ui16Addr >> 12) & 0x03 );
			if ( ui8Dd == 0x02 && pmThis->m_ui8LastDd != 0x02 ) {
				pmThis->m_ui8InnerChr = uint8_t( (_ui16Addr >> 8) & 0x03 );
			}
			pmThis->m_ui8LastDd = ui8Dd;
		}
	};

}	// namespace lsn
