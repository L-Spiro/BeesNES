/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 218 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper218
	 * \brief Mapper 218 implementation.
	 *
	 * Description: Mapper 218 implementation.
	 */
	class CMapper218 : public CMapperBase {
	public :
		CMapper218() {
		}
		virtual ~CMapper218() {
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
		static constexpr uint16_t						ChrBankSize() { return 8 * 1024; }

		/**
		 * Initializes the mapper with the ROM data.  This is usually to allow the mapper to extract information such as the number of banks it has, as well as make copies of any data it needs to run.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) {
			CMapperBase::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			switch ( _rRom.riInfo.mmMirroring ) {
				case LSN_MM_VERTICAL : {
					m_ui16CiramA10Line = 0x0400;
					break;
				}
				case LSN_MM_HORIZONTAL : {
					m_ui16CiramA10Line = 0x0800;
					break;
				}
				case LSN_MM_1_SCREEN_A : {
					m_ui16CiramA10Line = 0x1000;
					break;
				}
				case LSN_MM_1_SCREEN_B : {
					m_ui16CiramA10Line = 0x2000;
					break;
				}
				default : {
					m_ui16CiramA10Line = _rRom.riInfo.bHeaderMirrorBit ? 0x2000 : 0x1000;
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
			// CPU.
			m_stFixedOffset = 0;
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead_Fixed, this, uint16_t( (I - 0x8000) % m_prRom->vPrgRom.size() ) );
			}
			// RAM.
			for ( uint32_t I = LSN_PPU_PATTERN_TABLES; I < LSN_PPU_MEM_FULL_SIZE; ++I ) {
				uint16_t ui16Ciram = uint16_t( LSN_PPU_NAMETABLES | (I & 0x03FF) | ((I & m_ui16CiramA10Line) ? 0x0400 : 0x0000) );
				_pbPpuBus->SetReadFunc( uint16_t( I ), CPpuBus::StdRead, nullptr, ui16Ciram );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), CPpuBus::StdWrite, nullptr, ui16Ciram );
			}
		}


	protected :
		// == Members.
		/** The PPU address line wired to CIRAM A10 (A10, A11, A12, or A13). */
		uint16_t										m_ui16CiramA10Line = 0x0800;
	};

}	// namespace lsn
