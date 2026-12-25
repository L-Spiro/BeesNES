/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 165 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004.h"

namespace lsn {

	/**
	 * Class CMapper165
	 * \brief Mapper 165 implementation.
	 *
	 * Description: Mapper 165 implementation.
	 */
	class CMapper165 : public CMapper004 {
	public :
		CMapper165() {}
		virtual ~CMapper165() {}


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
			std::memset( m_ui8RawChr, 0, sizeof( m_ui8RawChr ) );
			std::memset( m_ui8ChrRam, 0, sizeof( m_ui8ChrRam ) );
			m_bLatch[0] = m_bLatch[1] = false;
			m_i8PendingLatch = -1;
			m_bPendingValue = false;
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
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x8001; I < 0xA000; I += 2 ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper165::SelectBank8001_9FFF_165, this, 0 );
			}


			// ================
			// SWAPPABLE BANKS
			// ================
			// PPU.
			for ( uint32_t I = 0x0000; I < 0x1000; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper165::Read_CHR<0>, this, uint16_t( I ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper165::Write_CHR<0>, this, uint16_t( I ) );
			}
			for ( uint32_t I = 0x1000; I < 0x2000; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper165::Read_CHR<1>, this, uint16_t( I - 0x1000 ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper165::Write_CHR<1>, this, uint16_t( I - 0x1000 ) );
			}
			_pbPpuBus->SetAddressWatcher( &CMapper165::PpuAddressWatcher165, this );
		}


	protected :
		// == Members.
		/** The 4 kilobytes of CHR RAM (CHR page 0). */
		uint8_t											m_ui8ChrRam[4*1024];
		/** The raw values written to R0-R7. */
		uint8_t											m_ui8RawChr[8];
		/** The latches for $0000-$0FFF and $1000-$1FFF (false = $FD, true = $FE). */
		bool											m_bLatch[2];
		/** The latch to change on the next PPU address (-1 = none). */
		int8_t											m_i8PendingLatch = -1;
		/** The value the pending latch takes. */
		bool											m_bPendingValue = false;


		// == Functions.
		/**
		 * Gets the raw register selected for a 4-kilobyte pattern table by its latch: R0/R1 for $0000-$0FFF, R2/R4 for $1000-$1FFF.
		 *
		 * \tparam _uHalf 0 for $0000-$0FFF, 1 for $1000-$1FFF.
		 * \return Returns the raw register value.
		 */
		template <unsigned _uHalf>
		inline uint8_t									SelectedReg() const {
			if constexpr ( _uHalf == 0 ) { return m_bLatch[0] ? m_ui8RawChr[1] : m_ui8RawChr[0]; }
			else { return m_bLatch[1] ? m_ui8RawChr[4] : m_ui8RawChr[2]; }
		}

		/**
		 * Reads a pattern table.  The register value is in 1-kilobyte units, so the 4-kilobyte page is value / 4; page 0 is CHR RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _uHalf 0 for $0000-$0FFF, 1 for $1000-$1FFF.
		 */
		template <unsigned _uHalf>
		static void LSN_FASTCALL						Read_CHR( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper165 * pmThis = reinterpret_cast<CMapper165 *>(_pvParm0);
			size_t sPage = size_t( pmThis->SelectedReg<_uHalf>() >> 2 );
			if ( sPage == 0 ) {
				_ui8Ret = pmThis->m_ui8ChrRam[_ui16Parm1];
			}
			else if ( pmThis->m_prRom->vChrRom.size() ) {
				_ui8Ret = pmThis->m_prRom->vChrRom[(sPage * 4096 + _ui16Parm1) % pmThis->m_prRom->vChrRom.size()];
			}
		}

		/**
		 * Writes a pattern table (only CHR RAM, page 0, is writable).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 * \tparam _uHalf 0 for $0000-$0FFF, 1 for $1000-$1FFF.
		 */
		template <unsigned _uHalf>
		static void LSN_FASTCALL						Write_CHR( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper165 * pmThis = reinterpret_cast<CMapper165 *>(_pvParm0);
			if ( (pmThis->SelectedReg<_uHalf>() >> 2) == 0 ) {
				pmThis->m_ui8ChrRam[_ui16Parm1] = _ui8Val;
			}
		}

		/**
		 * Bank data ($8001-$9FFF, odd): passes the write to the MMC3 and keeps the raw value.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						SelectBank8001_9FFF_165( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper165 * pmThis = reinterpret_cast<CMapper165 *>(_pvParm0);
			CMapper004::SelectBank8001_9FFF( static_cast<CMapper004 *>(pmThis), _ui16Parm1, _pui8Data, _ui8Val );
			pmThis->m_ui8RawChr[pmThis->m_ui8Reg0 & 0x07] = _ui8Val;
		}

		/**
		 * Watches the PPU address bus: clocks the MMC3 IRQ, then applies the latch armed by the previous address and arms a latch when the PPU
		 *	addresses tile $FD or $FE ($xFD0-$xFDF or $xFE0-$xFEF), so the switch takes effect after that fetch.
		 *
		 * \param _pvParm0 This object.
		 * \param _ui16Addr The address the PPU put on its bus.
		 */
		static void LSN_FASTCALL						PpuAddressWatcher165( void * _pvParm0, uint16_t _ui16Addr ) {
			CMapper165 * pmThis = reinterpret_cast<CMapper165 *>(_pvParm0);
			CMapper004::PpuAddressWatcher( static_cast<CMapper004 *>(pmThis), _ui16Addr );
			if ( pmThis->m_i8PendingLatch >= 0 ) {
				pmThis->m_bLatch[pmThis->m_i8PendingLatch] = pmThis->m_bPendingValue;
				pmThis->m_i8PendingLatch = -1;
			}
			if ( _ui16Addr < 0x2000 ) {
				const uint16_t ui16Tile = _ui16Addr & 0x0FF0;
				if ( ui16Tile == 0x0FD0 || ui16Tile == 0x0FE0 ) {
					pmThis->m_i8PendingLatch = int8_t( _ui16Addr >> 12 );
					pmThis->m_bPendingValue = ui16Tile == 0x0FE0;
				}
			}
		}
	};

}	// namespace lsn
