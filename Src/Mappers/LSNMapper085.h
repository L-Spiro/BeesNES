/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Mapper 085 implementation.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNAudioVrc7.h"
#include "LSNMapperBase.h"

namespace lsn {

	/**
	 * Class CMapper085
	 * \brief Mapper 085 implementation.
	 *
	 * Description: Mapper 085 implementation.
	 */
	class CMapper085 : public CMapperBase {
	public :
		CMapper085() {
		}
		virtual ~CMapper085() {
			SaveBatteryRam( m_ui8Wram, sizeof( m_ui8Wram ) );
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
		static constexpr uint16_t						ChrBankSize() { return 1 * 1024; }

		/**
		 * Initializes the mapper with the ROM data.  This is usually to allow the mapper to extract information such as the number of banks it has, as well as make copies of any data it needs to run.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 * \param _ppbPpuBase A pointer to the PPU.
		 * \param _piInter A pointer to the interrupt handler.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) {
			CMapperBase::InitWithRom( _rRom, _pcbCpuBase, _ppbPpuBase, _piInter, _pbPpuBus );
			SanitizeRegs<PgmBankSize(), ChrBankSize()>();
			switch ( m_prRom->riInfo.bNes20 ? m_prRom->riInfo.ui16SubMapper : 0 ) {
				case 1 : {
					m_ui16SelectMask = 0x0008;
					break;
				}
				case 2 : {
					m_ui16SelectMask = 0x0010;
					break;
				}
				default : {
					m_ui16SelectMask = 0x0018;
				}
			}
			m_ui8Control = 0;
			m_aAudio.SetReset( false );
			m_aAudio.Reset();
			SetPgmBank<0, PgmBankSize()>( 0 );
			SetPgmBank<1, PgmBankSize()>( 0 );
			SetPgmBank<2, PgmBankSize()>( 0 );
			SetPgmBank<3, PgmBankSize()>( -1 );
			for ( uint16_t I = 0; I < 8; ++I ) {
				SetChrBank<ChrBankSize()>( I, 0 );
				m_ui8ChrRamBanks[I] = 0;
			}
			m_vChrRam.clear();
			if ( !m_prRom->vChrRom.size() ) {
				size_t sSize = size_t( std::max( 0, m_prRom->i32ChrRamSize ) ) + size_t( std::max( 0, m_prRom->i32SaveChrRamSize ) );
				sSize = std::max<size_t>( sSize, 8 * 1024 );
				sSize = (sSize + ChrBankSize() - 1) / ChrBankSize() * ChrBankSize();
				m_vChrRam.resize( sSize );
			}
			LoadBatteryRam( m_ui8Wram, sizeof( m_ui8Wram ) );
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
			for ( uint32_t I = 0xE000; I < 0x10000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<3, PgmBankSize()>, this, uint16_t( I - 0xE000 ) );
			}


			// ================
			// SWAPPABLE BANKS
			// ================
			// CPU.
			for ( uint32_t I = 0x8000; I < 0xA000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<0, PgmBankSize()>, this, uint16_t( I - 0x8000 ) );
			}
			for ( uint32_t I = 0xA000; I < 0xC000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<1, PgmBankSize()>, this, uint16_t( I - 0xA000 ) );
			}
			for ( uint32_t I = 0xC000; I < 0xE000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::PgmBankRead<2, PgmBankSize()>, this, uint16_t( I - 0xC000 ) );
			}
			// PPU.
			if ( m_prRom->vChrRom.size() ) {
				for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
					switch ( I >> 10 ) {
						case 0 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<0, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 1 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<1, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 2 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<2, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 3 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<3, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 4 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<4, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 5 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<5, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 6 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<6, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
						case 7 : { _pbPpuBus->SetReadFunc( uint16_t( I ), &CMapperBase::ChrBankRead<7, ChrBankSize()>, this, uint16_t( I & 0x3FF ) ); break; }
					}
				}
			}
			else {
				for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
					_pbPpuBus->SetReadFunc( uint16_t( I ), &CMapper085::ReadChrRam, this, uint16_t( I ) );
					_pbPpuBus->SetWriteFunc( uint16_t( I ), &CMapper085::WriteChrRam, this, uint16_t( I ) );
				}
			}
			// RAM.
			for ( uint32_t I = 0x6000; I < 0x8000; ++I ) {
				_pbCpuBus->SetReadFunc( uint16_t( I ), &CMapper085::ReadWram_6000_7FFF, this, uint16_t( I - 0x6000 ) );
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper085::WriteWram_6000_7FFF, this, uint16_t( I - 0x6000 ) );
			}


			// ================
			// BANK-SELECT
			// ================
			for ( uint32_t I = 0x8000; I < 0x10000; ++I ) {
				_pbCpuBus->SetWriteFunc( uint16_t( I ), &CMapper085::WriteRegister, this, uint16_t( I ) );
			}


			// ================
			// MIRRORING
			// ================
			ApplyControllableMirrorMap( _pbPpuBus );
		}

		/**
		 * Called to inform the mapper of a reset.
		 */
		virtual void									Reset() override {
			SaveBatteryRam( m_ui8Wram, sizeof( m_ui8Wram ) );
		}

		/**
		 * Ticks with the CPU.
		 */
		virtual void									Tick() {
			m_viIrq.Tick( m_pInterruptable );
			m_aAudio.Tick();
		}

		/**
		 * Gets the extended audio sample.
		 *
		 * \param _fApuSample The APU sample to mix with the extended-audio sample.
		 * \return Returns the mixed sample.
		 */
		virtual float									GetExtAudio( float _fApuSample ) {
			return m_aAudio.Sample() + _fApuSample;
		}

		/**
		 * Gets the CHR RAM, for a debugger.
		 *
		 * \param _sSize Receives the size of the CHR RAM in bytes.
		 * \return Returns the CHR RAM.
		 */
		virtual uint8_t *								DebugChrRam( size_t &_sSize ) override {
			if ( m_vChrRam.empty() ) { return CMapperBase::DebugChrRam( _sSize ); }
			_sSize = m_vChrRam.size();
			return m_vChrRam.data();
		}


	protected :
		// == Members.
		CAudioVrc7										m_aAudio;										/**< The FM synthesizer. */
		CVrcIrq											m_viIrq;										/**< The VRC IRQ counter. */
		std::vector<uint8_t>							m_vChrRam;										/**< The CHR RAM (when there is no CHR ROM). */
		uint8_t											m_ui8Wram[8*1024] = {};							/**< The 8 KiB PRG RAM. */
		uint8_t											m_ui8ChrRamBanks[8] = {};						/**< The 1 KiB CHR banks, applied to CHR RAM. */
		uint16_t										m_ui16SelectMask = 0x0018;						/**< The address line(s) that select the second register of each pair: A3 (VRC7b), A4 (VRC7a), or either. */
		uint8_t											m_ui8Control = 0;								/**< $E000: bit 7 = PRG RAM enable, bit 6 = mute expansion audio, bits 1-0 = mirroring. */


		// == Functions.
		/**
		 * Reads PRG RAM ($6000-$7FFF, open bus while disabled).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadWram_6000_7FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper085 * pmThis = reinterpret_cast<CMapper085 *>(_pvParm0);
			if ( pmThis->m_ui8Control & 0b10000000 ) {
				_ui8Ret = pmThis->m_ui8Wram[_ui16Parm1];
			}
		}

		/**
		 * Writes PRG RAM ($6000-$7FFF, ignored while disabled).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteWram_6000_7FFF( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper085 * pmThis = reinterpret_cast<CMapper085 *>(_pvParm0);
			if ( pmThis->m_ui8Control & 0b10000000 ) {
				pmThis->m_ui8Wram[_ui16Parm1] = _ui8Val;
			}
		}

		/**
		 * Gets the offset into CHR RAM of a PPU address ($0000-$1FFF), using the 1 KiB CHR banks.
		 *
		 * \param _ui16Addr The PPU address.
		 * \return Returns the offset into m_vChrRam.
		 */
		inline size_t									ChrRamOffset( uint16_t _ui16Addr ) const {
			const size_t sBanks = m_vChrRam.size() / ChrBankSize();
			return (size_t( m_ui8ChrRamBanks[(_ui16Addr>>10)&7] ) % sBanks) * ChrBankSize() + (_ui16Addr & 0x3FF);
		}

		/**
		 * Reads CHR RAM ($0000-$1FFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ReadChrRam( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapper085 * pmThis = reinterpret_cast<CMapper085 *>(_pvParm0);
			_ui8Ret = pmThis->m_vChrRam[pmThis->ChrRamOffset( _ui16Parm1 )];
		}

		/**
		 * Writes CHR RAM ($0000-$1FFF).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteChrRam( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper085 * pmThis = reinterpret_cast<CMapper085 *>(_pvParm0);
			pmThis->m_vChrRam[pmThis->ChrRamOffset( _ui16Parm1 )] = _ui8Val;
		}

		/**
		 * Writes the VRC7 registers ($8000-$FFFF).  The second register of each pair is selected by A4 (VRC7a), A3 (VRC7b), or either.  The audio ports
		 *	($9010 and $9030) are decoded by A4 and A5 on both variants.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						WriteRegister( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapper085 * pmThis = reinterpret_cast<CMapper085 *>(_pvParm0);
			const bool bSecond = (_ui16Parm1 & pmThis->m_ui16SelectMask) != 0;
			switch ( _ui16Parm1 & 0xF000 ) {
				case 0x8000 : {
					if ( bSecond ) {
						pmThis->SetPgmBank<1, PgmBankSize()>( _ui8Val & 0x3F );
					}
					else {
						pmThis->SetPgmBank<0, PgmBankSize()>( _ui8Val & 0x3F );
					}
					break;
				}
				case 0x9000 : {
					if ( _ui16Parm1 & 0x0010 ) {
						if ( _ui16Parm1 & 0x0020 ) {
							pmThis->m_aAudio.WriteData( _ui8Val );
						}
						else {
							pmThis->m_aAudio.WriteAddress( _ui8Val );
						}
					}
					else if ( !bSecond ) {
						pmThis->SetPgmBank<2, PgmBankSize()>( _ui8Val & 0x3F );
					}
					break;
				}
				case 0xA000 : {}
				case 0xB000 : {}
				case 0xC000 : {}
				case 0xD000 : {
					const uint16_t ui16Bank = uint16_t( (((_ui16Parm1 >> 12) - 0xA) << 1) | (bSecond ? 1 : 0) );
					pmThis->SetChrBank<ChrBankSize()>( ui16Bank, _ui8Val );
					pmThis->m_ui8ChrRamBanks[ui16Bank] = _ui8Val;
					break;
				}
				case 0xE000 : {
					if ( bSecond ) {
						pmThis->m_viIrq.SetLatch( _ui8Val );
					}
					else {
						pmThis->m_ui8Control = _ui8Val;
						pmThis->m_aAudio.SetReset( (_ui8Val & 0b01000000) != 0 );
						switch ( _ui8Val & 0b11 ) {
							case 0 : {
								pmThis->m_mmMirror = LSN_MM_VERTICAL;
								break;
							}
							case 1 : {
								pmThis->m_mmMirror = LSN_MM_HORIZONTAL;
								break;
							}
							case 2 : {
								pmThis->m_mmMirror = LSN_MM_1_SCREEN_A;
								break;
							}
							default : {
								pmThis->m_mmMirror = LSN_MM_1_SCREEN_B;
							}
						}
					}
					break;
				}
				case 0xF000 : {
					if ( bSecond ) {
						pmThis->m_viIrq.AcknowledgeIrq( pmThis->m_pInterruptable );
					}
					else {
						pmThis->m_viIrq.SetControl( _ui8Val, pmThis->m_pInterruptable );
					}
					break;
				}
				default : {}
			}
		}
	};

}	// namespace lsn
