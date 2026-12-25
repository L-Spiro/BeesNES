/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 207 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapper080.h"

namespace lsn {

	/**
	 * Class CMapper207
	 * \brief Mapper 207 implementation.
	 *
	 * Description: Mapper 207 implementation.
	 */
	class CMapper207 : public CMapper080 {
	public :
		CMapper207() {
		}
		virtual ~CMapper207() {
		}


		// == Functions.
		/**
		 * Initializes the mapper with the ROM data.  This is usually to allow the mapper to extract information such as the number of banks it has, as well as make copies of any data it needs to run.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) {
			CMapper080::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			m_ui8NtPage[0] = m_ui8NtPage[1] = 0;
		}

		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) {
			CMapper080::ApplyMap( _pbCpuBus, _pbPpuBus );

			// ================
			// BANK-SELECT
			// ================
			// CHR bank-select.
			_pbCpuBus->SetWriteFunc( 0x7EF0, &CMapper207::SelectBank7EF0_7EF1, this, 0 );
			_pbCpuBus->SetWriteFunc( 0x7EF1, &CMapper207::SelectBank7EF0_7EF1, this, 1 );
			// Mirroring select.
			_pbCpuBus->SetWriteFunc( 0x7EF6, &CCpuBus::NoWrite, this, 0 );
			_pbCpuBus->SetWriteFunc( 0x7EF7, &CCpuBus::NoWrite, this, 0 );


			// ================
			// MIRRORING
			// ================
			for ( uint32_t I = LSN_PPU_NAMETABLES; I < LSN_PPU_MEM_FULL_SIZE; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper207::Read_Nametable, this, uint16_t( I & 0x0FFF ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper207::Write_Nametable, this, uint16_t( I & 0x0FFF ) );
			}
		}


	protected :
		// == Members.
		/** The CIRAM page for the top ($2000/$2400) and bottom ($2800/$2C00) nametables. */
		uint8_t											m_ui8NtPage[2];


		// == Functions.
		/**
		 * Selects CHR banks 0 and 1 ($7EF0) or 2 and 3 ($7EF1), and the CIRAM page of the top or bottom nametables.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						SelectBank7EF0_7EF1( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper207 * pmThis = reinterpret_cast<CMapper207 *>(_pvParm0);
			uint16_t ui16Reg = uint16_t( _ui16Parm1 << 1 );
			pmThis->SetChrBank<1 * 1024>( ui16Reg, _ui8Val & 0x7F );
			pmThis->SetChrBank<1 * 1024>( uint16_t( ui16Reg + 1 ), (_ui8Val & 0x7F) + 1 );
			pmThis->m_ui8NtPage[_ui16Parm1] = _ui8Val >> 7;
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
			CMapper207 * pmThis = reinterpret_cast<CMapper207 *>(_pvParm0);
			_ui8Ret = _pui8Data[LSN_PPU_NAMETABLES | (pmThis->m_ui8NtPage[_ui16Parm1 >> 11] << 10) | (_ui16Parm1 & 0x03FF)];
		}

		/**
		 * Handles writes to $2000-$3FFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write_Nametable( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapper207 * pmThis = reinterpret_cast<CMapper207 *>(_pvParm0);
			_pui8Data[LSN_PPU_NAMETABLES | (pmThis->m_ui8NtPage[_ui16Parm1 >> 11] << 10) | (_ui16Parm1 & 0x03FF)] = _ui8Val;
		}
	};

}	// namespace lsn
