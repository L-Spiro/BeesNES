/**
 * Copyright L. Spiro 2022
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 000 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper000
	 * \brief Mapper 000 implementation.
	 *
	 * Description: Mapper 000 implementation.
	 */
	class CMapper000 : public CMapperBase {
	public :
		CMapper000() {
		}
		virtual ~CMapper000() {
			if ( m_prRom->i32SaveRamSize ) {
				SaveBatteryRam( m_ui8PgmRam, m_sPgmRamSize );
			}
		}


		// == Functions.
		/**
		 * Initializes the mapper with the ROM data.  This is usually to allow the mapper to extract information such as the number of banks it has, as well as make copies of any data it needs to run.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) {
			CMapperBase::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			const int32_t i32Size = m_prRom->i32SaveRamSize ? m_prRom->i32SaveRamSize : m_prRom->i32WorkRamSize;
			m_sPgmRamSize = std::min<size_t>( size_t( std::max<int32_t>( i32Size, 0 ) ), sizeof( m_ui8PgmRam ) );
			if ( m_sPgmRamSize && m_prRom->i32SaveRamSize ) {
				LoadBatteryRam( m_ui8PgmRam, m_sPgmRamSize );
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
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::StdMapperCpuRead, this, uint16_t( (I - 0x8000) % m_prRom->vPrgRom.size() ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CCpuBus::NoWrite, nullptr, uint16_t( I ) );
			}

			if ( m_sPgmRamSize ) {
				for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &Mapper000PgmRamRead, this, uint16_t( (I - 0x6000) % m_sPgmRamSize ) );
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &Mapper000PgmRamWrite, this, uint16_t( (I - 0x6000) % m_sPgmRamSize ) );
				}
			}
		}

		/**
		 * Called to inform the mapper of a reset.
		 **/
		virtual void									Reset() override {
			if ( m_prRom->i32SaveRamSize ) {
				SaveBatteryRam( m_ui8PgmRam, m_sPgmRamSize );
			}
		}


	protected :
		// == Members.
		/** The rarely used work RAM. */
		uint8_t											m_ui8PgmRam[8*1024] = {};
		/** The size of the PRG RAM mapped at $6000-$7FFF. */
		size_t											m_sPgmRamSize = 0;


		// == Functions.
		/**
		 * Reads from the PGM RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Mapper000PgmRamRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper000 * pmThis = reinterpret_cast<CMapper000 *>(_pvParm0);
			_ui8Ret = pmThis->m_ui8PgmRam[_ui16Parm1];
		}

		/**
		 * Writes to the PGM RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Mapper000PgmRamWrite( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper000 * pmThis = reinterpret_cast<CMapper000 *>(_pvParm0);
			pmThis->m_ui8PgmRam[_ui16Parm1] = _ui8Val;
		}
	};

}	// namespace lsn
