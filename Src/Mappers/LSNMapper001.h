/**
 * Copyright L. Spiro 2022
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 001 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "../Database/LSNDatabase.h"
#include "LSNMapperBase.h"


namespace lsn {

	/**
	 * Class CMapper001
	 * \brief Mapper 001 implementation.
	 *
	 * Description: Mapper 001 implementation.
	 */
	class CMapper001 : public CMapperBase {
	public :
		CMapper001() {
		}
		virtual ~CMapper001() {
			SaveBatteryRam( m_ui8PgmRam, sizeof( m_ui8PgmRam ) );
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
		static constexpr uint16_t						ChrBankSize() { return 4 * 1024; }

		/**
		 * Gets the PGM-RAM bank size.
		 *
		 * \return Returns the size of the PGM-RAM banks.
		 */
		static constexpr uint16_t						PgmRamBankSize() { return 8 * 1024; }

		/**
		 * Initializes the mapper with the ROM data.  This is usually to allow the mapper to extract information such as the number of banks it has, as well as make copies of any data it needs to run.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) {
			CMapperBase::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			SanitizeRegs<PgmBankSize() * 2, ChrBankSize() * 2>();
			SetPgmBank<0, PgmBankSize()>( 0 );
			SetPgmBank<1, PgmBankSize()>( -1 );

			m_ui8PgmBanks[1] = GetBank( -1, std::min<size_t>( 256 * 1024, m_prRom->vPrgRom.size() ), PgmBankSize() );

			m_prPgmBank.ui8PgmBank[0] = m_ui8PgmBanks[0];
			m_prPgmBank.ui8PgmBank[1] = m_ui8PgmBanks[1];
			for ( size_t I = 0; I < std::size( m_crChrBanks ); ++I ) {
				m_crChrBanks[I].ui8PgmRamBank = 0;
				m_crChrBanks[I].ui8PgmRomBank = 0;
				m_crChrBanks[I].bPgmRamEnable = true;		// SNROM: 0 in the CHR register's bit 4 enables PRG RAM.
			}
			
			m_prPgmBank.bBypassFixedBank = false;
			m_prPgmBank.bPgmRamEnable = true;					// MMC1B and later power on with PRG RAM enabled.
			m_ui8PgmReg = 0;

			m_ui8Control = 0x1C;
			m_ui8Load = 0;
			m_ui8LoadCnt = 0;

			m_ui64LastWriteCycle = ~uint64_t( 0 );

			// Outer ROM.
			if ( m_prRom->vPrgRom.size() > 256 * 1024 || m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SUROM || m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SXROM ) {
				m_sOuterPgmRomSize = 512 * 1024;
			}
			m_sOuterPgmRomSize = std::min( m_sOuterPgmRomSize, m_prRom->vPrgRom.size() );

			// RAM size.
			if ( m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SOROM || m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SZROM ) {
				m_sPgmRamSize = 16 * 1024;
			}
			else if ( m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SXROM ) {
				m_sPgmRamSize = 32 * 1024;
			}

			// CHR RAM.
			if ( m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SZROM ) {
				m_sChrRamSize = 64 * 1024;
			}
			m_vChrRam.resize( std::max<size_t>( m_prRom->vChrRom.size(), 8 * 1024 ) );
			std::memcpy( m_vChrRam.data(), m_prRom->vChrRom.data(), m_prRom->vChrRom.size() );
			m_crChrBanks[0].ui8ChrBank = GetBank( m_ui8ChrBanks[0], m_vChrRam.size(), ChrBankSize() );
			m_crChrBanks[1].ui8ChrBank = GetBank( m_ui8ChrBanks[1], m_vChrRam.size(), ChrBankSize() );


			for ( size_t I = 0; I < std::size( m_crChrBanks ); ++I ) {
				m_crChrBanks[I].ui8PgmRamBank = GetBank( m_crChrBanks[I].ui8PgmRamBank, m_sPgmRamSize, PgmRamBankSize() );
			}

			// For types that have outer banks (any board with more than 256 KB of PRG ROM is SUROM or SXROM).
			if ( m_prRom->vPrgRom.size() > 256 * 1024 ||
				m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SOROM ||
				m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SUROM ||
				m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SXROM ||
				m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SZROM ) {
				// CDatabase::LSN_PC_SZROM doesn't use m_puiPgmRomOuterBanks but uses m_puiPgmRamOuterBanks.
				
				// Outer ROM banks.
				for ( size_t I = 0; I < std::size( m_puiPgmRomOuterBanks ); ++I ) {
					m_puiPgmRomOuterBanks[I] = &m_prRom->vPrgRom.data()[GetBank( uint8_t( I ), m_prRom->vPrgRom.size(), 256 * 1024 )*(256 * 1024)];
				}
				// Outer RAM banks.
				for ( size_t I = 0; I < std::size( m_puiPgmRamOuterBanks ); ++I ) {
					m_puiPgmRamOuterBanks[I] = &m_ui8PgmRam[GetBank( uint8_t( I ), m_sPgmRamSize, PgmRamBankSize() )*PgmRamBankSize()];
				}
			}
			else {
				// No outer ROM banks.
				for ( size_t I = 0; I < std::size( m_puiPgmRomOuterBanks ); ++I ) {
					m_puiPgmRomOuterBanks[I] = m_prRom->vPrgRom.data();
				}
				// No outer RAM banks.
				for ( size_t I = 0; I < std::size( m_puiPgmRamOuterBanks ); ++I ) {
					m_puiPgmRamOuterBanks[I] = m_ui8PgmRam;
				}
			}

			m_bRamEnabled = GetRamEnabled();
			LoadBatteryRam( m_ui8PgmRam, sizeof( m_ui8PgmRam ) );
			
		}

		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * _pbCpuBus, CPpuBus * _pbPpuBus ) override {
			CMapperBase::ApplyMap( _pbCpuBus, _pbPpuBus );

			constexpr bool ibIsSxROM = false;/*(m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SEROM ||
				m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SHROM ||
				m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SH1ROM);*/

			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				if ( m_prRom->vPrgRom.size() > 256 * 1024 || 
					 m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SOROM ||
					 m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SUROM ||
					 m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SXROM ) {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper001::Read_PGM_8000_FFFF_OB, this, uint16_t( (I - 0x8000) % m_prRom->vPrgRom.size() ) );
				}
				else {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper001::Read_PGM_8000_FFFF, this, uint16_t( (I - 0x8000) % m_prRom->vPrgRom.size() ) );
				}
			}
			// PPU.
			for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
				_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper001::Read_CHR_0000_1FFF, this, uint16_t( I - 0x0000 ) );
				//_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper001::Write_CHR_0000_1FFF, this, uint16_t( I - 0x0000 ) );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), m_prRom->vChrRom.size() ? &CPpuBus::NoWrite : &CMapper001::Write_CHR_0000_1FFF, this, uint16_t( I - 0x0000 ) );
			}
			// RAM.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				// Some versions have RAM bank-switching.
				if ( m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SNROM ||

					m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SOROM ||
					m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SUROM ||
					m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SXROM ||
						
					m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SZROM ) {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper001::Mapper001PgmRamRead_OB, this, uint16_t( I - 0x6000 ) );
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper001::Mapper001PgmRamWrite_OB, this, uint16_t( I - 0x6000 ) );
				}
				else {
					_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper001::Mapper001PgmRamRead, this, uint16_t( I - 0x6000 ) );
					_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper001::Mapper001PgmRamWrite, this, uint16_t( I - 0x6000 ) );
				}
			}


			// ================
			// BANK-SELECT
			// ================
			// Control, bank swapping.
			uint32_t ui32Reg = ibIsSxROM ? 0xE000 : 0x10000;
			for ( uint32_t I = 0x8000; I < ui32Reg; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper001::Write_PGM_8000_FFFF, this, uint16_t( I ) );
				//_pbCpuBus->SetWriteFunc( uint16_t( I ), &CPpuBus::NoWrite, this, uint16_t( I ) );
			}


			// ================
			// MIRRORING
			// ================
			ApplyControllableMirrorMap( _pbPpuBus );
		}

		/**
		 * Called to inform the mapper of a reset.
		 **/
		virtual void									Reset() override {
			SaveBatteryRam( m_ui8PgmRam, sizeof( m_ui8PgmRam ) );
		}

		/**
		 * Gets the CHR RAM, for a debugger.
		 *
		 * \param _sSize Receives the size of the CHR RAM in bytes.
		 * \return Returns the CHR RAM.
		 */
		virtual uint8_t *								DebugChrRam( size_t &_sSize ) override {
			_sSize = m_vChrRam.size();
			return m_vChrRam.data();
		}

		/**
		 * Finds the PRG-ROM byte read by Read_PGM_8000_FFFF(), without reading it.
		 *
		 * \param _pfRead The read function.
		 * \param _ui16Parm1 The read function's second parameter.
		 * \param _sOffset Receives the offset into the PRG ROM.
		 * \return Returns true if _pfRead is Read_PGM_8000_FFFF() and the byte is in the PRG ROM.
		 */
		virtual bool									DebugResolvePrgRead( CCpuBus::PfReadFunc _pfRead, uint16_t _ui16Parm1, size_t &_sOffset ) const override {
			if ( _pfRead != &CMapper001::Read_PGM_8000_FFFF || !m_prRom ) { return false; }
			size_t sOffset;
			if ( !In32kMode_PGM() ) {
				if ( _ui16Parm1 >= (0xC000 - 0x8000) ) { sOffset = size_t( m_prPgmBank.ui8PgmBank[1] ) * PgmBankSize() + (_ui16Parm1 & 0x3FFF); }
				else { sOffset = size_t( m_prPgmBank.ui8PgmBank[0] ) * PgmBankSize() + _ui16Parm1; }
			}
			else { sOffset = size_t( m_prPgmBank.ui8PgmBank[0] >> 1 ) * (PgmBankSize() * 2) + _ui16Parm1; }
			if ( sOffset >= m_prRom->vPrgRom.size() ) { return false; }
			_sOffset = sOffset;
			return true;
		}

		/**
		 * Finds the CHR byte read by Read_CHR_0000_1FFF(), without reading it.
		 *
		 * \param _pfRead The read function.
		 * \param _ui16Parm1 The read function's second parameter.
		 * \param _sOffset Receives the offset into the CHR data (a copy of the CHR ROM, or the CHR RAM).
		 * \return Returns true if _pfRead is Read_CHR_0000_1FFF() and the byte is in the CHR data.
		 */
		virtual bool									DebugResolveChrRead( CPpuBus::PfReadFunc _pfRead, uint16_t _ui16Parm1, size_t &_sOffset ) const override {
			if ( _pfRead != &CMapper001::Read_CHR_0000_1FFF ) { return false; }
			size_t sOffset;
			if ( !In8kMode_CHR() ) {
				if ( _ui16Parm1 & (1 << 12) ) { sOffset = size_t( m_crChrBanks[1].ui8ChrBank ) * ChrBankSize() + (_ui16Parm1 & 0x0FFF); }
				else { sOffset = size_t( m_crChrBanks[0].ui8ChrBank ) * ChrBankSize() + _ui16Parm1; }
			}
			else { sOffset = size_t( m_crChrBanks[0].ui8ChrBank >> 1 ) * (ChrBankSize() * 2) + _ui16Parm1; }
			if ( sOffset >= m_vChrRam.size() ) { return false; }
			_sOffset = sOffset;
			return true;
		}

		/**
		 * Gets a value that changes whenever the banking state changes.
		 *
		 * \return Returns a hash of the banking state.
		 */
		virtual uint64_t								DebugBankHash() const override {
			uint64_t ui64Hash = CMapperBase::DebugBankHash();
			auto fMix = [&]( uint64_t _ui64Val ) {
				ui64Hash ^= _ui64Val;
				ui64Hash *= 0x100000001B3ULL;
			};
			fMix( m_ui8Control );
			fMix( m_prPgmBank.ui8PgmBank[0] );
			fMix( m_prPgmBank.ui8PgmBank[1] );
			for ( size_t I = 0; I < std::size( m_crChrBanks ); ++I ) {
				fMix( m_crChrBanks[I].ui8ChrBank );
				fMix( m_crChrBanks[I].ui8PgmRomBank );
			}
			return ui64Hash;
		}


	protected :
		// == Types.
		/** CHR registers. */
		struct LSN_CHR_REG {
			uint8_t										ui8ChrBank;
			uint8_t										ui8PgmRamBank;
			uint8_t										ui8PgmRomBank;
			bool										bPgmRamEnable;
		};

		/** PGM registers. */
		struct LSN_PGM_REG {
			uint8_t										ui8PgmBank[2];
			bool										bPgmRamEnable;
			bool										bBypassFixedBank;
		};


		// == Members.
		/** The last write cycle. */
		uint64_t										m_ui64LastWriteCycle = ~uint64_t( 0 );

		/** The PGM RAM size. */
		size_t											m_sPgmRamSize = 8 * 1024;
		/** The PGM RAM. */
		uint8_t											m_ui8PgmRam[32*1024];
		/** PGM-ROM outer banks. */
		uint8_t *										m_puiPgmRomOuterBanks[16];
		/** PGM-RAM outer banks. */
		uint8_t *										m_puiPgmRamOuterBanks[16];

		/** The Outer PGM-ROM size. */
		size_t											m_sOuterPgmRomSize = 256 * 1024;
		
		/** The CHR RAM size. */
		size_t											m_sChrRamSize = 8 * 1024;
		/** The CHR RAM. */
		std::vector<uint8_t>							m_vChrRam;

		/** The CHR banks. */
		LSN_CHR_REG										m_crChrBanks[2];
		/** The PGM bank. */
		LSN_PGM_REG										m_prPgmBank;
		/** The control register. */
		uint8_t											m_ui8Control;
		/** The load register. */
		uint8_t											m_ui8Load;
		/** The load count. */
		uint8_t											m_ui8LoadCnt;
		/** The last value written to the PRG bank register ($E000-$FFFF).  Control-register writes and reset writes re-apply it. */
		uint8_t											m_ui8PgmReg = 0;
		/** PGM RAM enabled. */
		bool											m_bRamEnabled;
		

		// == Functions.
		// ================
		// UTILITIES
		// ================
		/**
		 * Returns true if we are in 8-kilobyte mode (CHR).
		 * 
		 * \return Returns true if we are in 8-kilobyte mode.
		 **/
		inline bool										In8kMode_CHR() const {
			/*
			 *	Control (internal, $8000-$9FFF)
			 *	4bit0
			 *	-----
			 *	CPPMM
			 *	|||||
			 *	|||++- Mirroring (0: one-screen, lower bank; 1: one-screen, upper bank;
			 *	|||               2: vertical; 3: horizontal)
			 *	|++--- PRG ROM bank mode (0, 1: switch 32 KB at $8000, ignoring low bit of bank number;
			 *	|                         2: fix first bank at $8000 and switch 16 KB bank at $C000;
			 *	|                         3: fix last bank at $C000 and switch 16 KB bank at $8000)
			 *	+----- CHR ROM bank mode (0: switch 8 KB at a time; 1: switch two separate 4 KB banks)
			 */
			return (m_ui8Control & 0b10000) == 0;
		}

		/**
		 * Returns true if we are in 32-kilobyte mode (PGM).
		 * 
		 * \return Returns true if we are in 32-kilobyte mode.
		 **/
		inline bool										In32kMode_PGM() const {
			/*
			 *	Control (internal, $8000-$9FFF)
			 *	4bit0
			 *	-----
			 *	CPPMM
			 *	|||||
			 *	|||++- Mirroring (0: one-screen, lower bank; 1: one-screen, upper bank;
			 *	|||               2: vertical; 3: horizontal)
			 *	|++--- PRG ROM bank mode (0, 1: switch 32 KB at $8000, ignoring low bit of bank number;
			 *	|                         2: fix first bank at $8000 and switch 16 KB bank at $C000;
			 *	|                         3: fix last bank at $C000 and switch 16 KB bank at $8000)
			 *	+----- CHR ROM bank mode (0: switch 8 KB at a time; 1: switch two separate 4 KB banks)
			 */
			return (m_ui8Control & 0b01000) == 0;
		}

		/**
		 * Gets the status of RAM-enable.
		 *
		 * \return Returns the status of RAM-enable.
		 **/
		bool											GetRamEnabled() {
			// MMC1A has no PRG-RAM disable ($E000 bit 4 bypasses the fixed-bank logic instead).
			bool bEnabled = m_prRom->riInfo.ui16Chip == CDatabase::LSN_C_MMC1A || m_prPgmBank.bPgmRamEnable;
			if ( m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SNROM ) {
				/*
				 *  In order to enable PRG RAM on SNROM...
				 *	The bit in $E000 must be 0 (which the chip itself transforms into 5V)
				 *	The bit in $A000 must be 0 (which the chip keeps as 0)
				 *	The bit in $C000 must either be 0, or the bit in $8000 must specify 8k CHR banking
				 */
				return bEnabled &&
					(m_crChrBanks[1].bPgmRamEnable || In8kMode_CHR()) &&
					(m_crChrBanks[0].bPgmRamEnable);
			}
			// SOROM, SUROM, SXROM, and SZROM use bit 4 of the CHR registers to bank PRG ROM/RAM, not to disable PRG RAM.
			return bEnabled;
		}

		// ================
		// RAM
		// ================
		/**
		 * Reads from the PGM RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Mapper001PgmRamRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper001 * pmThis = reinterpret_cast<CMapper001 *>(_pvParm0);
			if ( pmThis->m_bRamEnabled ) {
				_ui8Ret = pmThis->m_ui8PgmRam[_ui16Parm1];
			}
		}

		/**
		 * Writes to the PGM RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Mapper001PgmRamWrite( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper001 * pmThis = reinterpret_cast<CMapper001 *>(_pvParm0);
			if ( pmThis->m_bRamEnabled ) {
				pmThis->m_ui8PgmRam[_ui16Parm1] = _ui8Val;
			}
		}

		/**
		 * Reads from the PGM RAM with bank-switching.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Mapper001PgmRamRead_OB( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper001 * pmThis = reinterpret_cast<CMapper001 *>(_pvParm0);
			if ( pmThis->m_bRamEnabled ) {
				if ( pmThis->In8kMode_CHR() ) {
					size_t sIdx = pmThis->m_crChrBanks[0].ui8PgmRamBank;
					_ui8Ret = pmThis->m_puiPgmRamOuterBanks[sIdx][_ui16Parm1];
				}
				else {
					auto sIdx = (pmThis->m_pbPpuBus->LastBusAddress() >> 12) & 1;
					_ui8Ret = pmThis->m_puiPgmRamOuterBanks[pmThis->m_crChrBanks[sIdx].ui8PgmRamBank][_ui16Parm1];
				}
			}
		}

		/**
		 * Writes to the PGM RAM with bank-switching.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Mapper001PgmRamWrite_OB( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper001 * pmThis = reinterpret_cast<CMapper001 *>(_pvParm0);
			if ( pmThis->m_bRamEnabled ) {
				if ( pmThis->In8kMode_CHR() ) {
					size_t sIdx = pmThis->m_crChrBanks[0].ui8PgmRamBank;
					pmThis->m_puiPgmRamOuterBanks[sIdx][_ui16Parm1] = _ui8Val;
				}
				else {
					auto sIdx = (pmThis->m_pbPpuBus->LastBusAddress() >> 12) & 1;
					pmThis->m_puiPgmRamOuterBanks[pmThis->m_crChrBanks[sIdx].ui8PgmRamBank][_ui16Parm1] = _ui8Val;
				}
			}
		}

		// ================
		// CPU
		// ================
		/**
		 * Handles reads fromm 0x8000-0xFFFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read_PGM_8000_FFFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper001 * pmThis = reinterpret_cast<CMapper001 *>(_pvParm0);
			if ( !pmThis->In32kMode_PGM() ) {
				// 16-kilobyte chunks.
				if ( _ui16Parm1 >= (0xC000 - 0x8000) ) {
					// Hi chunk.
					size_t sBnk = pmThis->m_prPgmBank.ui8PgmBank[1];
					_ui8Ret = pmThis->m_prRom->vPrgRom.data()[sBnk*PgmBankSize()+(_ui16Parm1&0x3FFF)];
				}
				else {
					// Lo chunk.
					size_t sBnk = pmThis->m_prPgmBank.ui8PgmBank[0];
					_ui8Ret = pmThis->m_prRom->vPrgRom.data()[sBnk*PgmBankSize()+(_ui16Parm1/*&0x3FFF*/)];
				}
			}
			else {
				// 32 kikobytes.
				size_t sBnk = pmThis->m_prPgmBank.ui8PgmBank[0] >> 1;
				_ui8Ret = pmThis->m_prRom->vPrgRom.data()[sBnk*(PgmBankSize()*2)+(_ui16Parm1/*&0x7FFF*/)];
			}
		}

		/**
		 * Handles reads fromm 0x8000-0xFFFF with an outer bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read_PGM_8000_FFFF_OB( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper001 * pmThis = reinterpret_cast<CMapper001 *>(_pvParm0);
			
			
			uint8_t * pui8Outer;
			if ( pmThis->In8kMode_CHR() ) {
				pui8Outer = pmThis->m_puiPgmRomOuterBanks[pmThis->m_crChrBanks[0].ui8PgmRomBank];
			}
			else {
				size_t sOuterBankIdx = (pmThis->m_pbPpuBus->LastBusAddress() >> 12) & 1;
				pui8Outer = pmThis->m_puiPgmRomOuterBanks[pmThis->m_crChrBanks[sOuterBankIdx].ui8PgmRomBank];
			}

			if ( !pmThis->In32kMode_PGM() ) {
				// 16-kilobyte chunks.
				if ( _ui16Parm1 >= (0xC000 - 0x8000) ) {
					// Hi chunk.
					size_t sBnk = pmThis->m_prPgmBank.ui8PgmBank[1];
					_ui8Ret = pui8Outer[sBnk*PgmBankSize()+(_ui16Parm1&0x3FFF)];
				}
				else {
					// Lo chunk.
					size_t sBnk = pmThis->m_prPgmBank.ui8PgmBank[0];
					_ui8Ret = pui8Outer[sBnk*PgmBankSize()+(_ui16Parm1/*&0x3FFF*/)];
				}
			}
			else {
				// 32 kikobytes.
				size_t sBnk = pmThis->m_prPgmBank.ui8PgmBank[0] >> 1;
				_ui8Ret = pui8Outer[sBnk*(PgmBankSize()*2)+(_ui16Parm1/*&0x7FFF*/)];
			}
		}

		/**
		 * Handles writes to 0x8000-0xFFFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write_PGM_8000_FFFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper001 * pmThis = reinterpret_cast<CMapper001 *>(_pvParm0);

			/*if ( _ui16Parm1 == 0xDFFF ) {
				volatile int gjhg  = 0;
			}*/

			uint64_t ui64Cycle = pmThis->m_pcbCpu->GetCycleCount();
			//if ( pmThis->m_ui64LastWriteCycle + 1 == ui64Cycle ) {
			if ( (ui64Cycle - pmThis->m_ui64LastWriteCycle) <= 1 && !(_ui8Val & 0x80) ) {
				if ( !(_ui8Val & 0x80) ) { pmThis->m_ui64LastWriteCycle = ui64Cycle; return; }
			}
			pmThis->m_ui64LastWriteCycle = ui64Cycle;

			/*
			 *	7  bit  0
			 *	---- ----
			 *	Rxxx xxxD
			 *	|       |
			 *	|       +- Data bit to be shifted into shift register, LSB first
			 *	+--------- A write with bit set will reset shift register
			 *				and write Control with (Control OR $0C), 
			 *				locking PRG ROM at $C000-$FFFF to the last bank.
			 */
			if ( _ui8Val & 0x80 ) {
				pmThis->m_ui8Load = 0x00;
				pmThis->m_ui8LoadCnt = 0;
				pmThis->m_ui8Control = pmThis->m_ui8Control | 0x0C;
				pmThis->UpdatePgm();
				return;
			}
			++pmThis->m_ui8LoadCnt;
			pmThis->m_ui8Load = (pmThis->m_ui8Load >> 1) | ((_ui8Val & 1) << 4);
			if ( pmThis->m_ui8LoadCnt == 5 ) {
				// Determine the target of the write.
				if ( _ui16Parm1 >= 0x8000 && _ui16Parm1 < 0xA000 ) {
					/*
					 *	Control (internal, $8000-$9FFF)
					 *	4bit0
					 *	-----
					 *	CPPMM
					 *	|||||
					 *	|||++- Mirroring (0: one-screen, lower bank; 1: one-screen, upper bank;
					 *	|||               2: vertical; 3: horizontal)
					 *	|++--- PRG ROM bank mode (0, 1: switch 32 KB at $8000, ignoring low bit of bank number;
					 *	|                         2: fix first bank at $8000 and switch 16 KB bank at $C000;
					 *	|                         3: fix last bank at $C000 and switch 16 KB bank at $8000)
					 *	+----- CHR ROM bank mode (0: switch 8 KB at a time; 1: switch two separate 4 KB banks)
					 */
					pmThis->m_ui8Control = pmThis->m_ui8Load & 0b11111;
					pmThis->m_bRamEnabled = pmThis->GetRamEnabled();
					switch ( pmThis->m_ui8Control & 0b11 ) {
						case 0 : {
							pmThis->m_mmMirror = LSN_MM_1_SCREEN_A;
							//::OutputDebugStringA( "**** LSN_MM_1_SCREEN_A\r\n" );
							break;
						}
						case 1 : {
							pmThis->m_mmMirror = LSN_MM_1_SCREEN_B;
							//::OutputDebugStringA( "**** LSN_MM_1_SCREEN_B\r\n" );
							break;
						}
						case 2 : {
							pmThis->m_mmMirror = LSN_MM_VERTICAL;
							//::OutputDebugStringA( "**** LSN_MM_VERTICAL\r\n" );
							break;
						}
						case 3 : {
							pmThis->m_mmMirror = LSN_MM_HORIZONTAL;
							//::OutputDebugStringA( "**** LSN_MM_HORIZONTAL\r\n" );
							break;
						}
					}
					// The PRG bank mode may have changed.
					pmThis->UpdatePgm();
				}
				else if ( _ui16Parm1 >= 0xA000 && _ui16Parm1 < 0xC000 ) {
					switch ( pmThis->m_prRom->riInfo.ui16PcbClass ) {
						case CDatabase::LSN_PC_SNROM : {
							/*
							 *	4bit0
							 *	-----
							 *	ExxxC
							 *	|   |
							 *	|   +- Select 4 KB CHR-RAM bank at PPU $0000 (ignored in 8 KB mode)
							 *	+----- PRG-RAM disable (0: enable, 1: open bus) 
							 */
							pmThis->m_crChrBanks[0].ui8ChrBank = GetBank( pmThis->m_ui8Load & 0b00001, pmThis->m_vChrRam.size(), ChrBankSize() );
							pmThis->m_crChrBanks[0].bPgmRamEnable = !(pmThis->m_ui8Load >> 4);
							pmThis->m_bRamEnabled = pmThis->GetRamEnabled();
							break;
						}
						case CDatabase::LSN_PC_SOROM : {} LSN_FALLTHROUGH
						case CDatabase::LSN_PC_SUROM : {} LSN_FALLTHROUGH
						case CDatabase::LSN_PC_SXROM : {
							/*
							 *	4bit0
							 *	-----
							 *	PSSxC
							 *	||| |
							 *	||| +- Select 4 KB CHR-RAM bank at PPU $0000 (ignored in 8 KB mode)
							 *	|++--- Select 8 KB PRG-RAM bank
							 *	+----- Select 256 KB PRG-ROM bank
							 */
							pmThis->m_crChrBanks[0].ui8ChrBank = GetBank( pmThis->m_ui8Load & 0b00001, pmThis->m_vChrRam.size(), ChrBankSize() );
							// The SOROM board only implements the upper S bit, while the SUROM board only implements the P bit. For SXROM, the upper S (bit 3) selects the SRAM's A14, and the lower S (bit 2) selects A13
							if ( pmThis->m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SOROM ) {
								pmThis->m_crChrBanks[0].ui8PgmRamBank = GetBank( (pmThis->m_ui8Load >> 3) & 0b00001, pmThis->m_sPgmRamSize, PgmRamBankSize() );
							}
							else {
								pmThis->m_crChrBanks[0].ui8PgmRamBank = GetBank( (pmThis->m_ui8Load >> 2) & 0b00011, pmThis->m_sPgmRamSize, PgmRamBankSize() );
							}
							pmThis->m_crChrBanks[0].ui8PgmRomBank = GetBank( (pmThis->m_ui8Load >> 4) & 0b0001, pmThis->m_sOuterPgmRomSize, 256 * 1024 );
							break;
						}
						case CDatabase::LSN_PC_SZROM : {
							/*
							 *	4bit0
							 *	-----
							 *	RCCCC
							 *	|||||
							 *	|++++- Select 4 KB CHR-ROM bank at PPU $0000 (low bit ignored in 8 KB mode)
							 *	+----- Select 8 KB PRG-RAM bank
							 */
							pmThis->m_crChrBanks[0].ui8ChrBank = GetBank( pmThis->m_ui8Load & 0b01111, pmThis->m_vChrRam.size(), ChrBankSize() );
							pmThis->m_crChrBanks[0].ui8PgmRamBank = GetBank( ((pmThis->m_ui8Load >> 4) & 0b00001), pmThis->m_sPgmRamSize, PgmRamBankSize() );
							break;
						}
						default : {
							/*
							 *	CHR bank 0 (internal, $A000-$BFFF)
							 *	4bit0
							 *	-----
							 *	CCCCC
							 *	|||||
							 *	+++++- Select 4 KB or 8 KB CHR bank at PPU $0000 (low bit ignored in 8 KB mode)
							 */
							pmThis->m_crChrBanks[0].ui8ChrBank = GetBank( pmThis->m_ui8Load & 0b11111, pmThis->m_vChrRam.size(), ChrBankSize() );
							// Without a database entry, a board with more than 256 KB of PRG ROM is SUROM/SXROM: bit 4 selects the 256 KB PRG-ROM bank.
							pmThis->m_crChrBanks[0].ui8PgmRomBank = GetBank( (pmThis->m_ui8Load >> 4) & 0b0001, pmThis->m_sOuterPgmRomSize, 256 * 1024 );
						}
					}
				}
				else if ( _ui16Parm1 >= 0xC000 && _ui16Parm1 < 0xE000 ) {
					switch ( pmThis->m_prRom->riInfo.ui16PcbClass ) {
						case CDatabase::LSN_PC_SNROM : {
							/*
							 *	4bit0
							 *	-----
							 *	ExxxC
							 *	|   |
							 *	|   +- Select 4 KB CHR-RAM bank at PPU $0000 (ignored in 8 KB mode)
							 *	+----- PRG-RAM disable (0: enable, 1: open bus) 
							 */
							pmThis->m_crChrBanks[1].ui8ChrBank = GetBank( pmThis->m_ui8Load & 0b00001, pmThis->m_vChrRam.size(), ChrBankSize() );
							pmThis->m_crChrBanks[1].bPgmRamEnable = !(pmThis->m_ui8Load >> 4);
							pmThis->m_bRamEnabled = pmThis->GetRamEnabled();
							break;
						}
						case CDatabase::LSN_PC_SOROM : {} LSN_FALLTHROUGH
						case CDatabase::LSN_PC_SUROM : {} LSN_FALLTHROUGH
						case CDatabase::LSN_PC_SXROM : {
							/*
							 *	4bit0
							 *	-----
							 *	PSSxC
							 *	||| |
							 *	||| +- Select 4 KB CHR-RAM bank at PPU $1000 (ignored in 8 KB mode)
							 *	|++--- Select 8 KB PRG-RAM bank (ignored in 8 KB mode)
							 *	+----- Select 256 KB PRG-ROM bank (ignored in 8 KB mode)
							 */
							pmThis->m_crChrBanks[1].ui8ChrBank = GetBank( pmThis->m_ui8Load & 0b00001, pmThis->m_vChrRam.size(), ChrBankSize() );
							// The SOROM board only implements the upper S bit, while the SUROM board only implements the P bit. For SXROM, the upper S (bit 3) selects the SRAM's A14, and the lower S (bit 2) selects A13
							if ( pmThis->m_prRom->riInfo.ui16PcbClass == CDatabase::LSN_PC_SOROM ) {
								pmThis->m_crChrBanks[1].ui8PgmRamBank = GetBank( (pmThis->m_ui8Load >> 3) & 0b00001, pmThis->m_sPgmRamSize, PgmRamBankSize() );
							}
							else {
								pmThis->m_crChrBanks[1].ui8PgmRamBank = GetBank( (pmThis->m_ui8Load >> 2) & 0b00011, pmThis->m_sPgmRamSize, PgmRamBankSize() );
							}
							pmThis->m_crChrBanks[1].ui8PgmRomBank = GetBank( (pmThis->m_ui8Load >> 4) & 0b0001, pmThis->m_sOuterPgmRomSize, 256 * 1024 );
							break;
						}
						case CDatabase::LSN_PC_SZROM : {
							/*
							 *	4bit0
							 *	-----
							 *	RCCCC
							 *	|||||
							 *	|++++- Select 4 KB CHR-ROM bank at PPU $1000 (ignored in 8 KB mode)
							 *	+----- Select 8 KB PRG-RAM bank (ignored in 8 KB mode)
							 */
							pmThis->m_crChrBanks[1].ui8ChrBank = GetBank( pmThis->m_ui8Load & 0b01111, pmThis->m_vChrRam.size(), ChrBankSize() );
							pmThis->m_crChrBanks[1].ui8PgmRamBank = GetBank( (pmThis->m_ui8Load >> 4) & 0b00001, pmThis->m_sPgmRamSize, PgmRamBankSize() );
							break;
						}
						default : {
							/*
							 *	CHR bank 1 (internal, $C000-$DFFF)
							 *	4bit0
							 *	-----
							 *	CCCCC
							 *	|||||
							 *	+++++- Select 4 KB CHR bank at PPU $1000 (ignored in 8 KB mode)
							 */
							pmThis->m_crChrBanks[1].ui8ChrBank = GetBank( pmThis->m_ui8Load & 0b11111, pmThis->m_vChrRam.size(), ChrBankSize() );
							// Without a database entry, a board with more than 256 KB of PRG ROM is SUROM/SXROM: bit 4 selects the 256 KB PRG-ROM bank.
							pmThis->m_crChrBanks[1].ui8PgmRomBank = GetBank( (pmThis->m_ui8Load >> 4) & 0b0001, pmThis->m_sOuterPgmRomSize, 256 * 1024 );
						}
					}
				}
				else if ( _ui16Parm1 >= 0xE000 /*&& _ui16Parm1 < 0x10000*/ ) {
					/*
					 *	PRG bank (internal, $E000-$FFFF)
					 *	4bit0
					 *	-----
					 *	RPPPP
					 *	|||||
					 *	|++++- Select 16 KB PRG ROM bank (low bit ignored in 32 KB mode)
					 *	+----- MMC1B and later: PRG RAM chip enable (0: enabled; 1: disabled; ignored on MMC1A)
					 *		   MMC1A: Bit 3 bypasses fixed bank logic in 16K mode (0: affected; 1: bypassed)
					 */
					pmThis->m_ui8PgmReg = pmThis->m_ui8Load;
					pmThis->m_prPgmBank.bPgmRamEnable = !(pmThis->m_ui8Load & 0b10000);
					pmThis->m_bRamEnabled = pmThis->GetRamEnabled();
					pmThis->UpdatePgm();
				}

				pmThis->m_ui8Load = pmThis->m_ui8LoadCnt = 0;
			}
		}

		/**
		 * Updates the PGM banks from the PRG bank register (m_ui8PgmReg) and the current PRG bank mode.
		 **/
		void											UpdatePgm() {
			uint8_t ui8Val;
			if ( m_prRom->riInfo.ui16Chip == CDatabase::LSN_C_MMC1A ) {
				m_prPgmBank.bBypassFixedBank = !(m_ui8PgmReg & 0b10000);
				//ui8Val = (m_ui8PgmReg & 0b00111);
				ui8Val = (m_ui8PgmReg & 0b01111);
			}
			else {
				ui8Val = (m_ui8PgmReg & 0b01111);
			}
			uint8_t ui8PgmMode = (m_ui8Control >> 2) & 0b11;
			switch ( ui8PgmMode ) {
				// 0, 1: switch 32 KB at $8000, ignoring low bit of bank number;
				case 1 : {} LSN_FALLTHROUGH
				case 0 : {
					m_prPgmBank.ui8PgmBank[0] = GetBank( ui8Val, std::min<size_t>( 256 * 1024, m_prRom->vPrgRom.size() ), PgmBankSize() );
					break;
				}
				// 2: fix first bank at $8000 and switch 16 KB bank at $C000;
				case 2 : {
					m_prPgmBank.ui8PgmBank[0] = 0;
					m_prPgmBank.ui8PgmBank[1] = GetBank( ui8Val, std::min<size_t>( 256 * 1024, m_prRom->vPrgRom.size() ), PgmBankSize() );
					break;
				}
				// 3: fix last bank at $C000 and switch 16 KB bank at $8000)
				case 3 : {
					m_prPgmBank.ui8PgmBank[0] = GetBank( ui8Val, std::min<size_t>( 256 * 1024, m_prRom->vPrgRom.size() ), PgmBankSize() );
					m_prPgmBank.ui8PgmBank[1] = GetBank( -1, std::min<size_t>( 256 * 1024, m_prRom->vPrgRom.size() ), PgmBankSize() );
					break;
				}
			}
		}

		// ================
		// PPU
		// ================
		/**
		 * Handles CHR reads from 0x0000-0x1FFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read_CHR_0000_1FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper001 * pmThis = reinterpret_cast<CMapper001 *>(_pvParm0);
			if ( !pmThis->In8kMode_CHR() ) {
				// 4-kilobyte chunks.
				if ( _ui16Parm1 & (1 << 12) ) {									// Same result, slightly faster.
				//if ( pmThis->m_pbPpuBus->LastBusAddress() & (1 << 12) ) {		// Strictly accurate.
					// Hi chunk.
					size_t sBnk = pmThis->m_crChrBanks[1].ui8ChrBank;
					_ui8Ret = pmThis->m_vChrRam.data()[sBnk*ChrBankSize()+(_ui16Parm1&0x0FFF)];
				}
				else {
					// Lo chunk.
					size_t sBnk = pmThis->m_crChrBanks[0].ui8ChrBank;
					_ui8Ret = pmThis->m_vChrRam.data()[sBnk*ChrBankSize()+(_ui16Parm1/*&0x0FFF*/)];
				}
			}
			else {
				// 8 kilobytes.
				size_t sBnk = pmThis->m_crChrBanks[0].ui8ChrBank >> 1;
				_ui8Ret = pmThis->m_vChrRam.data()[sBnk*(ChrBankSize()*2)+(_ui16Parm1/*&0x1FFF*/)];
			}
		}

		/**
		 * Handles CHR writes to 0x0000-0x1FFF.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write_CHR_0000_1FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper001 * pmThis = reinterpret_cast<CMapper001 *>(_pvParm0);
			if ( !pmThis->In8kMode_CHR() ) {
				// 4-kilobyte chunks.
				if ( _ui16Parm1 & (1 << 12) ) {									// Same result, slightly faster.
				//if ( pmThis->m_pbPpuBus->LastBusAddress() & (1 << 12) ) {		// Strictly accurate.
					// Hi chunk.
					size_t sBnk = pmThis->m_crChrBanks[1].ui8ChrBank;
					pmThis->m_vChrRam.data()[sBnk*ChrBankSize()+(_ui16Parm1&0x0FFF)] = _ui8Val;
				}
				else {
					// Lo chunk.
					size_t sBnk = pmThis->m_crChrBanks[0].ui8ChrBank;
					pmThis->m_vChrRam.data()[sBnk*ChrBankSize()+(_ui16Parm1/*&0x0FFF*/)] = _ui8Val;
				}
			}
			else {
				// 8 kilobytes.
				size_t sBnk = pmThis->m_crChrBanks[0].ui8ChrBank >> 1;
				pmThis->m_vChrRam.data()[sBnk*(ChrBankSize()*2)+(_ui16Parm1/*&0x1FFF*/)] = _ui8Val;
			}
		}
	};

}	// namespace lsn

