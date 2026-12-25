/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 126 implementation.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper004Multicart.h"

namespace lsn {

	/**
	 * Class CMapper126
	 * \brief Mapper 126 implementation.
	 *
	 * Description: Mapper 126 implementation.
	 */
	class CMapper126 : public CMapper004Multicart {
	public :
		CMapper126() {}
		virtual ~CMapper126() {}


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
			m_ui16Sub = _rRom.riInfo.ui16SubMapper;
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
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper126::WriteOuter, this, uint16_t( I - 0x6000 ) );
			}
			for ( uint32_t I = 0xA000; I < 0xC000; I += 2 ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper126::SelectBankA000_BFFE_126, this, 0 );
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
		/** The outer registers $6000-$6003. */
		uint8_t											m_ui8Outer[4];
		/** The NES 2.0 submapper. */
		uint16_t										m_ui16Sub = 0;


		// == Functions.
		/**
		 * Returns the outer-bank registers to their power-on state.
		 */
		void											ResetOuter() {
			std::memset( m_ui8Outer, 0, sizeof( m_ui8Outer ) );
		}

		/**
		 * Gets the final 8-kilobyte PGM bank for a CPU window.
		 *
		 * \param _uWindow The window (0 = $8000, 1 = $A000, 2 = $C000, 3 = $E000).
		 * \return Returns the PGM bank.
		 */
		virtual uint32_t								PgmBank( unsigned _uWindow ) const override {
			uint32_t ui32Mmc3;
			switch ( m_ui8Outer[3] & 0x03 ) {
				case 0 : {
					ui32Mmc3 = Mmc3PgmBank( _uWindow );
					break;
				}
				case 3 : {
					ui32Mmc3 = (Mmc3PgmBank( 0 ) & ~uint32_t( 3 )) | _uWindow;
					break;
				}
				default : {
					ui32Mmc3 = (Mmc3PgmBank( 0 ) & ~uint32_t( 1 )) | (_uWindow & 1);
				}
			}
			const uint32_t ui32Mask = (m_ui8Outer[0] & 0x40) ? 0x0F : 0x1F;
			uint32_t ui32Base = uint32_t( m_ui8Outer[0] & 0x07 ) << 4;
			switch ( m_ui16Sub ) {
				case 1 : {
					ui32Base |= (uint32_t( (m_ui8Outer[0] >> 5) & 0x01 ) << 7) | (uint32_t( (m_ui8Outer[0] >> 4) & 0x01 ) << 8);
					break;
				}
				case 2 : {
					ui32Base |= (uint32_t( (m_ui8Outer[0] >> 5) & 0x01 ) << 7) | (uint32_t( (m_ui8Outer[1] >> 2) & 0x01 ) << 8);
					break;
				}
				default : {
					ui32Base |= uint32_t( m_ui8Outer[0] & 0x30 ) << 3;
				}
			}
			return (ui32Mmc3 & ui32Mask) | (ui32Base & ~ui32Mask);
		}

		/**
		 * Gets the final 1-kilobyte CHR bank for a PPU window.
		 *
		 * \param _uSlot The PPU window (0-7).
		 * \return Returns the CHR bank.
		 */
		virtual uint32_t								ChrBank( unsigned _uSlot ) const override {
			if ( !m_prRom->vChrRom.size() ) { return Mmc3ChrBank( _uSlot ); }
			const uint32_t ui32Mmc3 = (m_ui8Outer[3] & 0x10) ? ((uint32_t( m_ui8Outer[2] & 0x0F ) << 3) | _uSlot) : Mmc3ChrBank( _uSlot );
			const uint32_t ui32Mask = (m_ui8Outer[0] & 0x80) ? 0x7F : 0xFF;
			const uint32_t ui32Base = (uint32_t( m_ui8Outer[0] & 0x08 ) << 4) | (uint32_t( m_ui8Outer[0] & 0x20 ) << 3) | (uint32_t( m_ui8Outer[0] & 0x10 ) << 5);
			return (ui32Mmc3 & ui32Mask) | (ui32Base & ~ui32Mask);
		}

		/**
		 * Writes the outer registers ($6000-$7FFF, mask $E003) while MMC3 PGM RAM is enabled.  $6003 bit 7 locks $6000, $6001, and $6003.
		 *	The write also reaches PGM RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteOuter( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper126 * pmThis = reinterpret_cast<CMapper126 *>(_pvParm0);
			const uint16_t ui16Reg = _ui16Parm1 & 0x03;
			if ( (pmThis->m_ui8Reg1 & 0x80) && (ui16Reg == 2 || !(pmThis->m_ui8Outer[3] & 0x80)) ) {
				pmThis->m_ui8Outer[ui16Reg] = _ui8Val;
				pmThis->UpdateBanks();
			}
			CMapper004::Mapper004PgmRamWrite( static_cast<CMapper004 *>(pmThis), _ui16Parm1, _pui8Data, _ui8Val );
		}

		/**
		 * Mirroring ($A000-$BFFE, even).  With $6001 bit 1 set, bit 1 selects single-screen mirroring.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						SelectBankA000_BFFE_126( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper126 * pmThis = reinterpret_cast<CMapper126 *>(_pvParm0);
			CMapper004::SelectBankA000_BFFE( static_cast<CMapper004 *>(pmThis), _ui16Parm1, _pui8Data, _ui8Val );
			if ( (pmThis->m_ui8Outer[1] & 0x02) && (_ui8Val & 0x02) ) {
				pmThis->m_mmMirror = (_ui8Val & 0x01) ? LSN_MM_1_SCREEN_B : LSN_MM_1_SCREEN_A;
			}
		}
	};

}	// namespace lsn
