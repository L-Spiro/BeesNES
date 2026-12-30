/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 208 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper208
	 * \brief Mapper 208 implementation.
	 *
	 * Description: Mapper 208 implementation.
	 */
	class CMapper208 : public CMapper004Multicart {
	public :
		CMapper208() {}
		virtual ~CMapper208() {}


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
			CMapper004Multicart::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			m_bSub1 = _rRom.riInfo.ui16SubMapper == 1;
			ResetOuter();
		}

		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) override {
			CMapper004Multicart::ApplyMap( _pbCpuBus, _pbPpuBus );

			// ================
			// BANK-SELECT
			// ================
			// Outer-bank registers.
			if ( !m_bSub1 ) {
				for ( uint32_t I = 0x4800; I < 0x5000; ++I ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper208::WritePgm, this, 0 );
				}
				for ( uint32_t I = 0x6800; I < 0x7000; ++I ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper208::WritePgm6800, this, uint16_t( I - 0x6000 ) );
				}
				for ( uint32_t I = 0x5000; I < 0x6000; ++I ) {
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper208::WriteProt, this, uint16_t( I ) );
					if ( I >= 0x5800 ) {
						_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper208::ReadProt, this, uint16_t( I & 0x03 ) );
					}
				}
			}
		}

		/**
		 * Called to inform the mapper of a reset.
		 **/
		virtual void									Reset() override {
			CMapper004Multicart::Reset();
			ResetOuter();
			UpdateBanks();
		}


	protected :
		// == Members.
		/** The PGM/mirroring register ($4800-$4FFF and $6800-$6FFF). */
		uint8_t											m_ui8Pgm = 0x11;
		/** The protection-table index ($5000-$57FF). */
		uint8_t											m_ui8ProtIndex = 0;
		/** The four protection registers ($5800-$5FFF). */
		uint8_t											m_ui8Prot[4] = {};
		/** Submapper 1:  no extra registers; the 32-kilobyte PGM bank is MMC3 R6 >> 2. */
		bool											m_bSub1 = false;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			m_ui8Pgm = 0x11;
			m_ui8ProtIndex = 0;
			m_ui8Prot[0] = m_ui8Prot[1] = m_ui8Prot[2] = m_ui8Prot[3] = 0;
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			if ( m_bSub1 ) {
				return (uint32_t( m_ui8Mmc3Regs[6] >> 2 ) << 2) | _uWindow;
			}
			return (uint32_t( (m_ui8Pgm & 0x01) | ((m_ui8Pgm >> 3) & 0x02) ) << 2) | _uWindow;
		}

		/**
		 * Writes the PGM/mirroring register ($4800-$4FFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WritePgm( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper208 * pmThis = reinterpret_cast<CMapper208 *>(_pvParm0);
			pmThis->m_ui8Pgm = _ui8Val;
			pmThis->Mmc3Write( 2, uint8_t( (_ui8Val >> 5) & 0x01 ) );
			pmThis->UpdateBanks();
		}

		/**
		 * Writes the PGM/mirroring register ($6800-$6FFF).  The write also reaches the MMC3's WRAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WritePgm6800( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper004::Mapper004PgmRamWrite( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
			WritePgm( _pvParm0, _ui16Parm1, _pui8Data, _ui8Val );
		}

		/**
		 * Writes the protection index ($5000-$57FF) or a protection register ($5800-$5FFF, value XOR the table entry).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteProt( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			static const uint8_t ui8Lut[256] = {
				0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x49, 0x19, 0x09, 0x59, 0x49, 0x19, 0x09,
				0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x51, 0x41, 0x11, 0x01, 0x51, 0x41, 0x11, 0x01,
				0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x49, 0x19, 0x09, 0x59, 0x49, 0x19, 0x09,
				0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x51, 0x41, 0x11, 0x01, 0x51, 0x41, 0x11, 0x01,
				0x00, 0x10, 0x40, 0x50, 0x00, 0x10, 0x40, 0x50, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x08, 0x18, 0x48, 0x58, 0x08, 0x18, 0x48, 0x58, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x00, 0x10, 0x40, 0x50, 0x00, 0x10, 0x40, 0x50, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x08, 0x18, 0x48, 0x58, 0x08, 0x18, 0x48, 0x58, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x58, 0x48, 0x18, 0x08, 0x58, 0x48, 0x18, 0x08,
				0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x50, 0x40, 0x10, 0x00, 0x50, 0x40, 0x10, 0x00,
				0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x58, 0x48, 0x18, 0x08, 0x58, 0x48, 0x18, 0x08,
				0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x59, 0x50, 0x40, 0x10, 0x00, 0x50, 0x40, 0x10, 0x00,
				0x01, 0x11, 0x41, 0x51, 0x01, 0x11, 0x41, 0x51, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x09, 0x19, 0x49, 0x59, 0x09, 0x19, 0x49, 0x59, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x01, 0x11, 0x41, 0x51, 0x01, 0x11, 0x41, 0x51, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x09, 0x19, 0x49, 0x59, 0x09, 0x19, 0x49, 0x59, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
			};
			CMapper208 * pmThis = reinterpret_cast<CMapper208 *>(_pvParm0);
			if ( _ui16Parm1 < 0x5800 ) {
				pmThis->m_ui8ProtIndex = _ui8Val;
			}
			else {
				pmThis->m_ui8Prot[_ui16Parm1 & 0x03] = uint8_t( _ui8Val ^ ui8Lut[pmThis->m_ui8ProtIndex] );
			}
		}

		/**
		 * Reads a protection register ($5800-$5FFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadProt( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			const CMapper208 * pmThis = reinterpret_cast<const CMapper208 *>(_pvParm0);
			_ui8Ret = pmThis->m_ui8Prot[_ui16Parm1];
		}
	};

}	// namespace lsn
