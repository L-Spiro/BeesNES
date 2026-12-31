/**
 * Copyright L. Spiro 2022
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: A base class for all mappers.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "../Bus/LSNBus.h"
#include "../Cpu/LSNCpuBase.h"
#include "../File/LSNStdFile.h"
#include "../Ppu/LSNPpuBase.h"
#include "../Roms/LSNRom.h"
#include "../System/LSNBussable.h"
#include "../System/LSNInterruptable.h"

#include <filesystem>

namespace lsn {

	/**
	 * Class CMapperBase
	 * \brief A base class for all mappers.
	 *
	 * Description: A base class for all mappers.
	 */
	class CMapperBase {
	public :
		CMapperBase() :
			m_ui8PgmBank( m_ui8PgmBanks[0] ),
			m_ui8ChrBank( m_ui8ChrBanks[0] ) {
		}
		virtual ~CMapperBase() {
		}


		// == Types.
		/**
		 * Class CVrcIrq
		 * \brief The VRC IRQ handler.
		 *
		 * Description: The VRC IRQ handler.
		 */
		class CVrcIrq {
		public :
			CVrcIrq() {
			}
			~CVrcIrq() {
			}


			// == Functions.
			/**
			 * Sets the low 4 bits of the latch.
			 * 
			 * \param _ui8Val The low 4 bits to set as the low 4 bits of the latch (reload) value.
			 **/
			inline void									SetLatch_Lo4( uint8_t _ui8Val ) {
				m_ui8Reload = (m_ui8Reload & 0xF0) | (_ui8Val & 0x0F);
			}

			/**
			 * Sets the high 4 bits of the latch.
			 * 
			 * \param _ui8Val The high 4 bits to set as the low 4 bits of the latch (reload) value.
			 **/
			inline void									SetLatch_Hi4( uint8_t _ui8Val ) {
				m_ui8Reload = (m_ui8Reload & 0x0F) | ((_ui8Val & 0x0F) << 4);
			}

			/**
			 * Sets the latch.
			 * 
			 * \param _ui8Val The value  to set as the latch (reload) value.
			 **/
			inline void									SetLatch( uint8_t _ui8Val ) {
				m_ui8Reload = _ui8Val;
			}

			/**
			 * Sets the control register.
			 * 
			 * \param _ui8Val The heigh 4 bits to set as the low 4 bits of the latch (reload) value.
			 * \param _pcbCpu A pointer to the CPU.
			 **/
			inline void									SetControl( uint8_t _ui8Val, CInterruptable * _piCpu ) {
				m_ui8Control = _ui8Val;

				m_i16Prescaler = 341;
				_piCpu->ClearIrq( LSN_IS_MAPPER );
				if ( _ui8Val & 0b00000010 ) {	// E.
					m_ui8Counter = m_ui8Reload;
				}
			}

			/**
			 * Acknowledges IRQ's.
			 * 
			 * \param _piCpu The IRQ handler.
			 **/
			inline void									AcknowledgeIrq( CInterruptable * _piCpu ) {
				_piCpu->ClearIrq( LSN_IS_MAPPER );
				m_ui8Control = (m_ui8Control & 0b00000101) | ((m_ui8Control & 0b00000001) << 1);
			}

			/**
			 * Performs a tick.
			 * 
			 * \param _piCpu The IRQ handler.
			 **/
			inline void									Tick( CInterruptable * _piCpu ) {
				if ( m_ui8Control & 0b00000010 ) {			// E bit set.
					bool bClockCounter = false;
					if ( !(m_ui8Control & 0b00000100) ) {	// M bit clear.
						m_i16Prescaler -= 3;
						if ( m_i16Prescaler <= 0 ) {
							m_i16Prescaler += 341;
							bClockCounter = true;
						}
					}
					else {									// M bit set.
						bClockCounter = true;
					}
					if ( bClockCounter ) {
						if LSN_UNLIKELY( m_ui8Counter == 0xFF ) {
							m_ui8Counter = m_ui8Reload;
							_piCpu->Irq( LSN_IS_MAPPER );
						}
						else {
							++m_ui8Counter;
						}
					}
				}
			}


		protected :
			// == Members.
			/** The prescaler. */
			int16_t										m_i16Prescaler = 341;
			/** The reload value. */
			uint8_t										m_ui8Reload = 0;
			/** The counter. */
			uint8_t										m_ui8Counter = 0;
			/** The control value. */
			uint8_t										m_ui8Control = 0;
		};

		/**
		 * Class CVrcIrq3
		 * \brief The VRC IRQ handler.
		 *
		 * Description: The VRC IRQ handler.
		 */
		template <bool _bCopyBit0 = true>
		class CVrcIrq3 {
		public :
			CVrcIrq3() {
				m_ui16Reload = 0;
				m_ui16Counter = 0;
			}
			~CVrcIrq3() {
			}


			// == Functions.
			/**
			 * Sets bits 0-3 of the reload value.
			 * 
			 * \param _ui8Val The low 4 bits to set as the low 4 bits of the latch (reload) value.
			 **/
			inline void									SetLatch_0_3( uint8_t _ui8Val ) {
				m_ui16Reload = (m_ui16Reload & 0xFFF0) | (_ui8Val & 0x0F);
			}

			/**
			 * Sets bits 4-7 of the reload value.
			 * 
			 * \param _ui8Val The high 4 bits to set as the low 4 bits of the latch (reload) value.
			 **/
			inline void									SetLatch_4_7( uint8_t _ui8Val ) {
				m_ui16Reload = (m_ui16Reload & 0xFF0F) | ((_ui8Val & 0x0F) << 4);
			}

			/**
			 * Sets bits 8-11 of the reload value.
			 * 
			 * \param _ui8Val The high 4 bits to set as the low 4 bits of the latch (reload) value.
			 **/
			inline void									SetLatch_8_11( uint8_t _ui8Val ) {
				m_ui16Reload = uint16_t( (m_ui16Reload & 0xF0FF) | (uint16_t( _ui8Val & 0x0F ) << 8) );
			}

			/**
			 * Sets bits 12-15 of the reload value.
			 * 
			 * \param _ui8Val The high 4 bits to set as the low 4 bits of the latch (reload) value.
			 **/
			inline void									SetLatch_12_15( uint8_t _ui8Val ) {
				m_ui16Reload = uint16_t( (m_ui16Reload & 0x0FFF) | (uint16_t( _ui8Val & 0x0F ) << 12) );
			}

			/**
			 * Sets the control register.
			 * 
			 * \param _ui8Val The heigh 4 bits to set as the low 4 bits of the latch (reload) value.
			 * \param _pcbCpu A pointer to the CPU.
			 **/
			inline void									SetControl( uint8_t _ui8Val, CInterruptable * _piCpu ) {
				m_ui8Control = _ui8Val;

				_piCpu->ClearIrq( LSN_IS_MAPPER );
				if ( _ui8Val & 0b00000010 ) {				// E.
					m_ui16Counter = m_ui16Reload;
				}
			}

			/**
			 * Acknowledges IRQ's.
			 * 
			 * \param _piCpu The IRQ handler.
			 **/
			inline void									AcknowledgeIrq( CInterruptable * _piCpu ) {
				_piCpu->ClearIrq( LSN_IS_MAPPER );
				if constexpr ( _bCopyBit0 ) {
					m_ui8Control = (m_ui8Control & 0b00000101) | ((m_ui8Control & 0b00000001) << 1);
				}
			}

			/**
			 * Performs a tick.
			 * 
			 * \param _piCpu The IRQ handler.
			 **/
			inline void									Tick( CInterruptable * _piCpu ) {
				if ( m_ui8Control & 0b00000010 ) {			// E bit set.
					if ( m_ui8Control & 0b00000100 ) {		// M bit set.
						//if LSN_UNLIKELY( m_ui8Counter[0] == 0xFF ) {
						if LSN_UNLIKELY( ++m_ui8Counter[0] == 0x00 ) {
							m_ui8Counter[0] = m_ui8Reload[0];
							_piCpu->Irq( LSN_IS_MAPPER );
						}
						/*else {
							++m_ui8Counter[0];
						}*/
					}
					else {
						//if LSN_UNLIKELY( m_ui16Counter == 0xFFFF ) {
						if LSN_UNLIKELY( ++m_ui16Counter == 0x0000 ) {
							m_ui16Counter = m_ui16Reload;
							_piCpu->Irq( LSN_IS_MAPPER );
						}
						/*else {
							++m_ui16Counter;
						}*/
					}
				}
			}


		protected :
			// == Members.
			/** The reload value. */
			union {
				uint16_t								m_ui16Reload;
				uint8_t									m_ui8Reload[2];
			};
			/** The counter. */
			union {
				uint16_t								m_ui16Counter;
				uint8_t									m_ui8Counter[2];
			};
			/** The control value. */
			uint8_t										m_ui8Control = 0;
		};


		// == Functions.
		/**
		 * Initializes the mapper with the ROM data.  This is usually to allow the mapper to extract information such as the number of banks it has, as well as make copies of any data it needs to run.
		 *
		 * \param _rRom The ROM data.
		 * \param _pcbCpuBase A pointer to the CPU.
		 */
		virtual void									InitWithRom( LSN_ROM &_rRom, CCpuBase * _pcbCpuBase, CPpuBase * _ppbPpuBase, CInterruptable * _piInter, CBussable * _pbPpuBus ) {
			m_prRom = &_rRom;
			m_vChrRamEx.clear();
			if ( _rRom.vChrRom.size() ) {
				m_pui8ChrData = _rRom.vChrRom.data();
				m_sChrDataSize = _rRom.vChrRom.size();
			}
			else {
				size_t sSize = size_t( std::max( _rRom.i32ChrRamSize, 0 ) ) + size_t( std::max( _rRom.i32SaveChrRamSize, 0 ) );
				sSize = (std::max( sSize, sizeof( m_ui8DefaultChrRam ) ) + 0x3FF) & ~size_t( 0x3FF );
				if ( sSize > sizeof( m_ui8DefaultChrRam ) ) {
					m_vChrRamEx.resize( sSize );
					m_pui8ChrData = m_vChrRamEx.data();
				}
				else {
					m_pui8ChrData = m_ui8DefaultChrRam;
				}
				m_sChrDataSize = sSize;
			}
			m_pcbCpu = _pcbCpuBase;
			m_ppbPpu = _ppbPpuBase;
			m_pbPpuBus = _pbPpuBus;
			m_pInterruptable = _piInter;
		}

		/**
		 * Applies mapping to the CPU and PPU busses.
		 *
		 * \param _pbCpuBus A pointer to the CPU bus.
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		virtual void									ApplyMap( CCpuBus * /*_pbCpuBus*/, CPpuBus * _pbPpuBus ) {
			// Mappers that watch the PPU address bus set their watcher after this.
			_pbPpuBus->SetAddressWatcher( nullptr, nullptr );
			if ( m_prRom->vChrRom.size() == 0 ) {
				// RAM.
				for ( uint32_t I = 0x0000; I < 0x2000; ++I ) {
					_pbPpuBus->SetReadFunc( uint16_t( I ), &DefaultChrRamRead, this, uint16_t( I - 0x0000 ) );
					_pbPpuBus->SetWriteFunc( uint16_t( I ), &DefaultChrRamWrite, this, uint16_t( I - 0x0000 ) );
				}
			}
			else {
				ApplyStdChrRom( _pbPpuBus );
			}
		}

		/**
		 * When the ROM has no CHR ROM, pairs every PPU address that a ChrBankRead() function reads with the matching ChrBankWrite() function so
		 *	that CHR RAM is banked the same way for writes as for reads.  Call after ApplyMap().
		 *
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		void											ApplyChrRamWrites( CPpuBus * _pbPpuBus ) {
			if ( !m_prRom || m_prRom->vChrRom.size() ) { return; }
			for ( uint32_t I = LSN_PPU_PATTERN_TABLES; I < LSN_PPU_NAMETABLES; ++I ) {
				const CPpuBus::LSN_ADDR_ACCESSOR & aaAcc = _pbPpuBus->GetAccessor( uint16_t( I ) );
				if ( aaAcc.pvReaderParm0 != this ) { continue; }
				CPpuBus::PfWriteFunc pfWrite = ChrWriteForRead( aaAcc.pfReader );
				if ( pfWrite ) {
					_pbPpuBus->SetWriteFunc( uint16_t( I ), pfWrite, this, aaAcc.ui16ReaderParm1 );
				}
			}
		}

		/**
		 * Ticks with the CPU.
		 */
		virtual void									Tick() {}

		/**
		 * Saves its battery-backed RAM to the file specified in m_prRom.u16SaveFilePrefix + u".sav".
		 * 
		 * \return Returns true if the operation completed as expected.  False indicates a file-access error.
		 **/
		virtual bool									SaveBatteryBacked() { return true; }

		/**
		 * Gets the battery-backed path.
		 * 
		 * \return REturns the path to the battery-backed file or an emptry string if m_prRom is nullptr or its battery files are disabled
		 *	(LSN_ROM::bNoBatteryFiles).
		 **/
		virtual std::filesystem::path					BatteryBackedPath() const {
			if ( !m_prRom || m_prRom->bNoBatteryFiles ) { return std::filesystem::path(); }
			std::filesystem::path pPath( m_prRom->u16SaveFilePrefix );
			if ( !m_prRom->wsBatteryFolder.empty() && !pPath.empty() ) {
				std::filesystem::path pName = pPath.filename();
				return std::filesystem::path( m_prRom->wsBatteryFolder ) / pName.replace_extension( ".bat" );
			}
			return pPath.replace_extension( ".bat" );
		}

		/**
		 * Loads battery-backed memory into the given buffer from the battery file, or, if the battery file does not exist the path to it is created and
		 *	the given buffer is filled with 0's.
		 * 
		 * \param _pui8Buffer The buffer into which to load battery-backed RAM.
		 * \param _sSize The size of the given buffer.
		 * \return Returns true if the file existed and was loaded.  False indicates that the buffer was set to all 0's.
		 **/
		virtual bool									LoadBatteryRam( uint8_t * _pui8Buffer, size_t _sSize ) {
			auto pBatteryPath = BatteryBackedPath();
			std::memset( _pui8Buffer, 0, _sSize );
			if ( pBatteryPath.empty() ) { return false; }
			if ( std::filesystem::exists( pBatteryPath ) ) {
				std::vector<uint8_t> vTmp;
				if ( CStdFile::LoadToMemory( pBatteryPath.native().c_str(), vTmp ) ) {
					std::memcpy( _pui8Buffer, vTmp.data(), std::min( vTmp.size(), _sSize ) );
					return true;
				}
			}
			std::error_code ecError;
			std::filesystem::create_directories( pBatteryPath.remove_filename(), ecError );
			return false;
		}

		/**
		 * Saves battery-backed RAM to the battery file.
		 * 
		 * \param _pui8Buffer The buffer to save to the battery file.
		 * \param _sSize The size of the given buffer.
		 * \return Returns true if the data was saved to the battery file. False could mean the file was in a read-only directory or otherwise could not be opened.
		 **/
		virtual bool									SaveBatteryRam( uint8_t * _pui8Buffer, size_t _sSize ) {
			if ( !_sSize ) { return true; }
			auto pBatteryPath = BatteryBackedPath();
			if ( pBatteryPath.empty() ) { return m_prRom && m_prRom->bNoBatteryFiles; }
			if ( !std::filesystem::exists( pBatteryPath ) ) {
				std::error_code ecError;
				std::filesystem::create_directories( std::filesystem::path( pBatteryPath ).remove_filename(), ecError );
			}
			return CStdFile::WriteToFile( pBatteryPath.native().c_str(), _pui8Buffer, _sSize );
		}

		/**
		 * Called to inform the mapper of a reset.
		 **/
		virtual void									Reset() {}

		/**
		 * Gets the extended audio sample.
		 * 
		 * \param _fApuSample The APU sample to mix with the extended-audio sample.
		 **/
		virtual float									GetExtAudio( float _fApuSample ) { return _fApuSample; }

		/**
		 * Applies any post affects to the audio sample.  The sample has been filtered and down-sampled to the output Hz by this point in the pipeline.
		 * 
		 * \param _fSample The sample to potentially modify.
		 * \param _fHz The output Hz.
		 * \return Returns the potentially modified sample.
		 **/
		virtual float									PostProcessAudioSample( float _fSample, float /*_fHz*/ ) { return _fSample; }

		/**
		 * Applies a mirroring mode to a PPU bus.
		 *
		 * \param _ui16Mirror The mirroring mode to apply (a LSN_MIRROR_MODE value).
		 * \param _pbPpuBus A pointer to the PPU bus.
		 * \param _pvParm0 The pointer to pass to the read/write functions.
		 * \param _ui16NametableStart Start of the addresses to map.
		 * \param _ui16NametableEnd End of the range of addresses to map.
		 */
		static void										ApplyMirroring( uint16_t _ui16Mirror, CPpuBus * _pbPpuBus, void * _pvParm0,
			uint16_t _ui16NametableStart = LSN_PPU_NAMETABLES,
			uint16_t _ui16NametableEnd = LSN_PPU_MEM_FULL_SIZE ) {
			for ( uint32_t I = _ui16NametableStart; I < _ui16NametableEnd; ++I ) {
				uint16_t ui16Root = ((I - _ui16NametableStart) % LSN_PPU_NAMETABLES_SIZE);	// Mirror The $3000-$3EFF range down to $2000-$2FFF.
				uint16_t ui16Final = MirrorAddress( ui16Root, static_cast<LSN_MIRROR_MODE>(_ui16Mirror) );
				// MirrorAddress() is built for speed since it is used for run-time mirroring, so it
				//	always sets LSN_PPU_NAMETABLES.
				ui16Final &= ~LSN_PPU_NAMETABLES;
				ui16Final += _ui16NametableStart;
				_pbPpuBus->SetReadFunc( uint16_t( I ), CPpuBus::StdRead, _pvParm0, ui16Final );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), CPpuBus::StdWrite, _pvParm0, ui16Final );
			}
		}

		/**
		 * Gets the CHR RAM of a cartridge without CHR ROM, for a debugger.  Mappers that keep their CHR RAM somewhere other than the CHR
		 *	data of this base class return their own.
		 *
		 * \param _sSize Receives the size of the CHR RAM in bytes.
		 * \return Returns the CHR RAM, or nullptr before InitWithRom().
		 */
		virtual uint8_t *								DebugChrRam( size_t &_sSize ) {
			_sSize = m_sChrDataSize;
			return m_pui8ChrData;
		}

		/**
		 * Finds the PRG-ROM byte read by one of the mapper's own CPU-bus read functions (for those that are not standard functions of this
		 *	base class), without reading it.
		 *
		 * \param _pfRead The read function, whose first parameter is this mapper.
		 * \param _ui16Parm1 The read function's second parameter.
		 * \param _sOffset Receives the offset into the PRG ROM.
		 * \return Returns true if the mapper knows _pfRead and the byte is in the PRG ROM.
		 */
		virtual bool									DebugResolvePrgRead( CCpuBus::PfReadFunc /*_pfRead*/, uint16_t /*_ui16Parm1*/, size_t &/*_sOffset*/ ) const { return false; }

		/**
		 * Finds the CHR byte read by one of the mapper's own PPU-bus read functions (for those that are not standard functions of this
		 *	base class), without reading it.  The offset is into the CHR ROM, or into DebugChrRam() if there is no CHR ROM.
		 *
		 * \param _pfRead The read function, whose first parameter is this mapper.
		 * \param _ui16Parm1 The read function's second parameter.
		 * \param _sOffset Receives the offset.
		 * \return Returns true if the mapper knows _pfRead.
		 */
		virtual bool									DebugResolveChrRead( CPpuBus::PfReadFunc /*_pfRead*/, uint16_t /*_ui16Parm1*/, size_t &/*_sOffset*/ ) const { return false; }

		/**
		 * Gets a value that changes whenever the banking state that DebugPrgOffset(), DebugChrOffset(), DebugNametableAddress(),
		 *	DebugResolvePrgRead(), and DebugResolveChrRead() depend on changes.
		 *
		 * \return Returns a hash of the banking state.
		 */
		virtual uint64_t								DebugBankHash() const {
			uint64_t ui64Hash = 0xCBF29CE484222325ULL;
			auto fMix = [&]( uint64_t _ui64Val ) {
				ui64Hash ^= _ui64Val;
				ui64Hash *= 0x100000001B3ULL;
			};
			for ( size_t I = 0; I < std::size( m_ui8PgmBanks ); ++I ) { fMix( m_ui8PgmBanks[I] ); }
			for ( size_t I = 0; I < std::size( m_ui8ChrBanks ); ++I ) { fMix( m_ui8ChrBanks[I] ); }
			fMix( uint64_t( m_stFixedOffset ) );
			fMix( uint64_t( m_mmMirror ) );
			fMix( uint64_t( reinterpret_cast<uintptr_t>(m_pui8ChrData) ) );
			fMix( uint64_t( m_sChrDataSize ) );
			return ui64Hash;
		}

		/**
		 * Finds the PRG-ROM byte that a CPU-bus read function of this base class reads, without reading it.
		 *
		 * \param _pfRead The read function.
		 * \param _pvParm0 The read function's first parameter.
		 * \param _ui16Parm1 The read function's second parameter.
		 * \param _sOffset Receives the offset into the PRG ROM.
		 * \return Returns true if _pfRead is one of the standard PRG-ROM read functions and the offset is inside the PRG ROM.
		 */
		static bool										DebugPrgOffset( CCpuBus::PfReadFunc _pfRead, void * _pvParm0, uint16_t _ui16Parm1, size_t &_sOffset ) {
			if ( !_pfRead || !_pvParm0 ) { return false; }
			const CMapperBase * pmThis = reinterpret_cast<const CMapperBase *>(_pvParm0);
			bool bFound = false;
			size_t sOffset = 0;
			if ( _pfRead == &StdMapperCpuRead ) {
				sOffset = _ui16Parm1;
				bFound = true;
			}
			else if ( _pfRead == &PgmBankRead_Fixed ) {
				sOffset = size_t( _ui16Parm1 ) + pmThis->m_stFixedOffset;
				bFound = true;
			}
			else if ( _pfRead == &PgmBankRead_8000 ) {
				sOffset = size_t( _ui16Parm1 ) + size_t( pmThis->m_ui8PgmBanks[0] ) * 0x8000;
				bFound = true;
			}
			else if ( _pfRead == &PgmBankRead_4000 ) {
				sOffset = size_t( _ui16Parm1 ) + size_t( pmThis->m_ui8PgmBanks[0] ) * 0x4000;
				bFound = true;
			}
			else if ( _pfRead == &PgmBankRead_2000 ) {
				sOffset = size_t( _ui16Parm1 ) + size_t( pmThis->m_ui8PgmBanks[0] ) * 0x2000;
				bFound = true;
			}
			else {
				bFound = PrgOffsetForSize<0x1000>( _pfRead, pmThis, _ui16Parm1, sOffset, std::make_integer_sequence<unsigned, 8>() ) ||
					PrgOffsetForSize<0x2000>( _pfRead, pmThis, _ui16Parm1, sOffset, std::make_integer_sequence<unsigned, 8>() ) ||
					PrgOffsetForSize<0x4000>( _pfRead, pmThis, _ui16Parm1, sOffset, std::make_integer_sequence<unsigned, 8>() ) ||
					PrgOffsetForSize<0x8000>( _pfRead, pmThis, _ui16Parm1, sOffset, std::make_integer_sequence<unsigned, 8>() );
			}
			if ( !bFound || !pmThis->m_prRom || sOffset >= pmThis->m_prRom->vPrgRom.size() ) { return false; }
			_sOffset = sOffset;
			return true;
		}

		/**
		 * Finds the CHR byte (in ChrData()) that a PPU-bus read function of this base class reads, without reading it.
		 *
		 * \param _pfRead The read function.
		 * \param _pvParm0 The read function's first parameter.
		 * \param _ui16Parm1 The read function's second parameter.
		 * \param _sOffset Receives the offset into ChrData().
		 * \return Returns true if _pfRead is one of the standard CHR read functions and the offset is inside the CHR data.
		 */
		static bool										DebugChrOffset( CPpuBus::PfReadFunc _pfRead, void * _pvParm0, uint16_t _ui16Parm1, size_t &_sOffset ) {
			if ( !_pfRead || !_pvParm0 ) { return false; }
			const CMapperBase * pmThis = reinterpret_cast<const CMapperBase *>(_pvParm0);
			bool bFound = false;
			size_t sOffset = 0;
			if ( _pfRead == &DefaultChrRamRead ) {
				sOffset = _ui16Parm1;
				bFound = true;
			}
			else if ( _pfRead == &ChrBankRead_2000 ) {
				sOffset = size_t( _ui16Parm1 ) + size_t( pmThis->m_ui8ChrBanks[0] ) * 0x2000;
				bFound = true;
			}
			else if ( _pfRead == &ChrBankRead_1000 ) {
				sOffset = size_t( _ui16Parm1 ) + size_t( pmThis->m_ui8ChrBanks[0] ) * 0x1000;
				bFound = true;
			}
			else if ( _pfRead == &ChrBankRead_0800 ) {
				sOffset = size_t( _ui16Parm1 ) + size_t( pmThis->m_ui8ChrBanks[0] ) * 0x0800;
				bFound = true;
			}
			else {
				bFound = ChrOffsetForSize<0x0400>( _pfRead, pmThis, _ui16Parm1, sOffset, std::make_integer_sequence<unsigned, 8>() ) ||
					ChrOffsetForSize<0x0800>( _pfRead, pmThis, _ui16Parm1, sOffset, std::make_integer_sequence<unsigned, 8>() ) ||
					ChrOffsetForSize<0x1000>( _pfRead, pmThis, _ui16Parm1, sOffset, std::make_integer_sequence<unsigned, 8>() ) ||
					ChrOffsetForSize<0x2000>( _pfRead, pmThis, _ui16Parm1, sOffset, std::make_integer_sequence<unsigned, 8>() );
			}
			if ( !bFound || !pmThis->m_pui8ChrData || sOffset >= pmThis->m_sChrDataSize ) { return false; }
			_sOffset = sOffset;
			return true;
		}

		/**
		 * Finds the PPU-bus RAM address that a nametable read function of this base class reads, without reading it.
		 *
		 * \param _pfRead The read function.
		 * \param _pvParm0 The read function's first parameter.
		 * \param _ui16Parm1 The read function's second parameter.
		 * \param _ui16Address Receives the address in the PPU bus's RAM ($2000-$2FFF).
		 * \return Returns true if _pfRead is Read_ControllableMirror().
		 */
		static bool										DebugNametableAddress( CPpuBus::PfReadFunc _pfRead, void * _pvParm0, uint16_t _ui16Parm1, uint16_t &_ui16Address ) {
			if ( _pfRead != &Read_ControllableMirror || !_pvParm0 ) { return false; }
			const CMapperBase * pmThis = reinterpret_cast<const CMapperBase *>(_pvParm0);
			_ui16Address = MirrorAddress( _ui16Parm1, pmThis->m_mmMirror );
			return true;
		}


	protected :
		// == Members.
		/** The PGM banks. */
		uint8_t											m_ui8PgmBanks[32];
		/** The CHR ROM banks. */
		uint8_t											m_ui8ChrBanks[32];
		/** If the ROM CHR size is 0, it uses CHR RAM instead. */
		uint8_t											m_ui8DefaultChrRam[8*1024];
		/** CHR RAM larger than m_ui8DefaultChrRam (no CHR ROM). */
		std::vector<uint8_t>							m_vChrRamEx;
		/** The CHR data that ChrBankRead() banks: the CHR ROM, or the CHR RAM if there is no CHR ROM. */
		uint8_t *										m_pui8ChrData = nullptr;
		/** The size of m_pui8ChrData. */
		size_t											m_sChrDataSize = 0;
		/** The ROM used to initialize this mapper. */
		LSN_ROM *										m_prRom = nullptr;
		/** The CPU, for reading information such as cycle counts and for sending IRQ's. */
		CCpuBase *										m_pcbCpu = nullptr;
		/** The PPU, for A12 counting etc. */
		CPpuBase *										m_ppbPpu = nullptr;
		/** The interruptable object. */
		CInterruptable *								m_pInterruptable = nullptr;
		/** The PPU pointer, for accessing the PPU address bus. */
		CBussable *										m_pbPpuBus = nullptr;
		/** The offset of the fixed bank. */
		size_t											m_stFixedOffset = 0;
		/** The PGM bank. */
		uint8_t &										m_ui8PgmBank;
		/** The CHR ROM bank. */
		uint8_t &										m_ui8ChrBank;
		/** The mirroring mode. */
		LSN_MIRROR_MODE									m_mmMirror = LSN_MM_HORIZONTAL;


		// == Functions.
		/**
		 * Applies a controllable mirroring map.
		 *
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		void											ApplyControllableMirrorMap( CPpuBus * _pbPpuBus ) {
			for ( uint32_t I = LSN_PPU_NAMETABLES; I < LSN_PPU_MEM_FULL_SIZE; ++I ) {
				uint16_t ui16Root = ((I - LSN_PPU_NAMETABLES) % LSN_PPU_NAMETABLES_SIZE);	// Mirror The $3000-$3EFF range down to $2000-$2FFF.
				//ui16Root += LSN_PPU_NAMETABLES;
				_pbPpuBus->SetReadFunc( uint16_t( I ), CMapperBase::Read_ControllableMirror, this, ui16Root );
				_pbPpuBus->SetWriteFunc( uint16_t( I ), CMapperBase::Write_ControllableMirror, this, ui16Root );
			}
		}

		/**
		 * Applies a default CHR ROM map (read pointers set, writes disabled).
		 *
		 * \param _pbPpuBus A pointer to the PPU bus.
		 */
		void											ApplyStdChrRom( CPpuBus * _pbPpuBus ) {
			if ( m_prRom && m_prRom->vChrRom.size() ) {
				m_ui8ChrBank = 0;
				for ( uint32_t I = LSN_PPU_PATTERN_TABLES; I < LSN_PPU_NAMETABLES; ++I ) {
					uint16_t ui16MappedAddr = ((I - LSN_PPU_PATTERN_TABLES) % LSN_PPU_PATTERN_TABLE_SIZE);
					ui16MappedAddr %= m_prRom->vChrRom.size();
					_pbPpuBus->SetReadFunc( uint16_t( I ), CMapperBase::ChrBankRead_2000, this, ui16MappedAddr | LSN_PPU_PATTERN_TABLES );
					_pbPpuBus->SetWriteFunc( uint16_t( I ), CPpuBus::NoWrite, this, ui16MappedAddr | LSN_PPU_PATTERN_TABLES );
				}
			}
		}

		/**
		 * A standard mapper PGM trampoline read function.  Maps an address to a given byte in the ROM's PGM space.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						StdMapperCpuRead_Trampoline( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CCpuBus::LSN_TRAMPOLINE * ptTramp = reinterpret_cast<CCpuBus::LSN_TRAMPOLINE *>(_pvParm0);
			CMapperBase * pmBase = reinterpret_cast<CMapperBase *>(ptTramp->pvReaderParm0);
			_ui8Ret = pmBase->m_prRom->vPrgRom.data()[_ui16Parm1];
		}

		/**
		 * A standard mapper PGM read function.  Maps an address to a given byte in the ROM's PGM space.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						StdMapperCpuRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapperBase * pmBase = reinterpret_cast<CMapperBase *>(_pvParm0);
			_ui8Ret = pmBase->m_prRom->vPrgRom.data()[_ui16Parm1];
		}

		/**
		 * Reads from PGM ROM using m_ui8PgmBanks[_uReg] to select a bank among _uSize-sized banks.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _uReg The register index.
		 * \tparam _uSize The bank size.
		 */
		template <unsigned _uReg, unsigned _uSize>
		static void LSN_FASTCALL						PgmBankRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapperBase * pmThis = reinterpret_cast<CMapperBase *>(_pvParm0);
			_ui8Ret = pmThis->m_prRom->vPrgRom.data()[size_t(_ui16Parm1)+(size_t(pmThis->m_ui8PgmBanks[_uReg])*_uSize)];
		}

		/**
		 * Reads from CHR ROM using m_ui8ChrBanks[_uReg] to select a bank among _uSize-sized banks.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 * \tparam _uReg The register index.
		 * \tparam _uSize The bank size.
		 */
		template <unsigned _uReg, unsigned _uSize>
		static void LSN_FASTCALL						ChrBankRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapperBase * pmThis = reinterpret_cast<CMapperBase *>(_pvParm0);
			_ui8Ret = pmThis->m_pui8ChrData[size_t(_ui16Parm1)+(size_t(pmThis->m_ui8ChrBanks[_uReg])*_uSize)];
		}

		/**
		 * Writes to CHR RAM using m_ui8ChrBanks[_uReg] to select a bank among _uSize-sized banks (the write counterpart of ChrBankRead()).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 * \tparam _uReg The register index.
		 * \tparam _uSize The bank size.
		 */
		template <unsigned _uReg, unsigned _uSize>
		static void LSN_FASTCALL						ChrBankWrite( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapperBase * pmThis = reinterpret_cast<CMapperBase *>(_pvParm0);
			pmThis->m_pui8ChrData[size_t(_ui16Parm1)+(size_t(pmThis->m_ui8ChrBanks[_uReg])*_uSize)] = _ui8Val;
		}

		/**
		 * Gets the ChrBankWrite() function that matches a ChrBankRead() function.
		 *
		 * \param _pfRead The read function.
		 * \return Returns the matching write function, or nullptr if _pfRead is not a ChrBankRead() function.
		 */
		static CPpuBus::PfWriteFunc						ChrWriteForRead( CPpuBus::PfReadFunc _pfRead ) {
			if ( _pfRead == &ChrBankRead_2000 ) { return &ChrBankWrite<0, 0x2000>; }
			if ( _pfRead == &ChrBankRead_1000 ) { return &ChrBankWrite<0, 0x1000>; }
			if ( _pfRead == &ChrBankRead_0800 ) { return &ChrBankWrite<0, 0x0800>; }
			CPpuBus::PfWriteFunc pfRet = nullptr;
			ChrWriteForReadSize<0x0400>( _pfRead, pfRet, std::make_integer_sequence<unsigned, 8>() );
			ChrWriteForReadSize<0x0800>( _pfRead, pfRet, std::make_integer_sequence<unsigned, 8>() );
			ChrWriteForReadSize<0x1000>( _pfRead, pfRet, std::make_integer_sequence<unsigned, 8>() );
			ChrWriteForReadSize<0x2000>( _pfRead, pfRet, std::make_integer_sequence<unsigned, 8>() );
			return pfRet;
		}

		/**
		 * Finds the ChrBankWrite() function that matches a ChrBankRead() function among the registers of one bank size.
		 *
		 * \param _pfRead The read function.
		 * \param _pfRet Receives the matching write function if one is found.
		 * \tparam _uSize The bank size.
		 * \tparam _uRegs The register indices.
		 */
		template <unsigned _uSize, unsigned ... _uRegs>
		static void										ChrWriteForReadSize( CPpuBus::PfReadFunc _pfRead, CPpuBus::PfWriteFunc &_pfRet, std::integer_sequence<unsigned, _uRegs...> ) {
			((_pfRead == &ChrBankRead<_uRegs, _uSize> ? (_pfRet = &ChrBankWrite<_uRegs, _uSize>, 0) : 0), ...);
		}

		/**
		 * Finds the PRG-ROM offset read by a PgmBankRead() function among the registers of one bank size.
		 *
		 * \param _pfRead The read function.
		 * \param _pmThis The mapper.
		 * \param _ui16Parm1 The read function's second parameter.
		 * \param _sOffset Receives the offset if _pfRead is found.
		 * \return Returns true if _pfRead is a PgmBankRead() function of the bank size.
		 * \tparam _uSize The bank size.
		 * \tparam _uRegs The register indices.
		 */
		template <unsigned _uSize, unsigned ... _uRegs>
		static bool										PrgOffsetForSize( CCpuBus::PfReadFunc _pfRead, const CMapperBase * _pmThis, uint16_t _ui16Parm1, size_t &_sOffset, std::integer_sequence<unsigned, _uRegs...> ) {
			bool bFound = false;
			((!bFound && _pfRead == &PgmBankRead<_uRegs, _uSize> ? (_sOffset = size_t( _ui16Parm1 ) + size_t( _pmThis->m_ui8PgmBanks[_uRegs] ) * _uSize, bFound = true) : false), ...);
			return bFound;
		}

		/**
		 * Finds the CHR offset read by a ChrBankRead() function among the registers of one bank size.
		 *
		 * \param _pfRead The read function.
		 * \param _pmThis The mapper.
		 * \param _ui16Parm1 The read function's second parameter.
		 * \param _sOffset Receives the offset if _pfRead is found.
		 * \return Returns true if _pfRead is a ChrBankRead() function of the bank size.
		 * \tparam _uSize The bank size.
		 * \tparam _uRegs The register indices.
		 */
		template <unsigned _uSize, unsigned ... _uRegs>
		static bool										ChrOffsetForSize( CPpuBus::PfReadFunc _pfRead, const CMapperBase * _pmThis, uint16_t _ui16Parm1, size_t &_sOffset, std::integer_sequence<unsigned, _uRegs...> ) {
			bool bFound = false;
			((!bFound && _pfRead == &ChrBankRead<_uRegs, _uSize> ? (_sOffset = size_t( _ui16Parm1 ) + size_t( _pmThis->m_ui8ChrBanks[_uRegs] ) * _uSize, bFound = true) : false), ...);
			return bFound;
		}

		/**
		 * Gets a bank by index.
		 *
		 * \param _i16Bank The register value, which can be negative to set a bank from the end.
		 * \param _sMemSize The size of the memory.
		 * \param _sBankSize The bank size.
		 * \return Returns the normalized bank index.
		 */
		static inline uint8_t							GetBank( int16_t _i16Bank, size_t _sMemSize, size_t _sBankSize ) {
			size_t stBanks = _sMemSize / _sBankSize;
			if ( stBanks ) {
				size_t stIdx;
				if ( _i16Bank < 0 ) {
					stIdx = (stBanks - (-_i16Bank % stBanks)) % stBanks;
				}
				else {
					stIdx = _i16Bank % stBanks;
				}
				return uint8_t( stIdx );
			}
			else {
				return 0;
			}
		}

		/**
		 * Gets a PGM bank by index.
		 *
		 * \param _i16Bank The register value, which can be negative to set a bank from the end.
		 * \tparam _uSize The bank size.
		 * \return Returns the normalized bank index.
		 */
		template <unsigned _uSize>
		uint8_t											GetPgmBank( int16_t _i16Bank ) {
			size_t stBanks = m_prRom->vPrgRom.size() / _uSize;
			if ( stBanks ) {
				size_t stIdx;
				if ( _i16Bank < 0 ) {
					stIdx = (stBanks - (-_i16Bank % stBanks)) % stBanks;
				}
				else {
					stIdx = _i16Bank % stBanks;
				}
				return uint8_t( stIdx );
			}
			else {
				return 0;
			}
		}

		/**
		 * Sets a PGM bank by index.
		 *
		 * \param _i16Bank The register value, which can be negative to set a bank from the end.
		 * \tparam _uReg The register index.
		 * \tparam _uSize The bank size.
		 */
		template <unsigned _uReg, unsigned _uSize>
		void											SetPgmBank( int16_t _i16Bank ) {
			m_ui8PgmBanks[_uReg] = GetPgmBank<_uSize>( _i16Bank );
		}

		/**
		 * Sets a PGM bank by index.
		 *
		 * \param _ui16Reg The register index.
		 * \param _i16Bank The register value, which can be negative to set a bank from the end.
		 * \tparam _uSize The bank size.
		 */
		template <unsigned _uSize>
		void											SetPgmBank( uint16_t _ui16Reg, int16_t _i16Bank ) {
			m_ui8PgmBanks[_ui16Reg] = GetPgmBank<_uSize>( _i16Bank );
		}

		/**
		 * Sets a PGM bank by index.
		 *
		 * \param _i16Bank The register value, which can be negative to set a bank from the end.
		 * \tparam _uReg The register index.
		 * \tparam _uSize The bank size.
		 */
		template <unsigned _uReg, unsigned _uSize>
		void											SetPgmBank2x( int16_t _i16Bank ) {
			SetPgmBank<_uReg, _uSize>( _i16Bank );
			SetPgmBank<_uReg+1, _uSize>( _i16Bank + 1 );
		}

		/**
		 * Sets 2 PGM banks by index.
		 *
		 * \param _ui16Reg The register index.
		 * \param _i16Bank The register value, which can be negative to set a bank from the end.
		 * \tparam _uSize The bank size.
		 */
		template <unsigned _uSize>
		void											SetPgmBank2x( uint16_t _ui16Reg, int16_t _i16Bank ) {
			SetPgmBank<_uSize>( _ui16Reg, _i16Bank );
			SetPgmBank<_uSize>( _ui16Reg + 1, _i16Bank + 1 );
		}

		/**
		 * Gets a CHR bank by index.
		 *
		 * \param _i16Bank The register value, which can be negative to set a bank from the end.
		 * \tparam _uSize The bank size.
		 * \return Returns the normalized bank index.
		 */
		template <unsigned _uSize>
		uint8_t											GetChrBank( int16_t _i16Bank ) {
			size_t stBanks = m_sChrDataSize / _uSize;
			if ( stBanks ) {
				size_t stIdx;
				if ( _i16Bank < 0 ) {
					stIdx = (stBanks - (-_i16Bank % stBanks)) % stBanks;
				}
				else {
					stIdx = _i16Bank % stBanks;
				}
				return uint8_t( stIdx );
			}
			else {
				return 0;
			}
		}

		/**
		 * Sets a CHR bank by index.
		 *
		 * \param _i16Bank The register value, which can be negative to set a bank from the end.
		 * \tparam _uReg The register index.
		 * \tparam _uSize The bank size.
		 */
		template <unsigned _uReg, unsigned _uSize>
		void											SetChrBank( int16_t _i16Bank ) {
			m_ui8ChrBanks[_uReg] = GetChrBank<_uSize>( _i16Bank );
		}

		/**
		 * Sets a CHR bank by index.
		 *
		 * \param _ui16Reg The register index.
		 * \param _i16Bank The register value, which can be negative to set a bank from the end.
		 * \tparam _uSize The bank size.
		 */
		template <unsigned _uSize>
		void											SetChrBank( uint16_t _ui16Reg, int16_t _i16Bank ) {
			m_ui8ChrBanks[_ui16Reg] = GetChrBank<_uSize>( _i16Bank );
		}

		/**
		 * Sets a CHR bank by index.
		 *
		 * \param _i16Bank The register value, which can be negative to set a bank from the end.
		 * \tparam _uReg The register index.
		 * \tparam _uSize The bank size.
		 */
		template <unsigned _uReg, unsigned _uSize>
		void											SetChrBank2x( int16_t _i16Bank ) {
			SetChrBank<_uReg, _uSize>( _i16Bank );
			SetChrBank<_uReg+1, _uSize>( _i16Bank + 1 );
		}

		/**
		 * Sets a CHR bank by index.
		 *
		 * \param _ui16Reg The register index.
		 * \param _i16Bank The register value, which can be negative to set a bank from the end.
		 * \tparam _uSize The bank size.
		 */
		template <unsigned _uSize>
		void											SetChrBank2x( uint16_t _ui16Reg, int16_t _i16Bank ) {
			SetChrBank<_uSize>( _ui16Reg, _i16Bank );
			SetChrBank<_uSize>( _ui16Reg + 1, _i16Bank + 1 );
		}

		/**
		 * Sanitizes all bank registers without initializing their values.
		 * 
		 * \tparam _uPgmBankSize The PGM bank size.
		 * \tparam _uChrBankSize The CHR bank size.
		 */
		template <unsigned _uPgmBankSize, unsigned _uChrBankSize>
		void											SanitizeRegs() {
			if ( m_prRom ) {
				// Sanitize all register ranges.
				for ( auto I = std::size( m_ui8PgmBanks ); I--; ) {
					SetPgmBank<_uPgmBankSize>( uint16_t( I ), m_ui8PgmBanks[I] );
				}
				for ( auto I = std::size( m_ui8ChrBanks ); I--; ) {
					SetChrBank<_uChrBankSize>( uint16_t( I ), m_ui8ChrBanks[I] );
				}
			}
		}

		/**
		 * Reads from PGM ROM using m_ui8PgmBank to select a bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						PgmBankRead_8000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			PgmBankRead<0, 0x8000>( _pvParm0, _ui16Parm1, _pui8Data, _ui8Ret );
		}

		/**
		 * Reads from PGM ROM using m_ui8PgmBank to select a bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						PgmBankRead_4000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			PgmBankRead<0, 0x4000>( _pvParm0, _ui16Parm1, _pui8Data, _ui8Ret );
		}

		/**
		 * Reads from PGM ROM using m_ui8PgmBank to select a bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						PgmBankRead_2000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			PgmBankRead<0, 0x2000>( _pvParm0, _ui16Parm1, _pui8Data, _ui8Ret );
		}

		/**
		 * Reads the fixed bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						PgmBankRead_Fixed( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapperBase * pmThis = reinterpret_cast<CMapperBase *>(_pvParm0);
			_ui8Ret = pmThis->m_prRom->vPrgRom.data()[_ui16Parm1+pmThis->m_stFixedOffset];
		}

		/**
		 * Reading from the PPU range 0x0000-0x2000 returns a value read from the current bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ChrBankRead_2000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			ChrBankRead<0, 0x2000>( _pvParm0, _ui16Parm1, _pui8Data, _ui8Ret );
		}

		/**
		 * Reading from the PPU range 0x0000-0x2000 returns a value read from the current 4-kilobyte bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ChrBankRead_1000( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			ChrBankRead<0, 0x1000>( _pvParm0, _ui16Parm1, _pui8Data, _ui8Ret );
		}

		/**
		 * Reading from the PPU range 0x0000-0x2000 returns a value read from the current 2-kilobyte bank.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						ChrBankRead_0800( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			ChrBankRead<0, 0x0800>( _pvParm0, _ui16Parm1, _pui8Data, _ui8Ret );
		}

		/**
		 * Reads from the CHR RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						DefaultChrRamRead( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CMapperBase * pmThis = reinterpret_cast<CMapperBase *>(_pvParm0);
			_ui8Ret = pmThis->m_pui8ChrData[_ui16Parm1];
		}

		/**
		 * Writes to the CHR RAM.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						DefaultChrRamWrite( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CMapperBase * pmThis = reinterpret_cast<CMapperBase *>(_pvParm0);
			pmThis->m_pui8ChrData[_ui16Parm1] = _ui8Val;
		}

		/**
		 * Converts an address in the range from LSN_PPU_NAMETABLES to LSN_PPU_NAMETABLES_END into a mirrored address given the mirroring type.
		 *
		 * \param _ui16Addr The address to mirror.
		 * \param _mmMode The mirroring mode to apply
		 * \return Returns the mirrored address.
		 */
		static inline uint16_t							MirrorAddress( uint16_t _ui16Addr, LSN_MIRROR_MODE _mmMode ) {
			switch ( _mmMode ) {
				case LSN_MM_HORIZONTAL : {
					uint16_t ui16Root = (_ui16Addr /*- LSN_PPU_NAMETABLES*/);
					// Mirror $2400 to $2000 and $2C00 to $2800 (and then $2800 to $2400).
					ui16Root = (ui16Root & (LSN_PPU_NAMETABLES_SCREEN - 1)) + ((ui16Root >> 11/*/ (LSN_PPU_NAMETABLES_SCREEN * 2)*/) * (LSN_PPU_NAMETABLES_SCREEN * 1));
					return ui16Root | LSN_PPU_NAMETABLES;
				}
				case LSN_MM_VERTICAL : {
					uint16_t ui16Root = (_ui16Addr /*- LSN_PPU_NAMETABLES*/);
					ui16Root %= LSN_PPU_NAMETABLES_SCREEN * 2;									// Map $2800 to $2000 and $2C00 to $2400.
					return ui16Root | LSN_PPU_NAMETABLES;
				}
				case LSN_MM_1_SCREEN_A : {
					uint16_t ui16Root = (_ui16Addr /*- LSN_PPU_NAMETABLES*/);
					return (ui16Root & (LSN_PPU_NAMETABLES_SCREEN - 1)) | LSN_PPU_NAMETABLES;
				}
				case LSN_MM_1_SCREEN_B : {
					uint16_t ui16Root = (_ui16Addr /*- LSN_PPU_NAMETABLES*/);
					return (ui16Root & (LSN_PPU_NAMETABLES_SCREEN - 1)) | LSN_PPU_NAMETABLES | LSN_PPU_NAMETABLES_SCREEN;
				}
				case LSN_MM_4_SCREENS : {}
				default : {
					//return _ui16Addr | LSN_PPU_NAMETABLES_SCREEN;
					return _ui16Addr | LSN_PPU_NAMETABLES;
				}
			}
		}

		/**
		 * Handles reads from controllable mirror.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read_ControllableMirror( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t &_ui8Ret ) {
			CMapperBase * pmThis = reinterpret_cast<CMapperBase *>(_pvParm0);
			_ui8Ret = _pui8Data[MirrorAddress( _ui16Parm1, pmThis->m_mmMirror )];
		}

		/**
		 * Handles writes to controllable mirror.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write_ControllableMirror( void * _pvParm0, uint16_t _ui16Parm1, uint8_t * _pui8Data, uint8_t _ui8Val ) {
			CMapperBase * pmThis = reinterpret_cast<CMapperBase *>(_pvParm0);
			_pui8Data[MirrorAddress( _ui16Parm1, pmThis->m_mmMirror )] = _ui8Val;
		}

	};

}	// namespace lsn
