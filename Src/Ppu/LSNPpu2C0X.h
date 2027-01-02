/**
 * Copyright L. Spiro 2022
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The 2C0X series of PPU's.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "../Bus/LSNBus.h"
#include "../Display/LSNDisplayClient.h"
#include "../Display/LSNDisplayHost.h"
#include "../Mappers/LSNMapperBase.h"
#include "../Palette/LSNPalette.h"
#include "../System/LSNBussable.h"
#include "../System/LSNInterruptable.h"
#include "../System/LSNTickable.h"
#include "../Utilities/LSNDelayedValue.h"
#include "LSNPpuBase.h"

#include <cmath>
#ifdef LSN_WINDOWS
#include <intrin.h>
#endif	// #ifdef LSN_WINDOWS

// The cycle tables are ~90,000 straight-line stores; optimizing them takes clang/GCC minutes and over 6 gigabytes.
#if defined( __clang__ )
#define LSN_PPU_TABLE_FUNC								__attribute__( (noinline, optnone) )
#elif defined( __GNUC__ )
#define LSN_PPU_TABLE_FUNC								__attribute__( (noinline, optimize( "O0" )) )
#elif defined( _MSC_VER )
#define LSN_PPU_TABLE_FUNC								__declspec( noinline )
#else
#define LSN_PPU_TABLE_FUNC
#endif

#if defined( __SSE__ ) || defined( __x86_64__ ) || defined( _M_X64 ) || defined( _M_IX86 )
#define LSN_PPU_SSE
#include <xmmintrin.h>
#endif	// #if defined( __SSE__ ) || defined( __x86_64__ ) || defined( _M_X64 ) || defined( _M_IX86 )

#define LSN_CTRL_NAMETABLE_X( OBJ )						(OBJ.s.ui8Nametable & 0x01)
#define LSN_CTRL_NAMETABLE_Y( OBJ )						((OBJ.s.ui8Nametable >> 1) & 0x01)

//#define LSN_USE_PHI2

#ifndef LSN_PPU_2007_READ_DELAY
/** The number of PPU cycles from a CPU read of $2007 made while rendering to the PPUDATA state machine's memory read. */
#define LSN_PPU_2007_READ_DELAY							4
#endif	// #ifndef LSN_PPU_2007_READ_DELAY
#define LSN_INT_OAM_DECAY
//#define LSN_GEN_PPU

#ifdef LSN_GEN_PPU
#include "../Utilities/LSNUtilities.h"

#include <map>
#include <string>
#include <vector>
#endif	// #ifdef LSN_GEN_PPU

namespace lsn {

	/**
	 * Class CPpu2C0X
	 * \brief The 2C0X series of PPU's.
	 *
	 * Description: The 2C0X series of PPU's.
	 */
	template <unsigned _tRegCode,
		unsigned _tDotWidth, unsigned _tDotHeight,
		unsigned _tPreRender, unsigned _tRender, unsigned _tPostRender,
		unsigned _tRenderW, unsigned _tBorderW,
		bool _bOddFrameShenanigans, /*double _dPerferredRatio*/ unsigned _uRatioNumer, unsigned _uRatioDenom>
	class CPpu2C0X : public CTickable, public CDisplayClient, public CBussable, public CPpuBase {
	public :
		CPpu2C0X( CCpuBus * _pbBus, CInterruptable * _pnNmiTarget ) :
			CPpuBase( _pbBus ),
			m_pnNmiTarget( _pnNmiTarget ),
			m_ui64Frame( 0 ),
			m_ui64SkipFrameParity( 1 ),
			m_stPowerOnDot( 11 ),
			//m_ui64Cycle( 0 ),
			m_stCurCycle( 0 ),
			m_ui32OamCorruptRows( 0 ),
			m_ui16ShiftPatternLo( 0 ),
			m_ui16ShiftPatternHi( 0 ),
			m_ui16ShiftAttribLo( 0 ),
			m_ui16ShiftAttribHi( 0 ),
			m_ui8NtAtBuffer( 0 ),
			m_ui8NextTileId( 0 ),
			m_ui8NextTileAttribute( 0 ),
			m_ui8NextTileLsb( 0 ),
			m_ui8NextTileMsb( 0 ),
			m_ui8IoBusLatch( 0 ),
			m_ui8StatusPreClear( 0 ),
			m_ui8OamAddr( 0 ),
			m_ui8OamLatch( 0 ),
			m_ui8OamBuffer( 0 ),
			m_ui8Oam2Addr( 0 ),
			m_ui8Oam2SpriteCpyCnt( 0 ),
			//m_dvLeftShowRedGreenDelay( MaskCallback, this ),
			//m_dvLeftShowRedGreenDelay( nullptr, this ),
			//m_dvPpuMaskDelay( nullptr, this ),
			m_dvPpuMaskDelay( MaskCallback, this ),
			m_bRendering( false ),
			m_bShowBg( false ),
			m_bShowSprites( false ),
			m_bAddresLatch( false ),
			m_bSkipDot( false ),
			m_bOam2Overflow( false ),
			m_bOam2Reset( false ) {

#ifdef LSN_INT_OAM_DECAY
			for ( auto I = std::size( m_ui64OamDecay ); I--; ) {
				m_ui64OamDecay[I] = 0ULL;
			}
			m_ui64OamDecayTime = OamDecayRate();
#else
			m_vOamDecay.resize( 256 );
			for ( auto I = m_vOamDecay.size(); I--; ) {
				m_vOamDecay[I] = 1.0f;
			}
			m_fOamDecayFactor = OamDecayFactor();
#ifdef LSN_PPU_SSE
			m_m128OamDecayFactor = _mm_load1_ps( &m_fOamDecayFactor );
#endif	// #ifdef LSN_PPU_SSE
#endif	// #ifdef LSN_INT_OAM_DECAY

#ifdef LSN_GEN_PPU
			GenerateCycleFuncs();
#else
			CreateCycleTable();
#endif	// #ifdef LSN_GEN_PPU
			InitDotFrames( size_t( _tDotWidth ) * _tDotHeight );
		}
		~CPpu2C0X() {
		}


		// == Types.
		/** Sprite-evaluation stages. */
		enum LSN_SPRITE_EVAL_STATE {
			LSN_SES_CHECK_NEXT,							/**< Copies the Y from the next OAM sprite. */
			LSN_SES_ADD_SPRITE,							/**< Copies the remaining 3 bytes from the OAM sprite to the secondary OAM sprite. */
			LSN_SES_OF_SEARCH_ADD_SPRITE,				/**< Reads the remaining 3 bytes of the OAM sprite and then goes to LSN_SES_FINISHED_OAM_LIST. */
			LSN_SES_FINISHED_OAM_LIST,					/**< When evaluation has gone through all of the OAM sprites. */
		};


		// == Functions.
		/**
		 * Performs a single cycle update.
		 */
		virtual void									Tick() {
			//m_dvLeftShowRedGreenDelay.Tick();
			m_dvPpuMaskDelay.Tick();
			m_ui8OamBuffer = m_ui8OamLatch;
			m_ui16CurX = GetCurrentRowPos();
			m_ui16CurY = GetCurrentScanline();
			if LSN_UNLIKELY( m_psStatusPending.ui8Reg ) {
				m_psPpuStatus.ui8Reg |= m_psStatusPending.ui8Reg;
				m_psStatusPending.ui8Reg = 0;
			}
			
#ifdef LSN_INT_OAM_DECAY
#else
#ifdef _DEBUG
			if ( (m_ui64Cycle & (OamDecayRate() - 1)) == 0 ) {
				DecayOam();
			}
#else
			if ( (m_ui64Cycle & (OamDecayRate() - 1)) == 0 ) {
				DecayOam();
			}
#endif	// #ifdef _DEBUG
#endif	// #ifdef LSN_INT_OAM_DECAY
			if LSN_UNLIKELY( m_bDotFrameStart ) { StartDotFrame( m_stCurCycle != 0 ); }
			m_pui16Dots[m_stCurCycle] = BackdropIndex();
			const uint64_t ui64Frame = m_ui64Frame;
			(this->*m_cCycle[m_stCurCycle])();
			if LSN_UNLIKELY( ui64Frame != m_ui64Frame ) { FinishDotFrame( ui64Frame ); }


			
#ifndef LSN_USE_PHI2
			if LSN_UNLIKELY( m_bVAddrPending ) {
				//__assume( 0 );
				if LSN_UNLIKELY( --m_ui8VAddrUpdateCounter == 0 ) {
					//__assume( 0 );
					m_bVAddrPending = false;
					if ( m_bRendering && m_ui16CurY < (_tPreRender + _tRender) ) {
						if ( m_ui16CurX == 257 ) {
							m_paPpuAddrV.ui16Addr &= m_ui16VAddrCopy;
						}
						else if ( m_ui16CurX > 1 && (m_ui16CurX & 0x7) == 0 && (m_ui16CurX <= 256 || m_ui16CurX >= 321) ) {
							m_paPpuAddrV.ui16Addr = (m_ui16VAddrCopy & ~0b0000010000011111) | (m_paPpuAddrV.ui16Addr & m_ui16VAddrCopy & 0b0000010000011111);
						}
						else {
							m_paPpuAddrV.ui16Addr = m_ui16VAddrCopy;
						}
					}
					else {
						m_paPpuAddrV.ui16Addr = m_ui16VAddrCopy;
					}

					m_paPpuAddrT.ui16Addr = m_paPpuAddrV.ui16Addr;
					DriveIdleAddress();
				}
			}

			++m_ui64Cycle;
#endif	// #ifndef LSN_USE_PHI2
			/*m_ui16CurX = GetCurrentRowPos();
			m_ui16CurY = GetCurrentScanline();*/

			if LSN_UNLIKELY( m_ui64DataReadCycle < m_ui64Cycle ) {
				m_bBus.NotifyAddress( m_paPpuAddrV.ui16Addr & 0x3FFF );
				FinishDataRead( m_bBus.Read( m_paPpuAddrV.ui16Addr ) );
			}
			if LSN_UNLIKELY( m_bUpdateVramAddr ) {
				//__assume( 0 );
				UpdateVramAddr();
				m_bUpdateVramAddr = false;
			}
		}

		/**
		 * Performs a single Phi2 cycle update.
		 **/
		virtual void									TickPhi2() {
#ifdef LSN_USE_PHI2
			
			if ( m_bVAddrPending ) {
				if ( --m_ui8VAddrUpdateCounter == 0 ) {
					m_bVAddrPending = false;
					if ( m_bRendering && m_ui16CurY < (_tPreRender + _tRender) ) {
						if ( m_ui16CurX == 257 ) {
							m_paPpuAddrV.ui16Addr &= m_ui16VAddrCopy;
						}
						else if ( m_ui16CurX > 1 && (m_ui16CurX & 0x7) == 0 && (m_ui16CurX <= 256 || m_ui16CurX >= 321) ) {
							m_paPpuAddrV.ui16Addr = (m_ui16VAddrCopy & ~0b0000010000011111) | (m_paPpuAddrV.ui16Addr & m_ui16VAddrCopy & 0b0000010000011111);
						}
						else {
							m_paPpuAddrV.ui16Addr = m_ui16VAddrCopy;
						}
					}
					else {
						m_paPpuAddrV.ui16Addr = m_ui16VAddrCopy;
					}

					m_paPpuAddrT.ui16Addr = m_paPpuAddrV.ui16Addr;
					DriveIdleAddress();
				}
			}

			m_dvPpuMaskDelay.Tick();
			

			++m_ui64Cycle;
#endif	// #ifdef LSN_USE_PHI2
		}

		/**
		 * Resets the PPU to a known state.
		 */
		void											ResetToKnown() {
			ResetAnalog();
			m_bBus.ResetToKnown();
			m_ui64Frame = 0;
			m_ui64Cycle = 0;
			m_paPpuAddrT.ui16Addr = 0;
			m_paPpuAddrV.ui16Addr = 0;
			m_ui8IoBusLatch = 0;
			m_ui16AddressBus = 0;

			m_stCurCycle = m_stPowerOnDot;
			m_ui16CurX = uint16_t( m_stPowerOnDot );
			m_ui16CurY = 0;
			std::memset( &m_asActiveSprites, 0, sizeof( m_asActiveSprites ) );
			ResetDotFrames();
		}

		/**
		 * Performs an "analog" reset, allowing previous data to remain.
		 */
		void											ResetAnalog() {
			m_bBus.ResetAnalog();
			m_pcPpuCtrl.ui8Reg = 0;
			

			//m_pmPpuMask.ui8Reg = 0;
			LSN_PPUMASK pmMaskVal;
			pmMaskVal.ui8Reg = 0;
			m_dvPpuMaskDelay.SetValue( pmMaskVal );
			//m_dvLeftShowRedGreenDelay.SetValue( pmMaskVal );

			m_psPpuStatus.s.ui8SpriteOverflow = 0;
			m_psPpuStatus.s.ui8Sprite0Hit = 0;
			m_psPpuStatus.s.ui8VBlank = 0;
			m_ui8StatusPreClear = 0;
			m_psStatusPending.ui8Reg = 0;
			m_ui32OamCorruptRows = 0;
			m_bOamCorruptAddrHeld = false;
			
			m_pnNmiTarget->ClearNmi();

			m_bAddresLatch = false;
			m_ui8FineScrollX = 0;

			m_ui8OamAddr = 0;
			m_ui8OamLatch = m_ui8OamBuffer = 0;
			m_ui8Oam2Addr = m_ui8Oam2SpriteCpyCnt = 0;
			m_bOam2Overflow = m_bOam2Reset = false;

			m_ui16VAddrCopy = 0;
			m_ui8VAddrUpdateCounter = 0xFF;
			m_bVAddrPending = false;

			m_bSuppressNmi = false;
			m_bUpdateVramAddr = false;
			m_ui64DataReadCycle = ~0ULL;
		}

		/**
		 * Sets the address (dot 0).  Called on every even cycle (by index).  IE 0, 2, 4, 6, 8, etc.  Triggers watchers of A12.
		 **/
		inline void										SetAddressBus() {
			m_ui16AddressBus = m_paPpuAddrV.ui16Addr;
		}

		/**
		 * Reads the address bus and stores the value into the low byte of the address bus.
		 **/
		inline void										ReadAddressBus() {
			uint16_t ui16Addr = (m_ui8AddressBus[0] | (m_paPpuAddrV.ui8Bytes[1] << 8));
			m_bBus.SetFloat( m_ui8AddressBus[0] );	// Open-bus value comes from the low byte of the address bus.
			m_ui8AddressBus[0] = Read( ui16Addr );
		}

		/**
		 * Applies the PPU's memory mapping t the bus.
		 */
		void											ApplyMemoryMap() {
			// == Pattern Tables
			for ( uint32_t I = LSN_PPU_PATTERN_TABLES; I < LSN_PPU_NAMETABLES; ++I ) {
				m_bBus.SetReadFunc( uint16_t( I ), CPpuBus::StdRead, this, uint16_t( ((I - LSN_PPU_PATTERN_TABLES) % LSN_PPU_PATTERN_TABLE_SIZE) + LSN_PPU_PATTERN_TABLES ) );
				m_bBus.SetWriteFunc( uint16_t( I ), CPpuBus::StdWrite, this, uint16_t( ((I - LSN_PPU_PATTERN_TABLES) % LSN_PPU_PATTERN_TABLE_SIZE) + LSN_PPU_PATTERN_TABLES ) );
			}

			// == Nametables
			ApplyVerticalMirroring();

			for ( uint32_t I = LSN_PPU_START; I < LSN_APU_START; I += LSN_PPU ) {
				// 0x2000: PPUCTRL.
				m_pbBus->SetReadFunc( uint16_t( I + 0x00 ), PpuNoRead, this, LSN_PPU_START );
				m_pbBus->SetDebugReadFunc( uint16_t( I + 0x00 ), DebugPpuNoRead, this, LSN_PPU_START );
				m_pbBus->SetWriteFunc( uint16_t( I + 0x00 ), Write2000, this, 0 );

				// 0x2001: PPUMASK.
				m_pbBus->SetReadFunc( uint16_t( I + 0x01 ), PpuNoRead, this, LSN_PPU_START + 0x01 );
				m_pbBus->SetDebugReadFunc( uint16_t( I + 0x01 ), DebugPpuNoRead, this, LSN_PPU_START + 0x01 );
				m_pbBus->SetWriteFunc( uint16_t( I + 0x01 ), Write2001, this, uint16_t( I ) );

				// 0x2002: PPUSTATUS.
				m_pbBus->SetReadFunc( uint16_t( I + 0x02 ), Read2002, this, 0 );
				m_pbBus->SetDebugReadFunc( uint16_t( I + 0x02 ), DebugRead2002, this, 0 );
				m_pbBus->SetWriteFunc( uint16_t( I + 0x02 ), Write2002, this, 0 );

				// 0x2003: OAMADDR.
				m_pbBus->SetReadFunc( uint16_t( I + 0x03 ), PpuNoRead, this, LSN_PPU_START + 0x03 );
				m_pbBus->SetDebugReadFunc( uint16_t( I + 0x03 ), DebugPpuNoRead, this, LSN_PPU_START + 0x03 );
				m_pbBus->SetWriteFunc( uint16_t( I + 0x03 ), Write2003, this, 0 );

				// 0x2004: OAMDATA.
				m_pbBus->SetReadFunc( uint16_t( I + 0x04 ), Read2004, this, 0 );
				m_pbBus->SetDebugReadFunc( uint16_t( I + 0x04 ), DebugRead2004, this, 0 );
				m_pbBus->SetWriteFunc( uint16_t( I + 0x04 ), Write2004, this, 0 );
				m_pbBus->SetDebugWriteFunc( uint16_t( I + 0x04 ), DebugWrite2004, this, 0 );

				// 0x2005: PPUSCROLL.
				m_pbBus->SetReadFunc( uint16_t( I + 0x05 ), PpuNoRead, this, LSN_PPU_START + 0x05 );
				m_pbBus->SetDebugReadFunc( uint16_t( I + 0x05 ), DebugPpuNoRead, this, LSN_PPU_START + 0x05 );
				m_pbBus->SetWriteFunc( uint16_t( I + 0x05 ), Write2005, this, 0 );

				// 0x2006: PPUADDR.
				m_pbBus->SetReadFunc( uint16_t( I + 0x06 ), PpuNoRead, this, LSN_PPU_START + 0x06 );
				m_pbBus->SetDebugReadFunc( uint16_t( I + 0x06 ), DebugPpuNoRead, this, LSN_PPU_START + 0x06 );
				m_pbBus->SetWriteFunc( uint16_t( I + 0x06 ), Write2006, this, 0 );

				// 0x2007: PPUDATA.
				m_pbBus->SetReadFunc( uint16_t( I + 0x07 ), Read2007, this, 0 );
				m_pbBus->SetDebugReadFunc( uint16_t( I + 0x07 ), DebugRead2007, this, 0 );
				m_pbBus->SetWriteFunc( uint16_t( I + 0x07 ), Write2007, this, 0 );
				m_pbBus->SetDebugWriteFunc( uint16_t( I + 0x07 ), DebugWrite2007, this, 0 );
			}
		}

		/**
		 * Applies vertical mirroring to the nametable addresses ([LSN_PPU_NAMETABLES..LSN_PPU_PALETTE_MEMORY]).
		 */
		void											ApplyVerticalMirroring() {
			CMapperBase::ApplyMirroring( LSN_MM_VERTICAL, &m_bBus, this );
#ifdef LSN_WINDOWS
			::OutputDebugStringA( "****** LSN_MM_VERTICAL.\r\n" );
#else
			fprintf( stderr, "%s", "****** LSN_MM_VERTICAL.\r\n" );
#endif	// #ifdef LSN_WINDOWS
		}

		/**
		 * Applies horizontal mirroring to the nametable addresses ([LSN_PPU_NAMETABLES..LSN_PPU_PALETTE_MEMORY]).
		 */
		void											ApplyHorizontalMirroring() {
			CMapperBase::ApplyMirroring( LSN_MM_HORIZONTAL, &m_bBus, this );
#ifdef LSN_WINDOWS
			::OutputDebugStringA( "****** LSN_MM_HORIZONTAL.\r\n" );
#else
			fprintf( stderr, "%s", "****** LSN_MM_HORIZONTAL.\r\n" );
#endif	// #ifdef LSN_WINDOWS
		}

		/**
		 * Applies 4-screens mirroring to the nametable addresses ([LSN_PPU_NAMETABLES..LSN_PPU_PALETTE_MEMORY]).
		 */
		void											ApplyFourScreensMirroring() {
			CMapperBase::ApplyMirroring( LSN_MM_4_SCREENS, &m_bBus, this );
#ifdef LSN_WINDOWS
			::OutputDebugStringA( "****** LSN_MM_4_SCREENS.\r\n" );
#else
			fprintf( stderr, "%s", "****** LSN_MM_4_SCREENS.\r\n" );
#endif	// #ifdef LSN_WINDOWS
		}

		/**
		 * Applies 1-screen mirroring to the nametable addresses ([LSN_PPU_NAMETABLES..LSN_PPU_PALETTE_MEMORY]).
		 */
		void											ApplyOneScreenMirroring() {
			CMapperBase::ApplyMirroring( LSN_MM_1_SCREEN_A, &m_bBus, this );
#ifdef LSN_WINDOWS
			::OutputDebugStringA( "****** LSN_MM_1_SCREEN_A.\r\n" );
#else
			fprintf( stderr, "%s", "****** LSN_MM_1_SCREEN_A.\r\n" );
#endif	// #ifdef LSN_WINDOWS
		}

		/**
		 * Applies 1-screen mirroring to the nametable addresses ([LSN_PPU_NAMETABLES..LSN_PPU_PALETTE_MEMORY]).
		 */
		void											ApplyOneScreenMirroring_B() {
			CMapperBase::ApplyMirroring( LSN_MM_1_SCREEN_B, &m_bBus, this );
#ifdef LSN_WINDOWS
			::OutputDebugStringA( "****** LSN_MM_1_SCREEN_B.\r\n" );
#else
			fprintf( stderr, "%s", "****** LSN_MM_1_SCREEN_B.\r\n" );
#endif	// #ifdef LSN_WINDOWS
		}

		/**
		 * Gets the full X resolution, including off-screen areas.
		 *
		 * \return Returns the full X resolution, including off-screen areas.
		 */
		inline constexpr uint16_t						DotWidth() const { return _tDotWidth; }

		/**
		 * Gets the full Y resolution, including off-screen areas.
		 *
		 * \return Returns the full Y resolution, including off-screen areas.
		 */
		inline constexpr uint16_t						DotHeight() const { return _tDotHeight; }

		/**
		 * Gets the frame count.
		 *
		 * \return Returns the frame count.
		 */
		virtual uint64_t								FrameCount() const { return m_ui64Frame; }

		/**
		 * Sets the phase at which the PPU powers up relative to the CPU and which frames skip a dot.  Takes effect at the next power-on
		 *	(ResetToKnown()).
		 *
		 * \param _poaAlignment The alignment.
		 */
		void											SetPowerOnAlignment( LSN_POWER_ON_ALIGNMENT _poaAlignment ) {
			switch ( _poaAlignment ) {
				case LSN_POA_BIZHAWK : {
					m_stPowerOnDot = 2;
					m_ui64SkipFrameParity = 0;
					break;
				}
				case LSN_POA_BIZHAWK_2_6_3 : {
					m_stPowerOnDot = 4;
					m_ui64SkipFrameParity = 1;
					break;
				}
				default : {
					m_stPowerOnDot = 11;
					m_ui64SkipFrameParity = 1;
					break;
				}
			}
		}

		/**
		 * Gets the number of vertical blanks that have started since the frame counter was last reset:  the frame count, plus 1 once the
		 *	vertical blank of this frame has started.
		 *
		 * \return Returns the number of vertical blanks that have started.
		 */
		inline uint64_t									VBlankCount() const {
			return m_ui64Frame + ((m_stCurCycle >= size_t( (_tPreRender + _tRender + _tPostRender) * _tDotWidth + 1 )) ? 1 : 0);
		}

		/**
		 * Gets the PPU region.
		 *
		 * \return Returns the PPU region.
		 */
		virtual LSN_PPU_METRICS							PpuRegion() const { return static_cast<LSN_PPU_METRICS>(_tRegCode); }

		/**
		 * Gets the number used in the names of the generated cycle functions (LSNGenFuncs*.inl).  These numbers are the region codes from
		 *	before NTSC-J was added, kept so that the generated names never change (every region's functions share this class, so the names
		 *	must stay unique).
		 *
		 * \return Returns the number used in the names of the generated cycle functions.
		 */
		static constexpr unsigned						GenFuncId() {
			switch ( _tRegCode ) {
				case LSN_PM_NTSC_M : { return 0; }
				case LSN_PM_PAL : { return 1; }
				case LSN_PM_DENDY : { return 2; }
				case LSN_PM_PALM : { return 3; }
				case LSN_PM_PALN : { return 4; }
				case LSN_PM_NTSC_J : { return 5; }
				default : { return 6; }
			}
		}

		/**
		 * Gets the name of the region constant, used by the generated cycle tables (LSNCreateCycleTable*.inl) to select their region.  The
		 *	tables must name the region rather than use its number, because the numbers change when regions are added.
		 *
		 * \return Returns the name of the LSN_PPU_METRICS constant for this PPU's region.
		 */
		static constexpr const char *					GenRegionName() {
			switch ( _tRegCode ) {
				case LSN_PM_NTSC_M : { return "LSN_PM_NTSC_M"; }
				case LSN_PM_NTSC_J : { return "LSN_PM_NTSC_J"; }
				case LSN_PM_PAL : { return "LSN_PM_PAL"; }
				case LSN_PM_DENDY : { return "LSN_PM_DENDY"; }
				case LSN_PM_PALM : { return "LSN_PM_PALM"; }
				case LSN_PM_PALN : { return "LSN_PM_PALN"; }
				default : { return "LSN_PM_UNKNOWN"; }
			}
		}

		/**
		 * Gets the current row position.
		 *
		 * \return Returns the current row position.
		 */
		inline uint16_t									GetCurrentRowPos() const { return m_stCurCycle % _tDotWidth; }

		/**
		 * Gets the current scanline.
		 *
		 * \return Returns the current scanline.
		 */
		inline uint16_t									GetCurrentScanline() const { return uint16_t( m_stCurCycle / _tDotWidth ); }

		/**
		 * Gets the current PPU cycle.
		 * 
		 * \return Returns the current PPU cycle.
		 **/
		inline uint64_t									GetCycle() const { return m_ui64Cycle; }

		/**
		 * Gets the PPU bus.
		 *
		 * \return Returns the PPU bus.
		 */
		inline CPpuBus &								GetPpuBus() { return m_bBus; }

		/**
		 * Gets the bytes of the primary OAM.
		 *
		 * \return Returns a pointer to the bytes of the primary OAM.
		 */
		inline uint8_t *								OamBytes() { return m_oOam.ui8Bytes; }

		/**
		 * Gets the size of the primary OAM.
		 *
		 * \return Returns the size of the primary OAM in bytes.
		 */
		static constexpr size_t							OamSize() { return sizeof( LSN_OAM::ui8Bytes ); }

		/**
		 * Gets the display width in pixels.  Used to create render targets.
		 *
		 * \return Returns the pixel width of the display area.
		 */
		virtual uint32_t								DisplayWidth() const { return _tRenderW; }

		/**
		 * Gets the display height in pixels.  Used to create render targets.
		 *
		 * \return Returns the pixel height of the display area.
		 */
		virtual uint32_t								DisplayHeight() const { return _tRender + _tPreRender; }

		/**
		 * Gets the display ratio in pixels.
		 *
		 * \return Returns the ratio of the display area.
		 */
		virtual double									DisplayRatio() const { return double( _uRatioNumer ) / double( _uRatioDenom ); }

		/**
		 * If true, extra room is added to the side of the view to display some debug information.
		 *
		 * \return Returns true in order to add an extra 128 pixels horizontally for debug display, otherwise false.  Defaults to false.
		 */
		virtual bool									DebugSideDisplay() const { return false; }

		/**
		 * Gets a reference to the PPU bus.
		 *
		 * \return Returns a reference to the PPU bus.
		 */
		CPpuBus &										GetBus() { return m_bBus; }

		/**
		 * Gets the palette.
		 *
		 * \return Returns a reference to the palette.
		 */
		LSN_PALETTE &									Palette() { return m_pPalette; }

		/**
		 * Gets the palette as read-only.
		 *
		 * \return Returns a constant reference to the palette.
		 */
		const LSN_PALETTE &								Palette() const { return m_pPalette; }

		/**
		 * Advances the secondary OAM address.  Wrapping past 31 sets the overflow flag, which freezes the address at 0 until it is reset.
		 */
		inline void										IncOam2Addr() {
			if ( !m_bOam2Overflow ) {
				if ( ++m_ui8Oam2Addr == sizeof( m_soSecondaryOam.ui8Bytes ) ) {
					m_ui8Oam2Addr = 0;
					m_bOam2Overflow = true;
				}
			}
		}

		/**
		 * Handles the secondary OAM address reset.  If rendering is on during dot 63, 255, or 339, the address and the overflow flag are
		 *	reset at the end of the following dot.
		 */
		template <bool _bArm>
		inline void LSN_FASTCALL						Pixel_Reset_Oam2() {
			if constexpr ( _bArm ) {
				if ( Oam2Rendering() ) { m_bOam2Reset = true; }
			}
			else if ( m_bOam2Reset ) {
				m_bOam2Reset = false;
				m_ui8Oam2Addr = 0;
				m_bOam2Overflow = false;
			}
		}

		/**
		 * Determines whether rendering is on as far as secondary OAM is concerned (its clear, the sprite fetches, and the address reset).
		 *	These see $2001 changes 1 dot before the rest of the PPU does.
		 *
		 * \return Returns true if background or sprite rendering is enabled for secondary OAM.
		 */
		inline bool										Oam2Rendering() const {
			const LSN_PPUMASK & pmMask = m_dvPpuMaskDelay.template ValueWithDelay<2>();
			return (pmMask.s.ui8ShowBackground | pmMask.s.ui8ShowSprites) != 0;
		}

		/**
		 * Determines whether the sprite being fetched (its Y is in m_ui8SpriteN) is in range of the current scanline.  The pre-render scanline
		 *	is checked as its scanline number & 0xFF (5 on NTSC).
		 *
		 * \return Returns true if the sprite's pattern goes into its shifters, false if they are cleared instead.
		 */
		inline bool										SpriteFetchInRange() const {
			const int32_t i32Row = int32_t( m_ui16CurY & 0xFF ) - int32_t( m_ui8SpriteN );
			return i32Row >= 0 && i32Row < (m_pcPpuCtrl.s.ui8SpriteSize ? 16 : 8);
		}

		/**
		 * Gets the address of the low pattern byte of the sprite being fetched, from its Y (m_ui8SpriteN), tile (m_ui8SpriteM), and attributes
		 *	(m_ui8SpriteAttrib).  The PPUCTRL sprite size and pattern table are read live, so each pattern fetch uses their current values.
		 *
		 * \return Returns the address of the sprite's low pattern byte for the current scanline.
		 */
		inline uint16_t									SpritePatternAddress() const {
			const uint16_t ui16ScanLine = uint16_t( m_ui16CurY );
			if ( !m_pcPpuCtrl.s.ui8SpriteSize ) {
				// 8-by-8.
				if ( !(m_ui8SpriteAttrib & 0x80) ) {
					// No vertical flip.
					return (m_pcPpuCtrl.s.ui8SpriteTileSelect << 12) |
						(m_ui8SpriteM << 4) |
						((ui16ScanLine - m_ui8SpriteN) & 0x7);
				}
				else {
					// Major vertical flippage going on here.
					return (m_pcPpuCtrl.s.ui8SpriteTileSelect << 12) |
						(m_ui8SpriteM << 4) |
						((7 - (ui16ScanLine - m_ui8SpriteN)) & 0x7);
				}
			}
			else {
				// 8-by-16.
				uint8_t ui8PatternLine = uint8_t( ui16ScanLine - m_ui8SpriteN );
				if ( !(m_ui8SpriteAttrib & 0x80) ) {
					// No vertical flip.
					if ( ui8PatternLine < 8 ) {
						// Top half.
						return ((m_ui8SpriteM & 0x01) << 12) |
							((m_ui8SpriteM & 0xFE) << 4) |
							(ui8PatternLine & 0x7);
					}
					else {
						// Bottom half.
						return ((m_ui8SpriteM & 0x01) << 12) |
							(((m_ui8SpriteM & 0xFE) + 1) << 4) |
							(ui8PatternLine & 0x7);
					}
				}
				else {
					// Major vertical flippage going on here.
					if ( ui8PatternLine < 8 ) {
						// Top half (using bottom tile).
						return ((m_ui8SpriteM & 0x01) << 12) |
							(((m_ui8SpriteM & 0xFE) + 1) << 4) |
							((7 - ui8PatternLine) & 0x7);
					}
					else {
						// Bottom half (using top tile).
						return ((m_ui8SpriteM & 0x01) << 12) |
							((m_ui8SpriteM & 0xFE) << 4) |
							((7 - ui8PatternLine) & 0x7);
					}
				}
			}
		}

		/**
		 * Handles clearing secondary OAM during cycles 1-64.  Odd dots load $FF into the OAM buffer and even dots write it to secondary OAM
		 *	(except on the pre-render scanline, where the writes are reads) and advance the secondary OAM address.  Every dot also resets the
		 *	sprite-evaluation state.
		 */
		template <bool _bIsOdd>
		inline void LSN_FASTCALL						Pixel_Clear_Sprite() {
			if ( !Oam2Rendering() ) { return; }
			m_sesStage = LSN_SES_CHECK_NEXT;
			m_ui8Oam2SpriteCpyCnt = 0;
			const bool bPreRender = m_ui16CurY == (_tDotHeight - 1);
			if constexpr ( _bIsOdd ) {
				// Only visible scanlines address primary OAM on odd dots.  The pre-render scanline addresses secondary OAM.
				m_ui8OamLatch = bPreRender ? (m_bRendering ? 0xFF : m_soSecondaryOam.ui8Bytes[m_ui8Oam2Addr]) : ReadOam( m_ui8OamAddr );
			}
			else {
				if ( !bPreRender ) { m_soSecondaryOam.ui8Bytes[m_ui8Oam2Addr] = m_ui8OamLatch; }
				IncOam2Addr();
			}
		}

		/**
		 * Advances the sprite X counters and shifters on dots 2-257 (after the pixel of the previous dot).  Each counter counts down every dot,
		 *	even with rendering off.  Once a counter is 0 its sprite is drawn, and its shifters shift, but only while rendering on a visible
		 *	scanline (never on the pre-render scanline).  After the skipped dot of an odd frame, every shifter shifts and no counter moves.
		 */
		template <bool _bAfterSkip>
		inline void LSN_FASTCALL						Pixel_Shift_Sprite() {
			constexpr uint64_t ui64High = 0x8080808080808080ULL;
			uint64_t ui64Drawn = ~uint64_t( 0 );																	// 0xFF in each byte whose sprite is being drawn.
			if ( !_bAfterSkip || !m_bSkipDot ) {
				const uint64_t ui64X = m_asActiveSprites.ui64X;
				const uint64_t ui64Counting = (((ui64X & ~ui64High) + ~ui64High) | ui64X) & ui64High;				// The high bit of each nonzero counter.
				m_asActiveSprites.ui64X = ui64X - (ui64Counting >> 7);
				ui64Drawn = ((ui64Counting ^ ui64High) >> 7) * 0xFF;
			}
			if LSN_LIKELY( m_bRendering && m_ui16CurY != (_tDotHeight - 1) ) {
				constexpr uint64_t ui64NoCarry = 0xFEFEFEFEFEFEFEFEULL;
				m_asActiveSprites.ui64ShiftLo = (m_asActiveSprites.ui64ShiftLo & ~ui64Drawn) | ((m_asActiveSprites.ui64ShiftLo << 1) & ui64NoCarry & ui64Drawn);
				m_asActiveSprites.ui64ShiftHi = (m_asActiveSprites.ui64ShiftHi & ~ui64Drawn) | ((m_asActiveSprites.ui64ShiftHi << 1) & ui64NoCarry & ui64Drawn);
			}
		}

		/**
		 * Handles populating the secondary OAM buffer during cycles 65-256.
		 */
		template <bool _bIsOdd>
		void LSN_FASTCALL								Pixel_Evaluation_Sprite() {
			if ( !m_bRendering ) { return; }
			if LSN_UNLIKELY( m_ui16CurY == (_tDotHeight - 1) ) {
				// The pre-render scanline addresses secondary OAM on every dot (its writes are reads), nothing is in range, and neither OAMADDR
				//	nor the secondary OAM address changes.
				m_ui8OamLatch = m_soSecondaryOam.ui8Bytes[m_ui8Oam2Addr];
				if LSN_UNLIKELY( m_ui16CurX == 66 ) { m_bSprite0IsInSecondary = false; }
				return;
			}

#define LSN_CUROAM											((m_ui8SpriteN << 2) | m_ui8SpriteM)
#define LSN_RESTORE_OAM										m_ui8OamAddr = LSN_CUROAM
#define LSN_INC_M( BY, CARRY )								m_ui8SpriteM += (BY); if constexpr ( CARRY ) { m_ui8SpriteN += m_ui8SpriteM >> 2; } m_ui8SpriteM &= 0b11; LSN_RESTORE_OAM
#define LSN_INC_N( BY )										m_ui8SpriteN += (BY); LSN_RESTORE_OAM
#define LSN_WRITE_OAM2( VAL )								m_soSecondaryOam.ui8Bytes[m_ui8Oam2Addr] = (VAL)
#define LSN_READ_OAM2										m_soSecondaryOam.ui8Bytes[m_ui8Oam2Addr]


			if constexpr ( _bIsOdd ) {
				m_ui8OamLatch = ReadOam( m_ui8OamAddr );	// Sprite's Y.  Hopefully.
			}
			else {
				m_ui8OamAddrPreEval = m_ui8OamAddr;
				m_ui16OamEvalX = m_ui16CurX;
				m_ui8SpriteN = m_ui8OamAddr >> 2;
				m_ui8SpriteM = m_ui8OamAddr & 0b11;

				int16_t i16ScanLine = int16_t( m_ui16CurY );
				if LSN_UNLIKELY( m_ui16CurX == 66 ) {
					// Sprite 0 is on the next scanline if the byte being evaluated is in range (never once the search has finished).
					const int16_t i16Diff = i16ScanLine - int16_t( m_ui8OamLatch );
					m_bSprite0IsInSecondary = m_sesStage != LSN_SES_FINISHED_OAM_LIST && i16Diff >= 0 && i16Diff < (m_pcPpuCtrl.s.ui8SpriteSize ? 16 : 8);
				}
				switch ( m_sesStage ) {
					case LSN_SES_CHECK_NEXT : {
						/** On even cycles, data is written to secondary OAM (unless secondary OAM is full, in which case it will read the value in secondary OAM instead). */
						if ( !m_bOam2Overflow ) {
							/** 1. Starting at n = 0, read a sprite's Y-coordinate (OAM[n][0], copying it to the next open slot in secondary OAM (unless 8 sprites have been found, in which case the write is ignored). */
							LSN_WRITE_OAM2( m_ui8OamLatch );
							/** 1a. If Y-coordinate is in range, copy remaining bytes of sprite data (OAM[n][1] thru OAM[n][3]) into secondary OAM. */
							int16_t i16Diff = i16ScanLine - int16_t( m_ui8OamLatch );

							if ( i16Diff >= 0 && i16Diff < (m_pcPpuCtrl.s.ui8SpriteSize ? 16 : 8) ) {
								// Move to the copy stage.
								m_sesStage = LSN_SES_ADD_SPRITE;
								m_ui8Oam2SpriteCpyCnt = 3;	// Copy 3 bytes.
								IncOam2Addr();				// Starting at the next index.
								LSN_INC_M( 1, true );
								break;
							}
							else {
								// Sprite is of no interest.
								/** 2. Increment n. */
								LSN_INC_N( 1 );

								/** 2a. If n has overflowed back to zero (all 64 sprites evaluated), go to 4. */
								if ( (m_ui8SpriteN & ~0b11000000) == 0 ) {
									m_sesStage = LSN_SES_FINISHED_OAM_LIST;
								}
								/** 2b. If less than 8 sprites have been found, go to 1. */
								// Implicit.
								/** 2c. If exactly 8 sprites have been found, disable writes to secondary OAM because it is full. This causes sprites in back to drop out. */
								// Implicit.
							}
						}
						else {
							/** 3. Starting at m = 0, evaluate OAM[n][m] as a Y-coordinate.*/

							// Writes to OAM2 have been disabled.  8 sprites have been found.  Note that doing this before the scanline check below means
							//	that OAM[n][m] is't being used as a Y-coordinate, but rather whatever is in OAM2 at the current index is.  Is this correct?  Shouldn't be.
							//m_ui8OamLatch = LSN_READ_OAM2;

							// Check for overflow.
							int16_t i16Diff = i16ScanLine - int16_t( m_ui8OamLatch );

							m_ui8OamLatch = LSN_READ_OAM2;

							if ( i16Diff >= 0 && i16Diff < (m_pcPpuCtrl.s.ui8SpriteSize ? 16 : 8) ) {
								// Overflow.
								m_psStatusPending.s.ui8SpriteOverflow = true;
								
								// Move to the fake copy stage.
								m_sesStage = LSN_SES_OF_SEARCH_ADD_SPRITE;
								m_ui8Oam2SpriteCpyCnt = 3;	// Copy 3 bytes.  Not a real copy; the secondary OAM address is frozen.
								LSN_INC_M( 1, true );
								break;
							}
							else {
								/** 3b. If the value is not in range, increment n and m (without carry). If n overflows to 0, go to 4; otherwise go to 3. */
								LSN_INC_M( 1, false );
								LSN_INC_N( 1 );
								if ( (m_ui8SpriteN & ~0b11000000) == 0 ) {
									m_sesStage = LSN_SES_FINISHED_OAM_LIST;
								}
								else {
									m_sesStage = LSN_SES_CHECK_NEXT;
								}
								break;
							}
						}
						break;
					}
					case LSN_SES_ADD_SPRITE : {
						/** 1a. If Y-coordinate is in range, copy remaining bytes of sprite data (OAM[n][1] thru OAM[n][3]) into secondary OAM. */
						LSN_WRITE_OAM2( m_ui8OamLatch );
						IncOam2Addr();
						// TEST.
						//if ( --m_ui8Oam2SpriteCpyCnt == 0 ) {
						//	// Copied the desired amount.
						//	++m_ui8SpriteCount;
						//	m_sesStage = LSN_SES_CHECK_NEXT;
						//}
						bool bDone = (--m_ui8Oam2SpriteCpyCnt == 0);

						LSN_INC_M( 1, true );

						// TEST.
						if ( bDone ) {
							// The X goes through the same in-range check as a Y.  If it is out of range, m is cleared, so a misaligned OAMADDR
							//	re-aligns (+1 & $FC).
							const int16_t i16Diff = i16ScanLine - int16_t( m_ui8OamLatch );
							if LSN_LIKELY( !(i16Diff >= 0 && i16Diff < (m_pcPpuCtrl.s.ui8SpriteSize ? 16 : 8)) ) {
								m_ui8SpriteM = 0;
								LSN_RESTORE_OAM;
							}
							// Check for overflow before returning to the search loop.
							if ( (m_ui8SpriteN & ~0b11000000) == 0 ) {
								m_sesStage = LSN_SES_FINISHED_OAM_LIST;
							}
							else {
								m_sesStage = LSN_SES_CHECK_NEXT;
							}
						}
						break;
					}
					case LSN_SES_OF_SEARCH_ADD_SPRITE : {
						// This is a fake copy.  After 8 sprites are found:
						/** 3a. If the value is in range, set the sprite overflow flag in $2002 and read the next 3 entries of OAM (incrementing 'm' after each byte and incrementing 'n' when 'm' overflows); if m = 3, increment n. */
						// TEST.
						bool bDone = (--m_ui8Oam2SpriteCpyCnt == 0);
						//if ( --m_ui8Oam2SpriteCpyCnt == 0 ) {
						//	// Copied the desired amount.
						//	m_sesStage = LSN_SES_CHECK_NEXT;
						//}
						m_ui8OamLatch = LSN_READ_OAM2;
						LSN_INC_M( 1, true );

						if ( bDone ) {
							// The 3rd byte clears m without a carry, and the search ends (the 9th sprite stops the n/m bug).
							m_ui8SpriteM = 0;
							LSN_RESTORE_OAM;
							m_sesStage = LSN_SES_FINISHED_OAM_LIST;
						}
						break;
					}
					case LSN_SES_FINISHED_OAM_LIST : {
						/** 4. Attempt (and fail) to copy OAM[n][0] into the next free slot in secondary OAM, and increment n (repeat until HBLANK is reached) */
						m_ui8OamLatch = LSN_READ_OAM2;
						m_ui8SpriteM = 0;
						LSN_INC_N( 1 );
						break;
					}
				}

			}

#undef LSN_READ_OAM2
#undef LSN_WRITE_OAM2
#undef LSN_INC_N
#undef LSN_INC_M
#undef LSN_RESTORE_OAM
#undef LSN_CUROAM
		}

		/**
		 * Handles fetching sprites (copying from secondary OAM to the current-line shifters during cycles 257-320.
		 */
		template <unsigned _uSpriteIdx, unsigned _uStage>
		inline void LSN_FASTCALL						Pixel_Fetch_Sprite() {
			if ( !Oam2Rendering() ) { return; }
			m_bSprite0IsInSecondaryThisLine = m_bSprite0IsInSecondary;
			// Secondary OAM is read through a 1-dot buffer, so each dot works on the byte read on the previous dot.  The address advances on the
			//	first 3 dots and the last dot of each 8-dot slot; while it is frozen (overflowed), every byte comes from the same address.
			const uint8_t ui8Buffer = m_ui8OamLatch;
			m_ui8OamLatch = m_soSecondaryOam.ui8Bytes[m_ui8Oam2Addr];
			// 1-4: Read the Y-coordinate, tile number, attributes, and X-coordinate of the selected sprite from secondary OAM
			if constexpr ( _uStage == 1 ) {
				m_ui8SpriteN = ui8Buffer;
				m_bSpriteFetchInRange = SpriteFetchInRange();
			}
			if constexpr ( _uStage == 2 ) {
				m_ui8SpriteM = ui8Buffer;
			}
			if constexpr ( _uStage == 3 ) {
				m_ui8SpriteAttrib = m_asActiveSprites.ui8Latch[_uSpriteIdx] = ui8Buffer;
			}
			if constexpr ( _uStage <= 2 || _uStage == 7 ) {
				IncOam2Addr();
			}


			// ========================
			// Sprite LSB.
			// ========================
			// Pretty famous bit-flipper: https://stackoverflow.com/questions/2602823/in-c-c-whats-the-simplest-way-to-reverse-the-order-of-bits-in-a-byte
			auto FlipBits = []( uint8_t _ui8Byte ) {
				_ui8Byte = ((_ui8Byte & 0xF0) >> 4) | ((_ui8Byte & 0x0F) << 4);
				_ui8Byte = ((_ui8Byte & 0xCC) >> 2) | ((_ui8Byte & 0x33) << 2);
				_ui8Byte = ((_ui8Byte & 0xAA) >> 1) | ((_ui8Byte & 0x55) << 1);
				return _ui8Byte;

			};
			// 5-8: Read the X-coordinate of the selected sprite from secondary OAM 4 times (while the PPU fetches the sprite tile data)
			if constexpr ( _uStage == 4 ) {
				m_asActiveSprites.ui8X[_uSpriteIdx] = ui8Buffer;
				m_ui16SpritePatternTmp = SpritePatternAddress();
				uint8_t ui8Bits = Read( m_ui16SpritePatternTmp );
				if ( m_bSpriteFetchInRange ) {
					if ( m_ui8SpriteAttrib & 0x40 ) {
						ui8Bits = FlipBits( ui8Bits );
					}
					m_asActiveSprites.ui8ShiftLo[_uSpriteIdx] = ui8Bits;
				}
				else {
					m_asActiveSprites.ui8ShiftLo[_uSpriteIdx] = 0;
				}
			}


			// ========================
			// Sprite MSB.
			// ========================
			if constexpr ( _uStage == 6 ) {
				m_ui16SpritePatternTmp = SpritePatternAddress();
				uint8_t ui8Bits = Read( (m_ui16SpritePatternTmp + 8) );			// Empty slots are fetched too (see above).
				if ( m_bSpriteFetchInRange ) {
					if ( m_ui8SpriteAttrib & 0x40 ) {
						ui8Bits = FlipBits( ui8Bits );
					}
					m_asActiveSprites.ui8ShiftHi[_uSpriteIdx] = ui8Bits;
				}
				else {
					m_asActiveSprites.ui8ShiftHi[_uSpriteIdx] = 0;
				}
			}
		}

		/**
		 * Handles dots 321-340, where the secondary OAM buffer keeps reading at the secondary OAM address.
		 */
		inline void LSN_FASTCALL						Pixel_Idle_Sprite() {
			if ( Oam2Rendering() ) {
				m_ui8OamLatch = m_soSecondaryOam.ui8Bytes[m_ui8Oam2Addr];
			}
		}

		/**
		 * Writing to 0x2000 (PPUCTRL).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write2000( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			bool bPrevNmi = ppPpu->m_pcPpuCtrl.s.ui8Nmi != 0;
			ppPpu->SetIoBus( ppPpu->m_pcPpuCtrl.ui8Reg = _ui8Val );
			ppPpu->m_paPpuAddrT.s.ui16NametableX = LSN_CTRL_NAMETABLE_X( ppPpu->m_pcPpuCtrl );
			ppPpu->m_paPpuAddrT.s.ui16NametableY = LSN_CTRL_NAMETABLE_Y( ppPpu->m_pcPpuCtrl );
			ppPpu->GlitchyVUpdate( ppPpu->m_ui8IoBusLatch << 10, 0x0400 );
			if ( !ppPpu->m_pcPpuCtrl.s.ui8Nmi ) {
				ppPpu->m_pnNmiTarget->ClearNmi();
			}
			else if ( (ppPpu->m_pcPpuCtrl.s.ui8Nmi && !bPrevNmi) && ppPpu->m_psPpuStatus.s.ui8VBlank ) {
				int16_t i16AdjustedX = ppPpu->m_ui16CurX;
				int16_t i16AdjustedY = ppPpu->m_ui16CurY;
				ppPpu->AdjustScanlineBack( i16AdjustedX, i16AdjustedY );

				/*constexpr int32_t i32TargetIdx = ((_tDotHeight - 1) * _tDotWidth) + 1;
				int32_t i32CurIdx = (i16AdjustedY * _tDotWidth + i16AdjustedX);*/

				constexpr int32_t i32TargetClearIdx = ((_tDotHeight - 1) * _tDotWidth) + 1;
				constexpr int32_t i32TargetSetIdx = ((_tPreRender + _tRender + _tPostRender) * _tDotWidth) + 1;
    
				int32_t i32CurIdx = (i16AdjustedY * _tDotWidth + i16AdjustedX);

				int32_t i32ClearDif = i32CurIdx - i32TargetClearIdx;
				int32_t i32SetDif = i32CurIdx - i32TargetSetIdx;

				if ( i32ClearDif == 1 || i32SetDif == 1 ) {
					// If the NMI flag is enabled on the exact same cycle the VBLANK flag is cleared OR set, no NMI is generated.
				}
				else {
					ppPpu->TriggerNmi();
				}

				//int32_t i32Dif = i32CurIdx - i32TargetIdx;
				//if ( i32Dif == 0 /*|| i32Dif == 1 || i32Dif == 2*/ ) {
				//	// Do not trigger NMI.
				//}
				//else {
				//	ppPpu->TriggerNmi();
				//}
				/*if ( i32Dif == -1 ) {
					ppPpu->m_pcPpuCtrl.s.ui8Nmi = false;
					ppPpu->TriggerNmi();
					ppPpu->m_pcPpuCtrl.s.ui8Nmi = true;
				}
				else {
					ppPpu->TriggerNmi();
				}*/
			}
		}

		/**
		 * Writing to 0x2001 (PPUMASK).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write2001( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			//uint8_t ui8Last = ppPpu->m_pbBus->GetFloat();
			LSN_PPUMASK pmTmp;
			ppPpu->SetIoBus( pmTmp.ui8Reg = _ui8Val );
			ppPpu->m_dvPpuMaskDelay.WriteWithDelay( pmTmp );
			//ppPpu->m_dvLeftShowRedGreenDelay.WriteWithDelay( pmTmp );
			/*char szBuffer[256];
			std::sprintf( szBuffer, "Write2001: %.2X Frame: %u [%u,%u]\r\n", _ui8Val, uint32_t( ppPpu->m_ui64Frame ), ppPpu->GetCurrentRowPos(), ppPpu->GetCurrentScanline() );
			::OutputDebugStringA( szBuffer );*/
		}

		/**
		 * Reading from 0x2002 (PPUMASK) (resets the v-blank flag).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read2002( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			uint8_t ui8Status = ppPpu->m_psPpuStatus.ui8Reg;
			{
				int16_t i16AdjustedX = ppPpu->m_ui16CurX;
				int16_t i16AdjustedY = ppPpu->m_ui16CurY;
				ppPpu->AdjustScanlineBack( i16AdjustedX, i16AdjustedY );

				constexpr int32_t i32TargetIdx = ((_tPreRender + _tRender + _tPostRender) * _tDotWidth) + 1;	// Scanline 241, dot 1.
				int32_t i32CurIdx = (i16AdjustedY * _tDotWidth + i16AdjustedX);

				int32_t i32Dif = i32CurIdx - i32TargetIdx;
				/*bool bRegPass = false;
				if constexpr ( _tRegCode == LSN_PM_PAL ) {
					bRegPass = (i32Dif == -1);
				}*/
				
				if ( /*bRegPass ||*/ i32Dif == -1 ) {
					// Reading one PPU clock before reads it as clear and never sets the flag or generates NMI for that frame.
					ppPpu->m_bSuppressNmi = true;
					ppPpu->m_psPpuStatus.s.ui8VBlank = 0;
				}
				else if ( i32Dif == 0 || i32Dif == 1 ) {
					// Reading on the same PPU clock or one later reads it as set, clears it, and suppresses the NMI for that frame.
					ppPpu->m_bSuppressNmi = true;
					ppPpu->m_psPpuStatus.s.ui8VBlank = 1;
				}

				ui8Status = ppPpu->m_psPpuStatus.ui8Reg;

				// VBLANK CLEAR.
				constexpr int32_t i32ClearIdx = ((_tDotHeight - 1) * _tDotWidth) + 1;							// Pre-render scanline, dot 1.
				int32_t i32ClearDif = i32CurIdx - i32ClearIdx;
				
				if ( i32ClearDif == -1 ) {
					ui8Status = (ui8Status & 0x7F) | (ppPpu->m_ui8StatusPreClear & 0x80);
				}
			}


			_ui8Ret = ppPpu->SetIoBus( ui8Status, 0xE0 );
			// Reads cause the v-blank flag to reset.
			ppPpu->m_psPpuStatus.s.ui8VBlank = 0;
			ppPpu->m_pnNmiTarget->ClearNmi();
			// The address latch also gets reset.
			ppPpu->m_bAddresLatch = false;
		}

		/**
		 * Writing to 0x2002 (PPUSTATUS).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write2002( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			ppPpu->SetIoBus( _ui8Val );
		}

		/**
		 * Writing to 0x2003 (OAMADDR).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write2003( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			ppPpu->m_bOamCorruptAddrHeld = false;
			ppPpu->SetIoBus( ppPpu->m_ui8OamAddr = _ui8Val );
		}

		/**
		 * Reading from 0x2004 (OAMDATA).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read2004( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			//uint16_t ui16Scan = ppPpu->m_ui16CurY;

			int16_t i16AdjustedX = ppPpu->m_ui16CurX;
			int16_t i16AdjustedY = ppPpu->m_ui16CurY;
			ppPpu->AdjustScanlineBack( i16AdjustedX, i16AdjustedY );
			ppPpu->AdjustScanlineBack( i16AdjustedX, i16AdjustedY );


			// If the scanline is NOT (>= 0 and < 240, or -1).
			if ( !(ppPpu->m_bRendering && (i16AdjustedY < (_tPreRender + _tRender) || i16AdjustedY == (_tDotHeight - 1))) ) {
				ppPpu->SetIoBus( ppPpu->ReadOam( ppPpu->m_ui8OamAddr ) );
			}
			else {
				// During rendering, $2004 returns the OAM buffer.
				ppPpu->SetIoBus( ppPpu->m_ui8OamBuffer );
			}
			_ui8Ret = ppPpu->m_ui8IoBusLatch;
		}

		/**
		 * Writing to 0x2004 (OAMDATA).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write2004( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			uint16_t ui16Scan = ppPpu->m_ui16CurY;
			ppPpu->m_bOamCorruptAddrHeld = false;
			// If the scanline is (>= 0 and < 240, or -1).
			if ( ppPpu->m_bRendering && (ui16Scan < (_tPreRender + _tRender) || ui16Scan == (_tDotHeight - 1)) ) {
				ppPpu->m_ui8OamAddr = (ppPpu->m_ui8OamAddr + 4) & 0xFC;
				return;
			}
			ppPpu->SetIoBus( ppPpu->WriteOam( ppPpu->m_ui8OamAddr++, _ui8Val ) );
		}

		/**
		 * Writing to 0x2005 (PPUSCROLL).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write2005( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			ppPpu->SetIoBus( _ui8Val );
			if ( !ppPpu->m_bAddresLatch ) {
				if constexpr ( _tRegCode == LSN_PM_NTSC_M || _tRegCode == LSN_PM_NTSC_J ) {
					const uint8_t ui8StaleFineX = ppPpu->m_pbBus->GetFloat() & 0x7;
					if ( ui8StaleFineX != ppPpu->m_ui8FineScrollX && ppPpu->m_prLastPixel.ui64Cycle + 1 == ppPpu->m_ui64Cycle ) {
						ppPpu->RedoLastPixel( ui8StaleFineX );
					}
				}
				ppPpu->m_ui8FineScrollX = _ui8Val & 0x7;
				ppPpu->m_paPpuAddrT.s.ui16CourseX = _ui8Val >> 3;
				ppPpu->GlitchyVUpdate( ppPpu->m_ui8IoBusLatch >> 3, 0x001F );
			}
			else {
				ppPpu->m_paPpuAddrT.s.ui16FineY = _ui8Val & 0x7;
				ppPpu->m_paPpuAddrT.s.ui16CourseY = _ui8Val >> 3;
			}
			ppPpu->m_bAddresLatch ^= 1;
		}

		/**
		 * Writing to 0x2006 (PPUADDR).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write2006( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			// Write top 8 bits first.  Easily acheived by flipping the latch before writing.
			ppPpu->SetIoBus( _ui8Val );
			ppPpu->m_bAddresLatch ^= 1;
			ppPpu->m_paPpuAddrT.ui8Bytes[ppPpu->m_bAddresLatch] = _ui8Val;
			if ( !ppPpu->m_bAddresLatch ) {
				// ppPpu->m_bAddresLatch was 1 when we came here, flipped at the start.  This is the 2nd write.
				ppPpu->m_ui16VAddrCopy = ppPpu->m_paPpuAddrT.ui16Addr;
				ppPpu->m_ui8VAddrUpdateCounter = 3;
				ppPpu->m_bVAddrPending = true;
			}
			else {
				ppPpu->m_paPpuAddrT.ui16Addr &= (ppPpu->m_bBus.Size() - 1);
				ppPpu->GlitchyVUpdate( ppPpu->m_ui8IoBusLatch << 8, 0x0C00 );
			}
		}

		/**
		 * Reading from 0x2007 (PPUDATA) (PPU bus memory/PPUDATA).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						Read2007( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			uint16_t ui16Addr = ppPpu->m_paPpuAddrV.ui16Addr & (LSN_PPU_MEM_FULL_SIZE - 1);
			// TODO: Pre-G PPUs don't let you read palette RAM at all. Reading from $3F00-3FFF are normal PPU bus reads like any other.
			// The $3F00-3FFF palette RAM interface only exists:
			//	To the CPU when writing to $2007 (all PPUs)
			//	To the CPU when reading $2007 (G, H, PAL)
			//	To the PPU when drawing the screen with rendering disabled

			/*ppPpu->g_bDoDebugPrint = true;
			char szBuffer[256];
			std::sprintf( szBuffer, "Read2007: Frame: %u [%u,%u]  V.addr = %.4X\r\n", uint32_t( ppPpu->m_ui64Frame ), ppPpu->GetCurrentScanline(), ppPpu->GetCurrentRowPos(), ppPpu->m_paPpuAddrV.ui16Addr );
			::OutputDebugStringA( szBuffer );*/

			if ( ui16Addr >= LSN_PPU_PALETTE_MEMORY ) {
				// Palette memory is placed on the bus and returned immediately.
				uint16_t ui16Mirrored = uint16_t( ((ui16Addr - LSN_PPU_PALETTE_MEMORY) & (LSN_PPU_PALETTE_MEMORY_SIZE - 1)) );
				if ( (ui16Mirrored & 0x03) == 0x00 ) {
					ui16Mirrored = ui16Mirrored & ~0x0010;
				}
				_ui8Ret = ppPpu->SetIoBus( ppPpu->m_ui8PaletteRam[ui16Mirrored] & (ppPpu->m_dvPpuMaskDelay.MostRecentValue().s.ui8Greyscale ? 0x30 : 0x3F), 0x3F );
				if ( ppPpu->FetchingNow() ) {
					ppPpu->BeginDataRead();
					return;
				}
				ppPpu->m_ui8DataBuffer = ppPpu->Read<true>( ui16Addr );
				
			}
			else {
				// For every other address the floating-bus contents are returned and the floater is updated with the requested value
				//	to be fetched on the next read.
				_ui8Ret = ppPpu->SetIoBus( ppPpu->m_ui8DataBuffer );
				if ( ppPpu->FetchingNow() ) {
					ppPpu->BeginDataRead();
					return;
				}
				ppPpu->m_ui8DataBuffer = ppPpu->Read<true>( ui16Addr );
			}
			//ppPpu->UpdateVramAddr();
			ppPpu->m_bUpdateVramAddr = true;
		}

		/**
		 * Writing to 0x2007 (PPUDATA) (PPU bus memory/PPUDATA).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						Write2007( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			// g_bDoDebugPrint
			/*char szBuffer[256];
			std::sprintf( szBuffer, "Write2007: %.2X Frame: %u [%u,%u]  V.addr = %.4X\r\n", _ui8Val, uint32_t( ppPpu->m_ui64Frame ), ppPpu->GetCurrentScanline(), ppPpu->GetCurrentRowPos(), ppPpu->m_paPpuAddrV.ui16Addr );
			::OutputDebugStringA( szBuffer );*/

			uint16_t ui16Addr = ppPpu->m_paPpuAddrV.ui16Addr & (LSN_PPU_MEM_FULL_SIZE - 1);
			ppPpu->m_bBus.NotifyAddress( ui16Addr );
			if ( ui16Addr >= LSN_PPU_PALETTE_MEMORY ) {
				ppPpu->WritePalette( ui16Addr, _ui8Val );
			}
			else {
				ppPpu->m_bBus.Write( ui16Addr, _ui8Val );
			}
			ppPpu->SetIoBus( _ui8Val );
			//ppPpu->UpdateVramAddr();
			ppPpu->m_bUpdateVramAddr = true;
		}

		/**
		 * Reading from a write-only address (returns the IO bus contents and fills the bus with the contents at the address).
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						PpuNoRead( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			_ui8Ret = ppPpu->IoBus();
		}

		/**
		 * Debug read of a write-only PPU register:  the I/O bus, without storing its decay.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						DebugPpuNoRead( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			const CPpu2C0X * ppPpu = reinterpret_cast<const CPpu2C0X *>(_pvParm0);
			_ui8Ret = ppPpu->PeekIoBus();
		}

		/**
		 * Debug read of $2002:  the status bits and the I/O bus, without clearing vblank, the NMI, or the write toggle.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						DebugRead2002( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			const CPpu2C0X * ppPpu = reinterpret_cast<const CPpu2C0X *>(_pvParm0);
			_ui8Ret = uint8_t( (ppPpu->m_psPpuStatus.ui8Reg & 0xE0) | (ppPpu->PeekIoBus() & 0x1F) );
		}

		/**
		 * Debug read of $2004:  the OAM byte at OAMADDR (or the OAM buffer while rendering), without refreshing the I/O bus or OAM decay.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						DebugRead2004( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			const CPpu2C0X * ppPpu = reinterpret_cast<const CPpu2C0X *>(_pvParm0);
			const uint16_t ui16Scan = ppPpu->m_ui16CurY;
			if ( ppPpu->m_bRendering && (ui16Scan < (_tPreRender + _tRender) || ui16Scan == (_tDotHeight - 1)) ) {
				_ui8Ret = ppPpu->m_ui8OamBuffer;
			}
			else {
				_ui8Ret = ppPpu->m_oOam.ui8Bytes[ppPpu->m_ui8OamAddr];
			}
		}

		/**
		 * Debug read of $2007:  the value a read would return (the read buffer, or palette RAM with I/O bus bits 7-6), without refilling the
		 *	buffer, advancing the VRAM address, or notifying the PPU bus's address watcher.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to read from _pui8Data.  It is not constant because sometimes reads do modify status registers etc.
		 * \param _pui8Data The buffer from which to read.
		 * \param _ui8Ret The read value.
		 */
		static void LSN_FASTCALL						DebugRead2007( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t &_ui8Ret ) {
			const CPpu2C0X * ppPpu = reinterpret_cast<const CPpu2C0X *>(_pvParm0);
			const uint16_t ui16Addr = ppPpu->m_paPpuAddrV.ui16Addr & (LSN_PPU_MEM_FULL_SIZE - 1);
			if ( ui16Addr >= LSN_PPU_PALETTE_MEMORY ) {
				uint16_t ui16Mirrored = uint16_t( ((ui16Addr - LSN_PPU_PALETTE_MEMORY) & (LSN_PPU_PALETTE_MEMORY_SIZE - 1)) );
				if ( (ui16Mirrored & 0x03) == 0x00 ) {
					ui16Mirrored = ui16Mirrored & ~0x0010;
				}
				uint8_t ui8Pal = ppPpu->m_ui8PaletteRam[ui16Mirrored] & (ppPpu->m_dvPpuMaskDelay.MostRecentValue().s.ui8Greyscale ? 0x30 : 0x3F);
				_ui8Ret = uint8_t( (ppPpu->PeekIoBus() & 0xC0) | ui8Pal );
			}
			else {
				_ui8Ret = ppPpu->m_ui8DataBuffer;
			}
		}

		/**
		 * Debug write of $2004:  stores to OAM at OAMADDR without incrementing OAMADDR or refreshing the I/O bus.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						DebugWrite2004( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			ppPpu->m_oOam.ui8Bytes[ppPpu->m_ui8OamAddr] = _ui8Val;
		}

		/**
		 * Debug write of $2007:  stores to VRAM (through the PPU bus's debug accessors) or palette RAM at the VRAM address, without advancing
		 *	the address, refreshing the I/O bus, or notifying the address watcher.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						DebugWrite2007( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			const uint16_t ui16Addr = ppPpu->m_paPpuAddrV.ui16Addr & (LSN_PPU_MEM_FULL_SIZE - 1);
			if ( ui16Addr >= LSN_PPU_PALETTE_MEMORY ) {
				ppPpu->WritePalette( ui16Addr, _ui8Val );
			}
			else {
				ppPpu->m_bBus.DebugWrite( ui16Addr, _ui8Val );
			}
		}

		/**
		 * A function usable for addresses that can't be written on the PPU.
		 *
		 * \param _pvParm0 A data value assigned to this address.
		 * \param _ui16Parm1 A 16-bit parameter assigned to this address.  Typically this will be the address to write to _pui8Data.
		 * \param _pui8Data The buffer to which to write.
		 * \param _ui8Val The value to write.
		 */
		static void LSN_FASTCALL						PpuNoWrite( void * _pvParm0, uint16_t /*_ui16Parm1*/, uint8_t * /*_pui8Data*/, uint8_t _ui8Val ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm0);
			ppPpu->SetIoBus( _ui8Val );
		}


	protected :
		// == Types.
		/** Function pointer for per-cycle work. */
		typedef void (LSN_FASTCALL CPpu2C0X:: *			PfCycles)();

		/** The PPUCTRL register. */
		struct LSN_PPUCTRL {
			union {
				struct {
					uint8_t								ui8Nametable			: 2;					/**< Base nametable address. */
					uint8_t								ui8IncrementMode		: 1;					/**< VRAM address-increment per CPU read/write of PPUDATA. */
					uint8_t								ui8SpriteTileSelect		: 1;					/**< Sprite pattern table address for 8-by-8 tiles. */
					uint8_t								ui8BackgroundTileSelect	: 1;					/**< Background pattern table. */
					uint8_t								ui8SpriteSize			: 1;					/**< Sprite size (0 = 8-by-8, 1 = 8-by-16). */
					uint8_t								ui8Slave				: 1;					/**< Master/slave setting. */
					uint8_t								ui8Nmi					: 1;					/**< Generate an NMI at the start of v-blank (0 = no, 1 = yes). */
				}										s;

				uint8_t									ui8Reg;											/**< Register as a uint8_t. */
			};
		};

		/** The PPUMASK register. */
		struct LSN_PPUMASK {
			union {
				struct {
					uint8_t								ui8Greyscale			: 1;					/**< 0 = color, 1 = greyscale. */
					uint8_t								ui8LeftBackground		: 1;					/**< Show the background in the left-most 8 pixels. */
					uint8_t								ui8LeftSprites			: 1;					/**< Show sprites in the left-most 8 pixels. */
					uint8_t								ui8ShowBackground		: 1;					/**< Show the background. */
					uint8_t								ui8ShowSprites			: 1;					/**< Show sprites. */
					uint8_t								ui8RedEmph				: 1;					/**< Emphasize red (green on PAL/Dendy). */
					uint8_t								ui8GreenEmph			: 1;					/**< Emphasize green (red on PAL/Dendy). */
					uint8_t								ui8BlueEmph				: 1;					/**< Emphasize blue. */
				}										s;

				uint8_t									ui8Reg;											/**< Register as a uint8_t. */
			};
		};

		/** The PPUSTATUS register. */
		struct LSN_PPUSTATUS {
			union {
				struct {
					uint8_t								ui8OpenBus				: 5;					/**< Unused bits redirect to the open bus. */
					uint8_t								ui8SpriteOverflow		: 1;					/**< Sprite-overflow flag. */
					uint8_t								ui8Sprite0Hit			: 1;					/**< Sprite-0 hit flag. */
					uint8_t								ui8VBlank				: 1;					/**< V-blank flag. */
				}										s;

				uint8_t									ui8Reg;											/**< Register as a uint8_t. */
			};
		};

		/** The PPUADDR register (loopy). */
		struct LSN_PPUADDR {
			union {
				uint16_t								ui16Addr;										/**< The full 16-bit address. */
				uint8_t									ui8Bytes[2];									/**< Per-byte access to the address. */
				struct {
					uint16_t							ui16CourseX				: 5;					/**< Course X scroll position. */
					uint16_t							ui16CourseY				: 5;					/**< Course Y scroll position. */
					uint16_t							ui16NametableX			: 1;					/**< Nametable X. */
					uint16_t							ui16NametableY			: 1;					/**< Nametable Y. */
					uint16_t							ui16FineY				: 3;					/**< Fine Y. */
				}										s;
			};
		};

		/** Cycle handlers (function pointers doing per-cycle/per-pixel work). */
		struct LSN_CYCLE {
			PfCycles									pfFunc;											/**< The function pointer doing the work on this pixel. */
		};

		/** OAM memory. */
		struct LSN_OAM {
			union {
				struct {
					uint8_t								ui8Y;											/**< Sprite Y position. */
					uint8_t								ui8Id;											/**< Pattern-memory tile ID. */
					uint8_t								ui8Flags;										/**< Flags indicating how to render the sprite. */
					uint8_t								ui8X;											/**< Sprite X position. */
				}										s[64];
				uint32_t								ui32Obj[64];
				uint8_t									ui8Bytes[256];
			};
		};

		/** Secondary OAM memory. */
		struct LSN_SECONDARY_OAM {
			union {
				struct {
					uint8_t								ui8Y;											/**< Sprite Y position. */
					uint8_t								ui8Id;											/**< Pattern-memory tile ID. */
					uint8_t								ui8Flags;										/**< Flags indicating how to render the sprite. */
					uint8_t								ui8X;											/**< Sprite X position. */
				}										s[8];
				uint32_t								ui32Obj[8];
				uint8_t									ui8Bytes[32];
			};
		};

		/** Sprites loaded to be rendered on the current scanline. */
		struct LSN_ACTIVE_SPRITE {
			union {
				uint8_t									ui8ShiftLo[8];									/**< The first of a pair of shift registers for sprite attributes/patterns. */
				uint64_t								ui64ShiftLo;									/**< All 8 low shift registers at once. */
			};
			union {
				uint8_t									ui8ShiftHi[8];									/**< The second of a pair of shift registers for sprite attributes/patterns. */
				uint64_t								ui64ShiftHi;									/**< All 8 high shift registers at once. */
			};
			uint8_t										ui8Latch[8];									/**< Attribute bytes for the sprite. */
			union {
				uint8_t									ui8X[8];										/**< The X counters.  Each counts down once per dot and its sprite is drawn once it reaches 0. */
				uint64_t								ui64X;											/**< All 8 X counters at once. */
			};
		};

		/** The last rendered pixel, kept so that a CPU write's stale data bus can be applied to it (see RedoLastPixel()). */
		struct LSN_LAST_PIXEL {
			uint64_t									ui64Cycle = ~0ULL;								/**< The PPU cycle on which the pixel was rendered. */
			uint16_t									ui16ThisX = 0;									/**< The dot. */
			uint16_t									ui16ThisY = 0;									/**< The scanline. */
			uint16_t									ui16X = 0;										/**< The render-target X. */
			uint16_t									ui16Y = 0;										/**< The render-target Y. */
			uint16_t									ui16ShiftPatternLo = 0;							/**< The background pattern shifter (low plane) as the pixel saw it. */
			uint16_t									ui16ShiftPatternHi = 0;							/**< The background pattern shifter (high plane) as the pixel saw it. */
			uint16_t									ui16ShiftAttribLo = 0;							/**< The background attribute shifter (low bit) as the pixel saw it. */
			uint16_t									ui16ShiftAttribHi = 0;							/**< The background attribute shifter (high bit) as the pixel saw it. */
			uint8_t										ui8BackgroundPixel = 0;							/**< The background pixel. */
			uint8_t										ui8BackgroundPalette = 0;						/**< The background palette. */
			uint8_t										ui8ForegroundPixel = 0;							/**< The sprite pixel. */
			uint8_t										ui8ForegroundPalette = 0;						/**< The sprite palette. */
			uint8_t										ui8ForegroundPriority = 0;						/**< The sprite priority. */
			bool										bBg = false;									/**< The background was shown at this pixel. */
			bool										bSprite0 = false;								/**< The sprite pixel came from sprite 0. */
		};


		// == Members.
		LSN_LAST_PIXEL									m_prLastPixel;									/**< The last rendered pixel. */
#ifdef LSN_INT_OAM_DECAY
		uint64_t										m_ui64OamDecay[32];								/**< The OAM decay timers, one for each 8-byte DRAM row. */
		uint64_t										m_ui64OamDecayTime;								/**< The number of PPU cycles it takes for OAM to decay. */
#else
		std::vector<float>								m_vOamDecay;									/**< Decaying OAM values. */
#ifdef LSN_PPU_SSE
		__m128											m_m128OamDecayFactor;							/**< The OAM decay factor in an MMX rgister. */
#endif	// #ifdef LSN_PPU_SSE
#endif	// #ifdef LSN_INT_OAM_DECAY
		LSN_PALETTE										m_pPalette;										/**< The 9-bit palette. */
		uint64_t										m_ui64Frame;									/**< The frame counter. */
		uint64_t										m_ui64SkipFrameParity;							/**< The bottom bit of m_ui64Frame on the frames that can skip dot 0 of the next frame. */
		size_t											m_stPowerOnDot;									/**< The dot of scanline 0 at which the PPU powers up.  The phase relative to the CPU is arbitrary; the default of 11 puts test_apu_2's vertical-blank polls on the phase its $4017 writes expect (it does not sync to the APU) and leaves the OAM corruption in sprite_overflow_tests/5.Emulator on a harmless row. */
		//uint64_t										m_ui64Cycle;									/**< The cycle counter. */
		LSN_ACTIVE_SPRITE								m_asActiveSprites;								/**< The active sprites. */
		
		CInterruptable *								m_pnNmiTarget;									/**< The target object of NMI notifications. */
		uint8_t											m_ui8PaletteRam[LSN_PPU_PALETTE_MEMORY_SIZE];	/**< Dedicated palette RAM. */
		PfCycles										m_cCycle[_tDotWidth*_tDotHeight];				/**< The cycle function. */
		size_t											m_stCurCycle;									/**< The current cycle function. */
		CPpuBus											m_bBus;											/**< The PPU's internal RAM. */
		LSN_OAM											m_oOam;											/**< OAM memory. */
		LSN_SECONDARY_OAM								m_soSecondaryOam;								/**< Secondary OAM used for rendering during a scanline. */
		LSN_PPUADDR										m_paPpuAddrT;									/**< The "t" PPUADDR register. */
		LSN_PPUADDR										m_paPpuAddrV;									/**< The "v" PPUADDR register. */
		LSN_PPUCTRL										m_pcPpuCtrl;									/**< The PPUCTRL register. */
		//LSN_PPUMASK										m_pmPpuMask;									/**< The PPUMASK register. */
		LSN_PPUSTATUS									m_psPpuStatus;									/**< The PPUSTATUS register. */
		LSN_PPUSTATUS									m_psStatusPending;								/**< Sprite-0-hit and sprite-overflow flags raised during the last dot.  They are merged into PPUSTATUS at the start of the next dot, so $2002 sees them one dot after the event. */
		LSN_SPRITE_EVAL_STATE							m_sesStage;										/**< The sprite-evaluation stage. */
		//CDelayedValue<LSN_PPUMASK, 2>					m_dvLeftShowRedGreenDelay;						/**< The PPUMASK register (left*, show*, red, green bits). */
		CDelayedValue<LSN_PPUMASK, 4>					m_dvPpuMaskDelay;								/**< The PPUMASK register (the rest of the bits). */

		/*
		on 2C02G:
		Blue is instant, asynchronous, and continuous
		Red and green wait for the current CPU write to finish but is not synchronized to pixels
		Monochrome waits for the current CPU write to finish, then waits for the next pixel
		sprite and tilemap left mask wait for the current CPU write to finish, then is delayed ... multiple pixels

		Note that these behaviors vary by PPU revision
		*/
		
#ifndef LSN_INT_OAM_DECAY
		float											m_fOamDecayFactor;								/**< The primary OAM decay rate. */
#endif	// #ifndef LSN_INT_OAM_DECAY
		uint32_t										m_ui32OamCorruptRows;							/**< One bit per 8-byte OAM row waiting to be overwritten with the row selected by OAMADDR (OAM corruption from turning rendering off mid-scanline). */
		uint16_t										m_ui16OamEvalX = 0;								/**< The dot of the last sprite-evaluation step (the dot on which m_ui8OamAddrPreEval was recorded). */
		uint16_t										m_ui16CurX;										/**< The current dot.  Value updated at the start of every PPU tick. */
		uint16_t										m_ui16CurY;										/**< The current scanline.  Value updated at the start of every PPU tick. */
		uint16_t										m_ui16ShiftPatternLo;							/**< The 16-bit shifter for the pattern low bits. */
		uint16_t										m_ui16ShiftPatternHi;							/**< The 16-bit shifter for the pattern high bits. */
		uint16_t										m_ui16ShiftAttribLo;							/**< The 16-bit shifter for the attribute low bits. */
		uint16_t										m_ui16ShiftAttribHi;							/**< The 16-bit shifter for the attribute high bits. */
		uint16_t										m_ui16SpritePatternTmp;							/**< A temporary used during sprite fetches. */
		uint16_t										m_ui16VAddrCopy;								/**< The copy of T that will get written to V after 3 cycles. */
		union {
			uint16_t									m_ui16AddressBus;								/**< The address bus and databus. */
			uint8_t										m_ui8AddressBus[2];								/**< The address bus and databus. */
		};

		uint64_t										m_ui64IoBusDecay[8] = {};						/**< The PPU cycle at which each bit of the I/O bus decays to 0 unless it is refreshed first. */
		uint8_t											m_ui8IoBusLatch;								/**< The I/O bus floater. */
		uint8_t											m_ui8DataBuffer;								/**< The $2007 (PPUDATA) buffer. */
		uint8_t											m_ui8LastFetch = 0;								/**< The last value read by a background/sprite fetch (what the octal latch holds after it). */
		uint64_t										m_ui64DataReadCycle = ~0ULL;					/**< The PPU cycle on which a pending PPUDATA ($2007) read made while rendering fills the read buffer, or ~0. */
		uint8_t											m_ui8StatusPreClear;							/**< PPUSTATUS as it was just before the pre-render scanline's dot-1 clear.  A $2002 read that resolves to the dot before the clear takes its V-blank flag from here. */
		uint8_t											m_ui8FineScrollX;								/**< The fine X scroll position. */
		uint8_t											m_ui8NtAtBuffer;								/**< I guess the 2 cycles of the NT/AT load first store the value into a temprary and then into the latch (to later be masked out every 8th cycle)? */
		uint8_t											m_ui8OamAddr;									/**< OAM address. */
		uint8_t											m_ui8OamLatch;									/**< Holds temporary OAM data. */
		uint8_t											m_ui8OamBuffer;									/**< The OAM buffer as $2004 sees it:  m_ui8OamLatch as it was at the end of the previous dot. */
		uint8_t											m_ui8Oam2Addr;									/**< The secondary OAM address used by the secondary OAM clear, sprite evaluation, and sprite fetches. */
		uint8_t											m_ui8OamAddrPreEval = 0;						/**< OAMADDR before the last sprite-evaluation step. */
		uint8_t											m_ui8OamCorruptAddr = 0;						/**< The OAM address whose row is copied over the corrupted rows, as OAM saw it when rendering was turned off. */
		bool											m_bOamCorruptAddrHeld = false;					/**< True from when rendering is turned off until OAMADDR is written (by $2003, $2004, or OAM DMA); while true, m_ui8OamCorruptAddr is the source row, otherwise OAMADDR is. */
		uint8_t											m_ui8Oam2SpriteCpyCnt;							/**< When copying in-range sprites from OAM to OAM2, this counts down to ensure the desired number of bytes are copied. */

		uint8_t											m_ui8SpriteN;									/**< The N index during sprite evaluation and the sprite Y during fetches. */
		uint8_t											m_ui8SpriteM;									/**< The M index during sprite evaluation and the sprite tile number during fetches. */
		uint8_t											m_ui8SpriteAttrib;								/**< The sprite attributes during fetches. */

		uint8_t											m_ui8NextTileId;								/**< The queued background tile ID during rendering. */
		uint8_t											m_ui8NextTileAttribute;							/**< The queued background tile attribute during rendering. */
		uint8_t											m_ui8NextTileLsb;								/**< The queued background tile LSB. */
		uint8_t											m_ui8NextTileMsb;								/**< The queued background tile MSB. */

		uint8_t											m_ui8VAddrUpdateCounter;						/**< The T -> V copy counter. */
		bool											m_bVAddrPending;								/**< There is a copy from T to V pending a 3-cycle delay. */

		bool											m_bRendering;									/**< Rendering on/off toggles (writes to $2001) are delayed by 1 PPU cycle. */
		bool											m_bShowBg;										/**< Rendering on/off toggles (writes to $2001) are delayed by 1 PPU cycle. */
		bool											m_bShowSprites;									/**< Rendering on/off toggles (writes to $2001) are delayed by 1 PPU cycle. */

		bool											m_bAddresLatch;									/**< The address latch. */
		bool											m_bSprite0IsInSecondary;						/**< Set during sprite evaluation, this indicates that the first sprite in secondary OAM is sprite 0. */
		bool											m_bSprite0IsInSecondaryThisLine;				/**< Copied to m_bSprite0IsInSecondary during sprite fetching, used to determine if sprite 0 is in the current line being drawn. */
		bool											m_bSpriteFetchInRange = false;					/**< Whether the sprite being fetched is in range of the scanline, latched with its Y on the 2nd dot of its fetch slot. */

		bool											m_bSuppressNmi;									/**< If true, NMI can't be generated. */
		bool											m_bUpdateVramAddr;								/**< If true, the VRAM address is updated at the end of the cycle. */
		bool											m_bSkipDot;										/**< If true, dot 0 of odd frames is skipped.  Set on dot 339. */
		bool											m_bOam2Overflow;								/**< The secondary OAM address wrapped past 31.  Until it is reset, the address no longer increments. */
		bool											m_bOam2Reset;									/**< Rendering was on during dot 63, 255, or 339, so the secondary OAM address and overflow flag reset at the end of the next dot. */

		//bool g_bDoDebugPrint									= false;


		// == Functions.
		/**
		 * Unless NMI is suppressed, this sets the VBL flag and triggers NMI.
		 */
		inline void										TriggerNmi() {
			if ( !m_bSuppressNmi ) {
				m_psPpuStatus.s.ui8VBlank = 1;
				if ( m_pcPpuCtrl.s.ui8Nmi ) {
					m_pnNmiTarget->Nmi();
					//::OutputDebugStringA( ("NMI TRIGGINATED: " + std::to_string( m_ui16CurY ) + ", " + std::to_string( m_ui16CurX ) + ".  Frame: " + std::to_string( m_ui64Frame ) + "\r\n").c_str() );
				}
				else {
					//::OutputDebugStringA( ("NMI NOT TRIGGINATED DUE TO FLAG: " + std::to_string( m_ui16CurY ) + ", " + std::to_string( m_ui16CurX ) + ".  Frame: " + std::to_string( m_ui64Frame ) + "\r\n").c_str() );
				}
			}
			else {
				//::OutputDebugStringA( ("NMI NOT TRIGGINATED DUE TO SUPPRESSION: " + std::to_string( m_ui16CurY ) + ", " + std::to_string( m_ui16CurX ) + ".  Frame: " + std::to_string( m_ui64Frame ) + "\r\n").c_str() );
			}
		}

		/**
		 * Determines whether the PPU is currently performing background/sprite fetches (rendering is on and the scanline is visible or
		 *	pre-render).  Called from the CPU, so the position is adjusted back to the PPU cycle that just ran.
		 * 
		 * \return Returns true if the PPU address/data bus is busy with rendering fetches.
		 **/
		inline bool										FetchingNow() {
			if ( !m_bRendering ) { return false; }
			int16_t i16AdjustedX = m_ui16CurX;
			int16_t i16AdjustedY = m_ui16CurY;
			AdjustScanlineBack( i16AdjustedX, i16AdjustedY );
			return (i16AdjustedY >= 0 && i16AdjustedY < (_tPreRender + _tRender)) || (i16AdjustedY == _tDotHeight - 1);
		}

		/**
		 * Starts the PPUDATA state machine for a $2007 read made while rendering.  Its memory read (which fills the read buffer) happens
		 *	LSN_PPU_2007_READ_DELAY PPU cycles later.  Until then neither the buffer nor v changes.
		 **/
		inline void										BeginDataRead() {
			m_ui64DataReadCycle = m_ui64Cycle + LSN_PPU_2007_READ_DELAY;
		}

		/**
		 * Finishes the PPUDATA state machine's read:  fills the read buffer and increments v.
		 * 
		 * \param _ui8Val The value read into the buffer.
		 **/
		inline void										FinishDataRead( uint8_t _ui8Val ) {
			m_ui8DataBuffer = _ui8Val;
			m_ui64DataReadCycle = ~0ULL;
			m_bUpdateVramAddr = true;
		}

		/**
		 * Performs a background/sprite fetch read.  The PPU multiplexes the low 8 bits of its address with its data bus:  each fetch latches
		 *	the low byte of its address on one dot (ALE) and reads on the next.  This emulator performs each fetch on its ALE dot, so a PPUDATA
		 *	read (BeginDataRead()) that lands on the dot after this one reads alongside this fetch and gets the same value, and one that lands on
		 *	this dot (ALE and Read at once) keeps the octal latch holding the last value on the data bus, so both this fetch and the buffer read
		 *	from that low byte instead.
		 * 
		 * \param _ui16Addr The address to fetch.
		 * \return Returns the fetched value.
		 **/
		inline uint8_t									FetchRead( uint16_t _ui16Addr ) {
			if LSN_UNLIKELY( m_ui64DataReadCycle <= m_ui64Cycle + 1 ) {
				if ( m_ui64DataReadCycle == m_ui64Cycle ) {
					_ui16Addr = (_ui16Addr & 0xFF00) | m_ui8LastFetch;
				}
				m_bBus.NotifyAddress( _ui16Addr & 0x3FFF );
				m_ui8LastFetch = m_bBus.Read( _ui16Addr );
				FinishDataRead( m_ui8LastFetch );
				return m_ui8LastFetch;
			}
			m_bBus.NotifyAddress( _ui16Addr & 0x3FFF );
			return m_ui8LastFetch = m_bBus.Read( _ui16Addr );
		}

		/**
		 * Updates the VRAM address after a read or write of $2007.
		 */
		inline void										UpdateVramAddr() {
			// Since this happens after the last PPU cycle has ended and cycle counts have been adjusted and teh end of that PPU cycle,
			//	consider this read as happening on the last PPU cycle and adjust accordingly.
			//int16_t i16AdjustedX = m_ui16CurX;
			int16_t i16AdjustedY = m_ui16CurY;
			//AdjustScanlineBack( i16AdjustedX, i16AdjustedY );

			if ( (i16AdjustedY >= (_tPreRender + _tRender) && i16AdjustedY != (_tDotHeight - 1) ) || !m_bRendering ) {
				m_paPpuAddrV.ui16Addr = (m_paPpuAddrV.ui16Addr + (m_pcPpuCtrl.s.ui8IncrementMode ? 32 : 1)) & (0x7FFF);
			}
			else {
				IncHorizontal();
				IncVertical();
			}
			DriveIdleAddress();
		}

		/**
		 * Determines whether the PPU is fetching for rendering (rendering is on during a visible or the pre-render scanline).  While it
		 *	is, the fetches drive the address bus; otherwise the bus holds the VRAM address (v).
		 *
		 * \return Returns true if rendering fetches drive the address bus.
		 */
		inline bool										RenderingFetches() const {
			return m_bRendering && (m_ui16CurY < (_tPreRender + _tRender) || m_ui16CurY == (_tDotHeight - 1));
		}

		/**
		 * Puts v on the address bus (telling the cartridge, which may be watching it) unless rendering fetches drive the bus.  Called
		 *	whenever v changes outside of rendering ($2006 and $2007), so that, for example, toggling A12 through $2006 clocks the MMC3.
		 */
		inline void										DriveIdleAddress() {
			if ( !RenderingFetches() ) { m_bBus.NotifyAddress( m_paPpuAddrV.ui16Addr & 0x3FFF ); }
		}

		/**
		 * Increases V.horizontal.
		 */
		inline void										IncHorizontal() {
			// m_paPpuAddrV.s.ui16CourseX is only 5 bits so wrapping is automatic with the increment.  Check if the nametable needs to be swapped before the increment.
			if ( m_paPpuAddrV.s.ui16CourseX == 31 ) {
				// m_paPpuAddrV.s.ui16NametableX is 1 bit, so just toggle.
				m_paPpuAddrV.s.ui16NametableX = !m_paPpuAddrV.s.ui16NametableX;
			}
			++m_paPpuAddrV.s.ui16CourseX;
		}

		/**
		 * Increases V.vertical.
		 */
		inline void										IncVertical() {
			if ( m_paPpuAddrV.s.ui16FineY < 7 ) {
				++m_paPpuAddrV.s.ui16FineY;
			}
			else {
				m_paPpuAddrV.s.ui16FineY = 0;
				// Wrap and increment the course.
				// Do we need to swap vertical nametable targets?
				switch ( m_paPpuAddrV.s.ui16CourseY ) {
					case 29 : {
						// Wrap the course offset and flip the nametable bit.
						m_paPpuAddrV.s.ui16CourseY = 0;
						m_paPpuAddrV.s.ui16NametableY = ~m_paPpuAddrV.s.ui16NametableY;
						break;
					}
					case 31 : {
						// We are in attribute memory.  Reset but without flipping the nametable.
						m_paPpuAddrV.s.ui16CourseY = 0;
						break;
					}
					default : {
						// Somewhere between.  Just increment.
						++m_paPpuAddrV.s.ui16CourseY;
					}
				}
			}
		}

		/**
		 * Reads from a given address if rendering is enabled and the scanline is [-1..239].  Otherwise the read uses V.addr.
		 * 
		 * \param _bFromCpu When reading from the CPU we need to account for the fact that the last PPU cycle to run has finished
		 *	its update and adjusted some values for the next cycle.  We need to adjust them back 1 cycle if this is a CPU read.
		 * \param _ui16Addr The address from which to read.  Reading may not happen from this address under certain conditions.
		 * \return Returns the value at the given address or the value at V.addr.
		 **/
		template <bool _bFromCpu = false, bool _bDebug = false>
		inline uint8_t									Read( uint16_t _ui16Addr ) {
			int16_t i16AdjustedX = m_ui16CurX;
			int16_t i16AdjustedY = m_ui16CurY;
			if constexpr ( _bFromCpu ) {
				// Since this happens after the last PPU cycle has ended and cycle counts have been adjusted and the end of that PPU cycle,
				//	consider this read as happening on the last PPU cycle and adjust accordingly.
				AdjustScanlineBack( i16AdjustedX, i16AdjustedY );
			}
			if ( m_bRendering &&
				((i16AdjustedY >= 0 && i16AdjustedY < (_tPreRender + _tRender)) || (i16AdjustedY == _tDotHeight - 1)) ) {
				if constexpr ( _bDebug ) { m_ui16LastBusAddr = _ui16Addr; }
				if ( _ui16Addr >= LSN_PPU_PALETTE_MEMORY ) {
					return ReadPalette( _ui16Addr );
				}
				if constexpr ( !_bFromCpu && !_bDebug ) {
					return FetchRead( _ui16Addr );
				}
				else {
					if constexpr ( !_bDebug ) { m_bBus.NotifyAddress( _ui16Addr & 0x3FFF ); }
					return m_bBus.Read( _ui16Addr );
				}
			}
			if constexpr ( _bDebug ) { m_ui16LastBusAddr = m_paPpuAddrV.ui16Addr; }
			else { m_bBus.NotifyAddress( m_paPpuAddrV.ui16Addr & 0x3FFF ); }
			if constexpr ( !_bFromCpu ) {
				if ( m_paPpuAddrV.ui16Addr >= LSN_PPU_PALETTE_MEMORY ) {
					return ReadPalette( m_paPpuAddrV.ui16Addr );
				}
			}
			return m_bBus.Read( m_paPpuAddrV.ui16Addr );	// Will do & 0x3FFF inside Read().
		}

		/**
		 * Reads from the palette.  Input address should be relative to 0x3F00.
		 * 
		 * \param _ui16Addr The palette read address, with 0x3F00 pre-subtracted from it.  IE, to read $3F01, pass 0x01.  Or pass 0x3F01; it doesn't matter because unused bits are masked off.
		 * \return Returns the mirrored palette value.
		 **/
		inline uint8_t									ReadPalette( uint16_t _ui16Addr ) {
			_ui16Addr &= (LSN_PPU_PALETTE_MEMORY_SIZE - 1);		// Mirror $3F20-$3FFF into $3F00-$3F1F.
			if ( (_ui16Addr & 0x03) != 0 ) {					// XX01 XX02 XX03 XX05...
				return m_ui8PaletteRam[_ui16Addr];
			}
			// We are reading a divisible-by-4 entry.
			if ( m_bRendering ) {
				return m_ui8PaletteRam[0];
			}
			else {
				return m_ui8PaletteRam[_ui16Addr];
			}
		}

		/**
		 * Writes to the palette.  Input address should be relative to 0x3F00.
		 * 
		 * \param _ui16Addr The palette write address, with 0x3F00 pre-subtracted from it.  IE, to read $3F01, pass 0x01.  Or pass 0x3F01; it doesn't matter because unused bits are masked off.
		 * \param _ui8Val The value to write.
		 **/
		inline void										WritePalette( uint16_t _ui16Addr, uint8_t _ui8Val ) {
			_ui16Addr &= (LSN_PPU_PALETTE_MEMORY_SIZE - 1);		// Mirror $3F20-$3FFF into $3F00-$3F1F.
			_ui8Val &= 0x3F;									// Palette RAM is 6 bits wide.
			if ( (_ui16Addr & 0x03) != 0 ) {					// XX01 XX02 XX03 XX05...
				m_ui8PaletteRam[_ui16Addr] = _ui8Val;
			}
			else {
				m_ui8PaletteRam[_ui16Addr] = m_ui8PaletteRam[_ui16Addr^0x10] = _ui8Val;
			}
		}

		/**
		 * Adjusts the given scanline and dot back one cycle.
		 * 
		 * \param _i16AdjustedX The input dot and output adjusted dot.
		 * \param _i16AdjustedY The input scanline and output adjusted scanline.
		 **/
		inline void										AdjustScanlineBack( int16_t &_i16AdjustedX, int16_t &_i16AdjustedY ) {
			_i16AdjustedX = _i16AdjustedX - 1;
			if ( _i16AdjustedX < 0 ) {
				_i16AdjustedX += _tDotWidth;
				--_i16AdjustedY;
				if ( _i16AdjustedY < 0 ) {
					_i16AdjustedY += _tPreRender + _tRender + _tPostRender;
				}
			}
		}

#ifndef LSN_GEN_PPU
		/**
		 * Fills m_cCycle with the generated cycle functions.  Called once, from the constructor.
		 */
		LSN_PPU_TABLE_FUNC void							CreateCycleTable() {
#include "LSNCreateCycleTableNtsc.inl"
#include "LSNCreateCycleTableNtscJ.inl"
#include "LSNCreateCycleTablePal.inl"
#include "LSNCreateCycleTableDendy.inl"
#include "LSNCreateCycleTablePalM.inl"
#include "LSNCreateCycleTablePalN.inl"
		}
#endif	// #ifndef LSN_GEN_PPU

#ifndef LSN_INT_OAM_DECAY
		/**
		 * Decays OAM.
		 */
		inline void										DecayOam() {
			/*float fScale = m_fOamDecayFactor;
			__m128 mScale = _mm_load1_ps( &fScale );*/
			float * pfThis = m_vOamDecay.data();
			float * pfEnd = pfThis + m_vOamDecay.size();
#ifndef LSN_PPU_SSE
			const float fFactor = m_fOamDecayFactor;
			for ( ; pfThis < pfEnd; ++pfThis ) {
				(*pfThis) *= fFactor;
			}
#else
			for ( ; pfThis < pfEnd; pfThis += 4 ) {
				__m128 mMultMe = _mm_load_ps( pfThis );
				mMultMe = _mm_mul_ps( mMultMe, m_m128OamDecayFactor );
				_mm_store_ps( pfThis, mMultMe );
				pfThis += 4;
				mMultMe = _mm_load_ps( pfThis );
				mMultMe = _mm_mul_ps( mMultMe, m_m128OamDecayFactor );
				_mm_store_ps( pfThis, mMultMe );
				pfThis += 4;
				mMultMe = _mm_load_ps( pfThis );
				mMultMe = _mm_mul_ps( mMultMe, m_m128OamDecayFactor );
				_mm_store_ps( pfThis, mMultMe );
				pfThis += 4;
				mMultMe = _mm_load_ps( pfThis );
				mMultMe = _mm_mul_ps( mMultMe, m_m128OamDecayFactor );
				_mm_store_ps( pfThis, mMultMe );
			}
#endif	// #ifndef LSN_PPU_SSE
		}

		/**
		 * Gets the OAM decay factor.
		 *
		 * \return Returns the decay multiplier needed to make OAM decay values reach 0.1f after 1 NTSC frame.
		 */
		float constexpr									OamDecayFactor() const {
			constexpr double dStart = 1.0;
			constexpr double dEnd = 0.1;
			constexpr uint64_t ui64DotsPerFrame = (_tDotWidth * _tDotHeight) / 1;
			if constexpr ( _tRegCode == LSN_PM_NTSC_M || _tRegCode == LSN_PM_NTSC_J ) {
				return static_cast<float>(std::pow( dEnd / dStart, 1.0 / (ui64DotsPerFrame / double( OamDecayRate() )) ));
			}
			else if constexpr ( _tRegCode == LSN_PM_PAL ) {
				return static_cast<float>(std::pow( dEnd / dStart, 1.0 / ((60.098813897440515529533511098629 / 50.006978908188585607940446650124) * ui64DotsPerFrame / double( OamDecayRate() )) ));
			}
			else if constexpr ( _tRegCode == LSN_PM_DENDY ) {
				return static_cast<float>(std::pow( dEnd / dStart, 1.0 / ((60.098813897440515529533511098629 / 50.006978908188585607940446650124) * ui64DotsPerFrame / double( OamDecayRate() )) ));
			}
			else {
				return static_cast<float>(std::pow( dEnd / dStart, 1.0 / ((60.098813897440515529533511098629 / 60.098477556112263192919547153838) * ui64DotsPerFrame / double( OamDecayRate() )) ));
			}
		}
#endif	// #ifdef LSN_INT_OAM_DECAY

#ifdef LSN_INT_OAM_DECAY
		/**
		 * Gets the total number of PPU cycles before OAM decays, normalized to an NTSC clock.
		 *
		 * \return Returns the number of cycles between OAM decays.  Must be a power of 2.
		 */
		uint64_t constexpr								OamDecayRate() const {
			double dFps;
			if constexpr ( _tRegCode == LSN_PM_NTSC_M || _tRegCode == LSN_PM_NTSC_J ) {
				dFps = 60.098813897440515529533511098629;
			}
			else if constexpr ( _tRegCode == LSN_PM_PAL || _tRegCode == LSN_PM_DENDY ) {
				dFps = 50.006978908188585607940446650124;
			}
			else {
				dFps = 60.098477556112263192919547153838;
			}
			// Retention varies by console and temperature.  blargg's oam_stress and sprdma_and_dmc_dma (verified on hardware) leave OAM untouched with
			//	rendering off for up to ~123 ms and ~37 ms, so OAM holds its data at least that long:  8 NTSC frames (~133 ms).
			const double dNtscFramesToDecay = 8.0;																// Total frames, in NTSC time, to decay.
			return uint64_t(
				dFps * (_tDotWidth * _tDotHeight) /															// How many cycles in 1 second.
				(60.098813897440515529533511098629 / dNtscFramesToDecay) );									// Normalized to NTSC.
		}
#else
		/**
		 * Gets the power-of-time cycles between OAM decays.
		 *
		 * \return Returns the number of cycles between OAM decays.  Must be a power of 2.
		 */
		uint16_t constexpr								OamDecayRate() const { return 4096 * 2; }
#endif	// #ifdef LSN_INT_OAM_DECAY

		/**
		 * Refreshes the OAM DRAM row (8 bytes) holding the given index.  Any access to a row refreshes the whole row.  A row that went
		 *	longer than m_ui64OamDecayTime without one has decayed first:  each of its bytes reads back as its own OAM address (with the
		 *	unimplemented attribute bits clear), so decayed sprites spread down the screen rather than piling onto the same scanlines.
		 *
		 * \param _stIdx The OAM index being accessed.
		 */
		inline void										RefreshOamRow( size_t _stIdx ) {
			uint64_t * pui64Decay = &m_ui64OamDecay[_stIdx>>3];
			if LSN_UNLIKELY( m_ui64Cycle >= (*pui64Decay) ) {
				const size_t stRow = _stIdx & ~size_t( 7 );
				for ( size_t I = stRow; I < stRow + 8; ++I ) {
					m_oOam.ui8Bytes[I] = uint8_t( ((I & 0b11) == 2) ? (I & 0b11100011) : I );
				}
			}
			(*pui64Decay) = m_ui64Cycle + m_ui64OamDecayTime;
		}

		/**
		 * Gets the number of PPU cycles that a bit of the I/O bus holds its value without being refreshed (about 600 milliseconds).
		 *
		 * \return Returns the number of PPU cycles before an unrefreshed I/O bus bit decays to 0.
		 */
		uint64_t constexpr								IoBusDecayCycles() const {
			double dFps;
			if constexpr ( _tRegCode == LSN_PM_NTSC_M || _tRegCode == LSN_PM_NTSC_J ) {
				dFps = 60.098813897440515529533511098629;
			}
			else if constexpr ( _tRegCode == LSN_PM_PAL || _tRegCode == LSN_PM_DENDY ) {
				dFps = 50.006978908188585607940446650124;
			}
			else {
				dFps = 60.098477556112263192919547153838;
			}
			return uint64_t( dFps * (_tDotWidth * _tDotHeight) * 0.6 );
		}

		/**
		 * Gets the I/O bus after clearing the bits that went too long without being refreshed.
		 *
		 * \return Returns the I/O bus value.
		 */
		inline uint8_t									IoBus() {
			if ( m_ui8IoBusLatch ) {
				for ( size_t I = 0; I < 8; ++I ) {
					if ( m_ui64Cycle >= m_ui64IoBusDecay[I] ) { m_ui8IoBusLatch &= ~uint8_t( 1 << I ); }
				}
			}
			return m_ui8IoBusLatch;
		}

		/**
		 * Gets the I/O bus value with decay applied, without storing the decay (see IoBus()).
		 *
		 * \return Returns the current I/O bus value.
		 */
		inline uint8_t									PeekIoBus() const {
			uint8_t ui8Latch = m_ui8IoBusLatch;
			for ( size_t I = 0; I < 8; ++I ) {
				if ( m_ui64Cycle >= m_ui64IoBusDecay[I] ) { ui8Latch &= ~uint8_t( 1 << I ); }
			}
			return ui8Latch;
		}

		/**
		 * Drives bits of the I/O bus, refreshing only those bits.
		 *
		 * \param _ui8Val The value driven onto the I/O bus.
		 * \param _ui8Mask The bits that are driven.  The other bits keep their (possibly decayed) values.
		 * \return Returns the new I/O bus value.
		 */
		inline uint8_t									SetIoBus( uint8_t _ui8Val, uint8_t _ui8Mask = 0xFF ) {
			m_ui8IoBusLatch = uint8_t( (IoBus() & ~_ui8Mask) | (_ui8Val & _ui8Mask) );
			const uint64_t ui64Decay = m_ui64Cycle + IoBusDecayCycles();
			for ( size_t I = 0; I < 8; ++I ) {
				if ( _ui8Mask & (1 << I) ) { m_ui64IoBusDecay[I] = ui64Decay; }
			}
			return m_ui8IoBusLatch;
		}

		/**
		 * Reads an OAM value by index, accounting for decay.
		 *
		 * \tparam _bClearPhaseFf If true, reads during the secondary-OAM clear (dots 1-64 of a rendering scanline) return $FF.  The OAM
		 *	glitches copy OAM internally rather than through the read path, so they pass false.
		 * \param _stIdx The index of the value to read.
		 * \return Returns the fetched value.
		 */
		template <bool _bClearPhaseFf = true>
		inline uint8_t									ReadOam( size_t _stIdx ) {
			uint8_t * pui8Val = &m_oOam.ui8Bytes[_stIdx];
#if 0
			if ( (ui16Scan < (_tPreRender + _tRender)) || ui16Scan == (_tDotHeight - 1) ) {
				uint16_t ui16Dot = m_ui16CurX;
				// During the OAM-clear phase.
				if ( ui16Dot >= 1 && ui16Dot <= 64 ) {
					//(*pui8Val) = 0xFF;
					return 0xFF;
				}
			}
			
			return (*pui8Val);
#endif	// 0
#ifdef LSN_INT_OAM_DECAY
			RefreshOamRow( _stIdx );
			if constexpr ( _bClearPhaseFf ) {
				uint16_t ui16Scan = m_ui16CurY;
				// If the scanline is >= 0 and < 240, or -1.
				if ( (ui16Scan < (_tPreRender + _tRender)) || ui16Scan == (_tDotHeight - 1) ) {
					uint16_t ui16Dot = m_ui16CurX;
					// During the OAM-clear phase.
					if LSN_UNLIKELY( ui16Dot >= 1 && ui16Dot <= 64 && m_bRendering ) {
						//(*pui8Val) = 0xFF;
						return 0xFF;
					}
				}
			}
			return (*pui8Val);
#else
			float * pfDecay = &m_vOamDecay.data()[_stIdx];
			if ( (*pfDecay) <= 0.1f ) {
				(*pui8Val) = 0x00;
			}
			(*pfDecay) = 1.0f;
			if constexpr ( _bClearPhaseFf ) {
				uint16_t ui16Scan = m_ui16CurY;
				// If the scanline is >= 0 and < 240, or -1.
				if ( (ui16Scan < (_tPreRender + _tRender)) || ui16Scan == (_tDotHeight - 1) ) {
					uint16_t ui16Dot = m_ui16CurX;
					// During the OAM-clear phase.
					if ( ui16Dot >= 1 && ui16Dot <= 64 ) {
						//(*pui8Val) = 0xFF;
						return 0xFF;
					}
				}
			}
			if ( (_stIdx & 0b11) == 2 ) { return (*pui8Val) & 0b11100011; }
			return (*pui8Val);
#endif	// #ifdef LSN_INT_OAM_DECAY
		}

		/**
		 * Writes a value to OAM, resetting its decay.
		 *
		 * \param _stIdx The index to write.
		 * \param _ui8Val The value to write.
		 * \return Returns the written value, which might have been masked with 0b11100011 (0xE3).
		 */
		inline uint8_t									WriteOam( size_t _stIdx, uint8_t _ui8Val ) {
			if ( (_stIdx & 0b11) == 2 ) { _ui8Val &= 0b11100011; }
#ifdef LSN_INT_OAM_DECAY
			RefreshOamRow( _stIdx );
			m_oOam.ui8Bytes[_stIdx] = _ui8Val;
#else
			m_vOamDecay.data()[_stIdx] = 1.0f;
			m_oOam.ui8Bytes[_stIdx] = _ui8Val;
#endif	// #ifdef LSN_INT_OAM_DECAY
			return _ui8Val;
		}

		/**
		 * Records which OAM row gets corrupted because rendering was turned off on a rendering scanline.  The row is the secondary-OAM
		 *	address at that moment: during the secondary-OAM clear (dots 1-64) it advances after each write (every even dot), during sprite
		 *	evaluation (dots 65-256) it is the write address rounded up to a multiple of 4, and during sprite fetches (dots 257-320) it
		 *	advances on the first 3 dots of each 8-dot slot.  The next time the PPU renders on a rendering scanline, that row is overwritten
		 *	with the OAM row selected by OAMADDR (see OamCorruptionApply()).  m_ui16CurX must be the last dot that ran with rendering on.
		 *	OAM sees the change 1 dot before the rest of the PPU does, so if sprite evaluation advanced OAMADDR on that dot, the address
		 *	from before that step is the one OAM was using.
		 */
		inline void										OamCorruptionSeed() {
			uint32_t ui32Dot = m_ui16CurX;
			uint32_t ui32Row;
			if ( ui32Dot <= 64 ) {
				ui32Row = ui32Dot ? ((ui32Dot - 1) >> 1) : 0;
			}
			else if ( ui32Dot <= 256 ) {
				ui32Row = (m_ui8Oam2Addr + 3U) & ~3U;
			}
			else if ( ui32Dot <= 320 ) {
				ui32Dot -= 256;
				uint32_t ui32Step = ui32Dot & 0x7;
				ui32Row = (ui32Dot >> 3) * 4 + (ui32Step < 3 ? ui32Step : 3);
			}
			else { return; }
			m_ui32OamCorruptRows |= 1U << (ui32Row & 0x1F);
			m_bOamCorruptAddrHeld = true;
			m_ui8OamCorruptAddr = (m_ui16OamEvalX == m_ui16CurX && m_ui16CurX >= 65 && m_ui16CurX <= 256) ? m_ui8OamAddrPreEval : m_ui8OamAddr;
		}

		/**
		 * Applies any pending OAM-row corruption: each marked row is overwritten with the row selected by the OAM address (address & $F8).
		 *	The address is the one OAM saw when rendering was turned off, unless OAMADDR has been written since then (even with the same value,
		 *	as when a game sets OAMADDR to 0 for OAM DMA, which also leaves it at 0).  A row is 9 bytes: 8
		 *	bytes of primary OAM and 1 byte of secondary OAM.
		 */
		inline void										OamCorruptionApply() {
			if LSN_UNLIKELY( m_ui32OamCorruptRows ) {
				const uint8_t ui8Addr = m_bOamCorruptAddrHeld ? m_ui8OamCorruptAddr : m_ui8OamAddr;
				const uint32_t ui32Src = uint32_t( ui8Addr >> 3 );
				for ( uint32_t I = 0; I < 32; ++I ) {
					if ( (m_ui32OamCorruptRows & (1U << I)) && I != ui32Src ) {
						for ( size_t J = 0; J < 8; ++J ) {
							WriteOam( I * 8 + J, ReadOam<false>( ui32Src * 8 + J ) );
						}
						m_soSecondaryOam.ui8Bytes[I] = m_soSecondaryOam.ui8Bytes[ui32Src];
					}
				}
				m_ui32OamCorruptRows = 0;
			}
		}

		/**
		 * OAM glitches that happen when rendering starts a frame (dot 1 of the pre-render scanline): pending OAM-row corruption is applied,
		 *	and on the 2C02G/H, if OAMADDR is 8 or more, the 8 bytes at (OAMADDR & $F8) are copied over the first 8 bytes of OAM.
		 */
		inline void										PreRenderOamGlitches() {
			if ( m_bRendering ) {
				OamCorruptionApply();
				if ( m_ui8OamAddr >= 8 ) {
					for ( size_t I = 0; I < 8; ++I ) {
						WriteOam( I, ReadOam<false>( (m_ui8OamAddr & 0xF8) + I ) );
					}
				}
			}
		}

		/**
		 * Glitchy update to T during rendering on cycle 257 causes glitches (an update to V using the open bus).
		 *
		 * \param _ui16Value The value to use to update V.
		 * \param _ui16Mask The mask indicating which bits to update.
		 */
		inline void										GlitchyVUpdate( uint16_t _ui16Value, uint16_t _ui16Mask ) {
			// Since this happens after the last PPU cycle has ended and cycle counts have been adjusted and teh end of that PPU cycle,
			//	consider this read as happening on the last PPU cycle and adjust accordingly.
			int16_t i16AdjustedX = m_ui16CurX;
			int16_t i16AdjustedY = m_ui16CurY;
			AdjustScanlineBack( i16AdjustedX, i16AdjustedY );

			if ( i16AdjustedX == 257 && m_bRendering && i16AdjustedY < (_tPreRender + _tRender) ) {
				m_paPpuAddrV.ui16Addr = (m_paPpuAddrV.ui16Addr & ~_ui16Mask) | (_ui16Value & _ui16Mask);
			}
		}

		/**
		 * Given an X and a Y scanline/row-cycle combination, determine if the pixel is represents can be output to the render target.
		 *
		 * \param _ui16X The X (row cycle).
		 * \param _ui16Y The Y (scanline).
		 * \param _ui16RtX The resulting render-target X if true is returned.
		 * \param _ui16RtY The resulting render-target Y if true is returned.
		 * \return Returns true if the given X and Y are contained within the render target
		 */
		inline bool										CycleToRenderTarget( uint16_t _ui16X, uint16_t _ui16Y, uint16_t &_ui16RtX, uint16_t &_ui16RtY ) {
			if ( _ui16X >= 1 && _ui16X < (_tRenderW + 1) ) {
				if ( _ui16Y < (_tPreRender + _tRender) ) {
					_ui16RtX = _ui16X - 1;
					_ui16RtY = m_bFlipOutput ? ((_tPreRender + _tRender - 1) - _ui16Y) : _ui16Y;
					return true;
				}
			}
			return false;
		}

		/**
		 * The callback function for when the mask gets set.
		 * 
		 * \param _pvParm A pointer to this PPU object.
		 * \param _tNewVal The new value being set.
		 * \param _tOldVal The old value.
		 **/
		static void										MaskCallback( void * _pvParm, CDelayedValue<LSN_PPUMASK, 1>::Type _tNewVal, CDelayedValue<LSN_PPUMASK, 1>::Type /*_tOldVal*/ ) {
			CPpu2C0X * ppPpu = reinterpret_cast<CPpu2C0X *>(_pvParm);

			bool bWasRendering = ppPpu->m_bRendering;
			ppPpu->m_bShowBg = !!_tNewVal.s.ui8ShowBackground;
			ppPpu->m_bShowSprites = !!_tNewVal.s.ui8ShowSprites;
			ppPpu->m_bRendering = bool( ppPpu->m_bShowBg | ppPpu->m_bShowSprites );
			ppPpu->m_bRenderingEnabled = ppPpu->m_bRendering;
			if ( bWasRendering && !ppPpu->m_bRendering ) { ppPpu->DriveIdleAddress(); }

			if ( bWasRendering != ppPpu->m_bRendering &&
				(ppPpu->m_ui16CurY < (_tPreRender + _tRender) || ppPpu->m_ui16CurY == (_tDotHeight - 1)) ) {
				if ( ppPpu->m_bRendering ) {
					ppPpu->OamCorruptionApply();
				}
				else {
					ppPpu->OamCorruptionSeed();
				}
			}
		}

		/**
		 * Applies the greyscale and color-emphasis bits of PPUMASK to a 6-bit palette color, making the 9-bit index the PPU outputs.
		 *
		 * \param _ui16Color The 6-bit palette color.
		 * \return Returns the 9-bit output index (emphasis, luma, and hue).
		 */
		inline uint16_t									ApplyMask( uint16_t _ui16Color ) {
			if ( m_dvPpuMaskDelay.MostRecentValue().s.ui8Greyscale ) {
				_ui16Color &= 0x30;
			}
			
			// https://archive.nes.science/nesdev-forums/f3/t8209.xhtml#p85078
			// Mine is: none, red, green, red+green, blue, blue+red, blue+green, all.
			if constexpr ( _tRegCode == LSN_PM_NTSC_M || _tRegCode == LSN_PM_NTSC_J ) {
				_ui16Color |= (m_dvPpuMaskDelay.Value().s.ui8RedEmph << 6);
				_ui16Color |= (m_dvPpuMaskDelay.Value().s.ui8GreenEmph << 7);
			}
			else {
				_ui16Color |= (m_dvPpuMaskDelay.Value().s.ui8RedEmph << 7);
				_ui16Color |= (m_dvPpuMaskDelay.Value().s.ui8GreenEmph << 6);
			}
			_ui16Color |= (m_dvPpuMaskDelay.MostRecentValue().s.ui8BlueEmph << 8);
			return _ui16Color;
		}

		/**
		 * Gets the index the PPU outputs for the backdrop (borders) at the current dot:  palette entry 0 with the greyscale and
		 *	color-emphasis bits of PPUMASK.
		 *
		 * \return Returns the 9-bit output index of the backdrop.
		 */
		inline uint16_t									BackdropIndex() {
			return ApplyMask( uint16_t( m_ui8PaletteRam[0] & 0x3F ) );
		}

		/**
		 * Combines a background and a sprite pixel: priority, sprite 0 hit, the palette read, and PPUMASK's greyscale and emphasis.
		 *
		 * \param _ui8BackgroundPixel The 2-bit background pixel.
		 * \param _ui8BackgroundPalette The background palette.
		 * \param _ui8ForegroundPixel The 2-bit sprite pixel.
		 * \param _ui8ForegroundPalette The sprite palette (4-7).
		 * \param _ui8ForegroundPriority 1 if the sprite is in front of the background.
		 * \param _bIsRenderingSprite0 True if the sprite pixel comes from sprite 0.
		 * \param _ui16X The X coordinate of the pixel.
		 * \return Returns the 9-bit output index.
		 */
		inline uint16_t									ComposePixel( uint8_t _ui8BackgroundPixel, uint8_t _ui8BackgroundPalette, uint8_t _ui8ForegroundPixel, uint8_t _ui8ForegroundPalette, uint8_t _ui8ForegroundPriority, bool _bIsRenderingSprite0, uint16_t _ui16X ) {
			uint16_t ui16Val;
			// Handle priority.
			uint8_t ui8FinalPixel = 0;
			uint8_t ui8FinalPalette = 0;

			if ( _ui8BackgroundPixel && !_ui8ForegroundPixel ) {
				ui8FinalPixel = _ui8BackgroundPixel;
				ui8FinalPalette = _ui8BackgroundPalette;
			}
			else if ( !_ui8BackgroundPixel && _ui8ForegroundPixel ) {
				ui8FinalPixel = _ui8ForegroundPixel;
				ui8FinalPalette = _ui8ForegroundPalette;
			}
			else if ( _ui8BackgroundPixel && _ui8ForegroundPixel ) {
				if ( _ui8ForegroundPriority ) {
					ui8FinalPixel = _ui8ForegroundPixel;
					ui8FinalPalette = _ui8ForegroundPalette;
				}
				else {
					ui8FinalPixel = _ui8BackgroundPixel;
					ui8FinalPalette = _ui8BackgroundPalette;
				}


				// Since we already made the "_ui8BackgroundPixel && _ui8ForegroundPixel" check, handle sprite-0 here too.
				// If sprite 0 was in the secondary OAM last scanline, m_bSprite0IsInSecondaryThisLine is set for this scanline.
				if ( m_bSprite0IsInSecondaryThisLine && _bIsRenderingSprite0 ) {
					// _bIsRenderingSprite0 automatically means that sprites are enabled and that this pixel was not 0.

					/* Sprite 0 hit does not happen:
					 *	If background or sprite rendering is disabled in PPUMASK ($2001)
					 *	At x=0 to x=7 if the left-side clipping window is enabled (if bit 2 or bit 1 of PPUMASK is 0).
					 *	At x=255, for an obscure reason related to the pixel pipeline.
					 *	At any pixel where the background or sprite pixel is transparent (2-bit color index from the CHR pattern is %00).
					 *	If sprite 0 hit has already occurred this frame. Bit 6 of PPUSTATUS ($2002) is cleared to 0 at dot 1 of the pre-render line. This means only the first sprite 0 hit in a frame can be detected. */

					//	If background or sprite rendering is disabled in PPUMASK ($2001)
					//	At any pixel where the background or sprite pixel is transparent (2-bit color index from the CHR pattern is %00).
					// These are handled by `else if ( _ui8BackgroundPixel && _ui8ForegroundPixel ) {` above.
					//	If sprite 0 hit has already occurred this frame. Bit 6 of PPUSTATUS ($2002) is cleared to 0 at dot 1 of the pre-render line. This means only the first sprite 0 hit in a frame can be detected.
					// This is handled elsewhere.  I think.  TODO: Check it.

					// At x=0 to x=7 if the left-side clipping window is enabled (if bit 2 or bit 1 of PPUMASK is 0).
					if ( ((_ui16X >= 8) || (m_dvPpuMaskDelay.template ValueWithDelay<2>().s.ui8LeftBackground | m_dvPpuMaskDelay.template ValueWithDelay<2>().s.ui8LeftSprites)) &&
						// At x=255, for an obscure reason related to the pixel pipeline.
						_ui16X != 255 ) {
						m_psStatusPending.s.ui8Sprite0Hit = 1;
					}
				}
			}

			if ( !m_bRendering && (m_paPpuAddrV.ui16Addr & 0x3FFF) < LSN_PPU_PALETTE_MEMORY ) {
				ui16Val = ReadPalette( LSN_PPU_PALETTE_MEMORY );
			}
			else {
				ui16Val = Read( LSN_PPU_PALETTE_MEMORY + (ui8FinalPalette << 2) | ui8FinalPixel ) & 0x3F;
			}
			//ui16Val = ReadPalette( (ui8FinalPalette << 2) | ui8FinalPixel );
			ui16Val = ApplyMask( ui16Val );
			return ui16Val;
		}

		/**
		 * Stores an output pixel in the dot buffer and the render target.
		 *
		 * \param _ui16ThisX The dot.
		 * \param _ui16ThisY The scanline.
		 * \param _ui16X The render-target X.
		 * \param _ui16Y The render-target Y.
		 * \param _ui16Val The 9-bit output index.
		 */
		inline void										OutputPixel( uint16_t _ui16ThisX, uint16_t _ui16ThisY, uint16_t _ui16X, uint16_t _ui16Y, uint16_t _ui16Val ) {
		m_pui16Dots[size_t( _ui16ThisY )*_tDotWidth+_ui16ThisX] = (_ui16X < _tBorderW || _ui16X >= (_tRenderW - _tBorderW)) ? uint16_t( 0x0F ) : _ui16Val;
		if ( !m_pui8RenderTarget ) { return; }
			
#ifdef LSN_SHOW_PIXEL
		{
			uint8_t * pui8RenderPixel = &m_pui8RenderTarget[_ui16Y*m_stRenderTargetStride+_ui16X*3];
			pui8RenderPixel[0] = _ui16Val;
			pui8RenderPixel[1] = _ui16Val;
			pui8RenderPixel[2] = _ui16Val;
		}
#else

		
		if ( _ui16X < _tBorderW || _ui16X >= (_tRenderW - _tBorderW) ) {				// Horizontal black border on PAL.
			if ( m_pofOutFormat == LSN_POF_6BIT_PALETTE ) {
				uint8_t * pui8RenderPixel = &m_pui8RenderTarget[_ui16Y*m_stRenderTargetStride+_ui16X];
				pui8RenderPixel[0] = 0x0F;
			}
			else if ( m_pofOutFormat == LSN_POF_9BIT_PALETTE ) {
				uint16_t * pui16RenderPixel = reinterpret_cast<uint16_t *>(&m_pui8RenderTarget[_ui16Y*m_stRenderTargetStride+_ui16X*sizeof(uint16_t)]);
				pui16RenderPixel[0] = 0x0F;
			}
			else if ( m_pofOutFormat == LSN_POF_RGB32 ) {
				uint8_t * pui8RenderPixel = &m_pui8RenderTarget[_ui16Y*m_stRenderTargetStride+_ui16X*4];
				// Above pixel processing done because Sprite 0 can be hit even inside these borders.
				pui8RenderPixel[0] = 0;
				pui8RenderPixel[1] = 0;
				pui8RenderPixel[2] = 0;
				pui8RenderPixel[3] = 0xFF;
			}
			else {
				uint8_t * pui8RenderPixel = &m_pui8RenderTarget[_ui16Y*m_stRenderTargetStride+_ui16X*3];
				// Above pixel processing done because Sprite 0 can be hit even inside these borders.
				pui8RenderPixel[0] = 0;
				pui8RenderPixel[1] = 0;
				pui8RenderPixel[2] = 0;
			}
		}
		else {
			if ( m_pofOutFormat == LSN_POF_6BIT_PALETTE ) {
				uint8_t * pui8RenderPixel = &m_pui8RenderTarget[_ui16Y*m_stRenderTargetStride+_ui16X];
				pui8RenderPixel[0] = uint8_t( _ui16Val ) & 0b111111;
			}
			else if ( m_pofOutFormat == LSN_POF_9BIT_PALETTE ) {
				uint16_t * pui16RenderPixel = reinterpret_cast<uint16_t *>(&m_pui8RenderTarget[_ui16Y*m_stRenderTargetStride+_ui16X*sizeof(uint16_t)]);
				pui16RenderPixel[0] = _ui16Val;
			}
			else if ( m_pofOutFormat == LSN_POF_RGB32 ) {
				uint8_t * pui8RenderPixel = &m_pui8RenderTarget[_ui16Y*m_stRenderTargetStride+_ui16X*4];
				pui8RenderPixel[0] = m_pPalette.uVals[_ui16Val].ui8Rgb[0];
				pui8RenderPixel[1] = m_pPalette.uVals[_ui16Val].ui8Rgb[1];
				pui8RenderPixel[2] = m_pPalette.uVals[_ui16Val].ui8Rgb[2];
				pui8RenderPixel[3] = 0xFF;
			}
			else {
				uint8_t * pui8RenderPixel = &m_pui8RenderTarget[_ui16Y*m_stRenderTargetStride+_ui16X*3];
				pui8RenderPixel[0] = m_pPalette.uVals[_ui16Val].ui8Rgb[0];
				pui8RenderPixel[1] = m_pPalette.uVals[_ui16Val].ui8Rgb[1];
				pui8RenderPixel[2] = m_pPalette.uVals[_ui16Val].ui8Rgb[2];
			}
		}
#endif	// #ifdef LSN_SHOW_PIXEL
		
		}

		/**
		 * Redoes the last background pixel with a different fine X.  A CPU write drives the stale data bus (the last value read) for the
		 *	first part of the cycle, and the fine X latch passes it straight through, so the dot that runs between the write cycle's PHI1
		 *	and the real data sees the stale value's fine X.
		 *
		 * \param _ui8FineX The fine X that the last dot saw.
		 */
		inline void										RedoLastPixel( uint8_t _ui8FineX ) {
			uint8_t ui8BackgroundPixel = 0;
			uint8_t ui8BackgroundPalette = 0;
			if ( m_prLastPixel.bBg ) {
				const uint16_t ui16Bit = 0x8000 >> _ui8FineX;
				ui8BackgroundPixel = (((m_prLastPixel.ui16ShiftPatternHi & ui16Bit) > 0) << 1) |
					((m_prLastPixel.ui16ShiftPatternLo & ui16Bit) > 0);
				ui8BackgroundPalette = (((m_prLastPixel.ui16ShiftAttribHi & ui16Bit) > 0) << 1) |
					((m_prLastPixel.ui16ShiftAttribLo & ui16Bit) > 0);
			}
			if ( ui8BackgroundPixel == m_prLastPixel.ui8BackgroundPixel && ui8BackgroundPalette == m_prLastPixel.ui8BackgroundPalette ) { return; }
			m_prLastPixel.ui8BackgroundPixel = ui8BackgroundPixel;
			m_prLastPixel.ui8BackgroundPalette = ui8BackgroundPalette;
			m_psStatusPending.s.ui8Sprite0Hit = 0;
			const uint16_t ui16Val = ComposePixel( ui8BackgroundPixel, ui8BackgroundPalette, m_prLastPixel.ui8ForegroundPixel, m_prLastPixel.ui8ForegroundPalette,
				m_prLastPixel.ui8ForegroundPriority, m_prLastPixel.bSprite0, m_prLastPixel.ui16X );
			OutputPixel( m_prLastPixel.ui16ThisX, m_prLastPixel.ui16ThisY, m_prLastPixel.ui16X, m_prLastPixel.ui16Y, ui16Val );
		}

		/**
		 * Renders a pixel based on the current state of the PPU.  The display bits of PPUMASK are taken 1 dot after the write.
		 *
		 * \tparam _bFirstDot True for dot 1 of scanline 0, where every sprite is drawn if the dot before it was skipped (odd frames).
		 */
		template <bool _bFirstDot = false>
		inline void										RenderPixel() {
			uint16_t ui16ThisX = uint16_t( m_ui16CurX ), ui16ThisY = uint16_t( m_ui16CurY );
			uint16_t ui16X, ui16Y;
			if ( CycleToRenderTarget( ui16ThisX, ui16ThisY, ui16X, ui16Y ) ) {
				
				uint16_t ui16Val = 0x0F;
				if ( (m_bFlipOutput && ui16Y >= _tRender) || (!m_bFlipOutput && ui16Y < _tPreRender) ) {}													// Black pre-render scanline on PAL.
				else {
					const LSN_PPUMASK & pmOut = m_dvPpuMaskDelay.template ValueWithDelay<2>();
					const bool bBg = pmOut.s.ui8ShowBackground && (pmOut.s.ui8LeftBackground || ui16X >= 8);
					uint8_t ui8BackgroundPixel = 0;
					uint8_t ui8BackgroundPalette = 0;
					if ( bBg ) {
						const uint16_t ui16Bit = 0x8000 >> m_ui8FineScrollX;
						ui8BackgroundPixel = (((m_ui16ShiftPatternHi & ui16Bit) > 0) << 1) |
							((m_ui16ShiftPatternLo & ui16Bit) > 0);
						ui8BackgroundPalette = (((m_ui16ShiftAttribHi & ui16Bit) > 0) << 1) |
							((m_ui16ShiftAttribLo & ui16Bit) > 0);
					}

					uint8_t ui8ForegroundPixel = 0;
					uint8_t ui8ForegroundPalette = 0;
					uint8_t ui8ForegroundPriority = 0;
					bool bIsRenderingSprite0 = false;
					if ( pmOut.s.ui8ShowSprites && (pmOut.s.ui8LeftSprites || ui16X >= 8) &&
						((m_asActiveSprites.ui64ShiftLo | m_asActiveSprites.ui64ShiftHi) & 0x8080808080808080ULL) ) {
						const bool bAll = _bFirstDot && m_bSkipDot;
						for ( uint8_t I = 0; I < 8; ++I ) {
							if ( m_asActiveSprites.ui8X[I] == 0 || bAll ) {
								ui8ForegroundPixel = (((m_asActiveSprites.ui8ShiftHi[I] & 0x80) > 0) << 1) |
									((m_asActiveSprites.ui8ShiftLo[I] & 0x80) > 0);
								ui8ForegroundPalette = (m_asActiveSprites.ui8Latch[I] & 0x03) + 4;
								ui8ForegroundPriority = (m_asActiveSprites.ui8Latch[I] & 0x20) == 0;

								if ( ui8ForegroundPixel != 0 ) {
									bIsRenderingSprite0 = (I == 0);
									break;
								}
							}
						}
					}

					if constexpr ( _tRegCode == LSN_PM_NTSC_M || _tRegCode == LSN_PM_NTSC_J ) {
						m_prLastPixel.ui64Cycle = m_ui64Cycle;
						m_prLastPixel.ui16ThisX = ui16ThisX;
						m_prLastPixel.ui16ThisY = ui16ThisY;
						m_prLastPixel.ui16X = ui16X;
						m_prLastPixel.ui16Y = ui16Y;
						m_prLastPixel.ui16ShiftPatternLo = m_ui16ShiftPatternLo;
						m_prLastPixel.ui16ShiftPatternHi = m_ui16ShiftPatternHi;
						m_prLastPixel.ui16ShiftAttribLo = m_ui16ShiftAttribLo;
						m_prLastPixel.ui16ShiftAttribHi = m_ui16ShiftAttribHi;
						m_prLastPixel.ui8BackgroundPixel = ui8BackgroundPixel;
						m_prLastPixel.ui8BackgroundPalette = ui8BackgroundPalette;
						m_prLastPixel.ui8ForegroundPixel = ui8ForegroundPixel;
						m_prLastPixel.ui8ForegroundPalette = ui8ForegroundPalette;
						m_prLastPixel.ui8ForegroundPriority = ui8ForegroundPriority;
						m_prLastPixel.bBg = bBg;
						m_prLastPixel.bSprite0 = bIsRenderingSprite0;
					}
					ui16Val = ComposePixel( ui8BackgroundPixel, ui8BackgroundPalette, ui8ForegroundPixel, ui8ForegroundPalette, ui8ForegroundPriority, bIsRenderingSprite0, ui16X );

//#define LSN_SHOW_PIXEL
#ifdef LSN_SHOW_PIXEL
					ui16Val = ui8BackgroundPalette * (255 / 4);// + ui8BackgroundPixel * 10;	// TMP
#endif	// #ifdef LSN_SHOW_PIXEL
				}
				OutputPixel( ui16ThisX, ui16ThisY, ui16X, ui16Y, ui16Val );
			}
		}

#ifdef LSN_GEN_PPU
		/**
		 * Executing a single PPU cycle.
		 */
		//template <unsigned _uX, unsigned _uY>
		std::string										Cycle_Generate( uint16_t _uX, uint16_t _uY ) {
#define LSN_LEFT				1
#define LSN_SPR_EVAL_START		(LSN_LEFT + 8 * 8)			// 65.
#define LSN_RIGHT				(_tRenderW + LSN_LEFT)		// 257.
#define LSN_NEXT_TWO			(LSN_RIGHT + 8 * 8)			// 321.
#define LSN_DUMMY_BEGIN			(LSN_NEXT_TWO + 8 * 2)		// 337.

			std::string sRet;

			const uint16_t ui61RenderHeight = _tPreRender + _tRender;

			// Clear V-blank and friends.  Moved to the start of the next tick following the normal tick where it should happen.
			//	This keeps the flags alive until the CPU can read them if that happens on the same PPU tick as they should be cleared.
			if ( _uY == _tDotHeight - 1 && _uX == 1 /*+ 1*/ ) {
				sRet += "\r\n"
				"	m_ui8StatusPreClear = m_psPpuStatus.ui8Reg;\r\n"
				"	m_psPpuStatus.s.ui8VBlank = 0;\r\n"
				"	m_psPpuStatus.s.ui8SpriteOverflow = 0;\r\n"
				"	m_psPpuStatus.s.ui8Sprite0Hit = 0;\r\n"
				"	m_bSuppressNmi = false;\r\n"
				"	m_pnNmiTarget->ClearNmi();\r\n"
				"	PreRenderOamGlitches();\r\n";
			}
			

			// Unused reads at the end of a line.
			if ( ((_uY >= 0 && _uY < ui61RenderHeight) || (_uY == _tDotHeight - 1)) &&
				(_uX >= LSN_DUMMY_BEGIN) ) {
				{
					if ( (_uX - LSN_LEFT) % 2 == 0 ) {
						sRet += "\r\n"
						"	if ( m_bRendering ) {\r\n"
						"		// LSN_PPU_NAMETABLES = 0x2000.\r\n"
						"		m_ui8NtAtBuffer = Read( LSN_PPU_NAMETABLES | (m_paPpuAddrV.ui16Addr & 0x0FFF) );\r\n"
						"	}\r\n";
					}
					if ( (_uX - LSN_LEFT) % 2 == 1 ) {
#if 0					// Makin this a do-nothing reduces the number of unique functions, improving performance.
						sRet += "\r\n"
						"	/*m_ui8NextTileId = */m_ui8NtAtBuffer;\r\n";
#endif	// #if 0
					}
				}
			}


			// Sprites.
			if ( ((_uY >= 0 && _uY < ui61RenderHeight) || (_uY == _tDotHeight - 1)) ) {
				// Sprite secondary OAM clear.
				if ( (_uX >= LSN_LEFT && _uX < LSN_SPR_EVAL_START) ) {
					sRet += "\r\n"
					"	Pixel_Clear_Sprite<";
					sRet += (_uX & 1) ? "true" : "false";
					sRet += ">();\r\n";
				}
				// Sprite evaluation.
				
				if ( (_uX >= LSN_SPR_EVAL_START && _uX < LSN_RIGHT) ) {
					sRet += "\r\n"
					"	Pixel_Evaluation_Sprite<";
					sRet += (_uX & 1) ? "true" : "false";
					sRet += ">();\r\n";
				}
				// Sprite fetches.
				if ( (_uX >= LSN_RIGHT && _uX < LSN_NEXT_TWO) ) {
					sRet += "\r\n"
					"	Pixel_Fetch_Sprite<" + std::to_string( (_uX - LSN_RIGHT) / 8 ) + ", " + std::to_string( (_uX - LSN_RIGHT) % 8 ) + ">();	// Sprite fetches (257-320).\r\n";
				}
				if ( _uX >= LSN_NEXT_TWO ) {
					sRet += "\r\n"
					"	Pixel_Idle_Sprite();\r\n";
				}

				// Secondary OAM address reset (armed on dots 63, 255, and 339, done at the end of the next dot).
				if ( _uX == LSN_SPR_EVAL_START - 2 || _uX == LSN_RIGHT - 2 || _uX == _tDotWidth - 2 ) {
					sRet += "\r\n"
					"	Pixel_Reset_Oam2<true>();\r\n";
				}
				if ( _uX == LSN_SPR_EVAL_START - 1 || _uX == LSN_RIGHT - 1 || _uX == _tDotWidth - 1 ) {
					sRet += "\r\n"
					"	Pixel_Reset_Oam2<false>();\r\n";
				}
				// Unless rendering is on during dot 339, the sprite counters stay stopped, so every sprite is drawn as soon as rendering resumes.
				if ( _uX == _tDotWidth - 2 ) {
					sRet += "\r\n"
					"	if ( !m_bRendering ) { m_asActiveSprites.ui64X = 0; }\r\n";
				}

				if ( (_uX >= (LSN_LEFT + 1) && _uX <= LSN_RIGHT) ) {
					sRet += "\r\n"
					"	Pixel_Shift_Sprite<";
					sRet += (_uX == LSN_LEFT + 1 && _uY == 0) ? "true" : "false";
					sRet += ">();\r\n";
				}
			}


			// ==============================================================================
			// Background Memory Fetches (1-256, 321-336)
			// ==============================================================================
			if ( ((_uY >= 0 && _uY < ui61RenderHeight) || (_uY == _tDotHeight - 1)) &&
				((_uX >= LSN_LEFT && _uX < LSN_RIGHT) || (_uX >= LSN_NEXT_TWO && _uX < LSN_DUMMY_BEGIN)) ) {
	
				sRet += "\r\n	if ( m_bRendering ) {\r\n";

				if ( (_uX - LSN_LEFT) % 8 == 0 ) {
					sRet += "\r\n"
					"		// LSN_PPU_NAMETABLES = 0x2000.\r\n"
					"		m_ui8NtAtBuffer = Read( LSN_PPU_NAMETABLES | (m_paPpuAddrV.ui16Addr & 0x0FFF) );\r\n";
				}
				if ( (_uX - LSN_LEFT) % 8 == 1 ) {
					sRet += "\r\n"
					"		m_ui8NextTileId = m_ui8NtAtBuffer;\r\n";
				}
				if ( (_uX - LSN_LEFT) % 8 == 2 ) {
					sRet += "\r\n"
					"		// LSN_PPU_NAMETABLES = 0x2000.\r\n"
					"		// LSN_PPU_ATTRIBUTE_TABLE_OFFSET = 0x03C0.\r\n"
					"		m_ui8NtAtBuffer = Read( (LSN_PPU_NAMETABLES + LSN_PPU_ATTRIBUTE_TABLE_OFFSET) | (m_paPpuAddrV.s.ui16NametableY << 11) |\r\n"
					"			(m_paPpuAddrV.s.ui16NametableX << 10) |\r\n"
					"			((m_paPpuAddrV.s.ui16CourseY >> 2) << 3) |\r\n"
					"			(m_paPpuAddrV.s.ui16CourseX >> 2) );\r\n"
					"		if ( m_paPpuAddrV.s.ui16CourseY & 0x2 ) { m_ui8NtAtBuffer >>= 4; }\r\n"
					"		if ( m_paPpuAddrV.s.ui16CourseX & 0x2 ) { m_ui8NtAtBuffer >>= 2; }\r\n"
					"		m_ui8NtAtBuffer &= 0x3;\r\n";
				}
				if ( (_uX - LSN_LEFT) % 8 == 3 ) {
					sRet += "\r\n"
					"		m_ui8NextTileAttribute = m_ui8NtAtBuffer;\r\n";
				}
				if ( (_uX - LSN_LEFT) % 8 == 4 ) {
					sRet += "\r\n"
					"		// LSN_PPU_PATTERN_TABLES = 0x0000.\r\n"
					"		m_ui8NtAtBuffer = Read( LSN_PPU_PATTERN_TABLES | ((m_pcPpuCtrl.s.ui8BackgroundTileSelect << 12) +\r\n"
					"			(static_cast<uint16_t>(m_ui8NextTileId) << 4) +\r\n"
					"			(m_paPpuAddrV.s.ui16FineY) +\r\n"
					"			0) );\r\n";
				}
				if ( (_uX - LSN_LEFT) % 8 == 5 ) {
					sRet += "\r\n"
					"		m_ui8NextTileLsb = m_ui8NtAtBuffer;\r\n";
				}
				if ( (_uX - LSN_LEFT) % 8 == 6 ) {
					sRet += "\r\n"
					"		// LSN_PPU_PATTERN_TABLES = 0x0000.\r\n"
					"		m_ui8NtAtBuffer = Read( LSN_PPU_PATTERN_TABLES | ((m_pcPpuCtrl.s.ui8BackgroundTileSelect << 12) +\r\n"
					"			(static_cast<uint16_t>(m_ui8NextTileId) << 4) +\r\n"
					"			(m_paPpuAddrV.s.ui16FineY) +\r\n"
					"			8) );\r\n";
				}
				if ( (_uX - LSN_LEFT) % 8 == 7 ) {
					sRet += "\r\n"
					"		m_ui8NextTileMsb = m_ui8NtAtBuffer;\r\n";
				}
	
				sRet += "	}\r\n";
			}

			// ==============================================================================
			// Garbage fetches (257-320).
			// ==============================================================================
			if ( ((_uY >= 0 && _uY < ui61RenderHeight) || (_uY == _tDotHeight - 1)) &&
				(_uX >= LSN_RIGHT && _uX < LSN_NEXT_TWO) ) {
				sRet += "\r\n	if ( m_bRendering ) {\r\n";
				{
					// This has 2 pattern fetches instead of a pattern fetch and then an attribute fetch.
					// It also sets OAMADDR to 0.
					if ( (_uX - LSN_LEFT) % 8 == 0 ) {
						sRet += "\r\n"
						"		m_ui8OamAddr = 0;\r\n"
						"		// LSN_PPU_NAMETABLES = 0x2000.\r\n"
						"		m_ui8NtAtBuffer = Read( LSN_PPU_NAMETABLES | (m_paPpuAddrV.ui16Addr & 0x0FFF) );	// Garbage fetches (257-320).\r\n";
					}
					if ( (_uX - LSN_LEFT) % 8 == 1 ) {
#if 0					// Making this a do-nothing reduces the number of unique functions, improving performance.
						sRet += "\r\n"
						"		m_ui8OamAddr = 0;\r\n"
						"		/*m_ui8NextTileId = */m_ui8NtAtBuffer;\r\n";
#endif	// #if 0
					}
					if ( (_uX - LSN_LEFT) % 8 == 2 ) {
						sRet += "\r\n"
						"		m_ui8OamAddr = 0;\r\n"
						"		// LSN_PPU_NAMETABLES = 0x2000.\r\n"
						"		m_ui8NtAtBuffer = Read( LSN_PPU_NAMETABLES | (m_paPpuAddrV.ui16Addr & 0x0FFF) );	// Garbage fetches (257-320).\r\n";
					}
					if ( (_uX - LSN_LEFT) % 8 == 3 ) {
#if 0					// Making this a do-nothing reduces the number of unique functions, improving performance.
						sRet += "\r\n"
						"		m_ui8OamAddr = 0;\r\n"
						"		/*m_ui8NextTileId = */m_ui8NtAtBuffer;\r\n";
#endif	// #if 0
					}
					if ( (_uX - LSN_LEFT) % 8 == 4 ) {
						sRet += "\r\n"
						"		m_ui8OamAddr = 0;\r\n";
					}
					if ( (_uX - LSN_LEFT) % 8 == 5 ) {
						sRet += "\r\n"
						"		m_ui8OamAddr = 0;\r\n";
					}
					if ( (_uX - LSN_LEFT) % 8 == 6 ) {
						sRet += "\r\n"
						"		m_ui8OamAddr = 0;\r\n";
					}
					if ( (_uX - LSN_LEFT) % 8 == 7 ) {
						sRet += "\r\n"
						"		m_ui8OamAddr = 0;\r\n";
					}
				}
				sRet += "	}\r\n";
			}

			// ==============================================================================
			// Background Shifting and Reloading (1-256, 321-336)
			// ==============================================================================
			if ( ((_uY >= 0 && _uY < ui61RenderHeight) || (_uY == _tDotHeight - 1)) &&
				((_uX >= LSN_LEFT && _uX < LSN_RIGHT) || (_uX >= LSN_NEXT_TWO && _uX < LSN_DUMMY_BEGIN)) ) {
	
				// The pattern shifters shift in 0 (low) and 1 (high), and the attribute shifters shift in their attribute latch (bit 0).
				sRet += "\r\n	if ( m_bRendering ) {\r\n"
				"		m_ui16ShiftPatternLo <<= 1;\r\n"
				"		m_ui16ShiftPatternHi = (m_ui16ShiftPatternHi << 1) | 1;\r\n"
				"		m_ui16ShiftAttribLo = (m_ui16ShiftAttribLo << 1) | (m_ui16ShiftAttribLo & 1);\r\n"
				"		m_ui16ShiftAttribHi = (m_ui16ShiftAttribHi << 1) | (m_ui16ShiftAttribHi & 1);\r\n";
	
				// Reload on dots 9, 17, 25...
				if ( (_uX - LSN_LEFT) % 8 == 0 ) {
					sRet += "\r\n"
					"		m_ui16ShiftPatternLo = (m_ui16ShiftPatternLo & 0xFF00) | m_ui8NextTileLsb;\r\n"
					"		m_ui16ShiftPatternHi = (m_ui16ShiftPatternHi & 0xFF00) | m_ui8NextTileMsb;\r\n"
					"\r\n"
					"		m_ui16ShiftAttribLo  = (m_ui16ShiftAttribLo & 0xFF00) | ((m_ui8NextTileAttribute & 0b01) ? 0xFF : 0x00);\r\n"
					"		m_ui16ShiftAttribHi  = (m_ui16ShiftAttribHi & 0xFF00) | ((m_ui8NextTileAttribute & 0b10) ? 0xFF : 0x00);\r\n";
				}
	
				sRet += "	}\r\n";
			}

			// ==============================================================================
			// Render.
			// ==============================================================================
			{
				uint16_t ui16X, ui16Y;
				if ( CycleToRenderTarget( _uX, _uY, ui16X, ui16Y ) ) {
					sRet += "\r\n";
					sRet += (_uX == LSN_LEFT && _uY == 0) ? "	RenderPixel<true>();\r\n" : "	RenderPixel();\r\n";
				}
			}			

			// ==============================================================================
			// Background processing (1-256, 321-336).
			// ==============================================================================
			sRet += "\r\n"
			"	if ( m_bRendering ) {\r\n";
			
			
			// Increase H and V.
			if ( ((_uY >= 0 && _uY < ui61RenderHeight) || (_uY == _tDotHeight - 1)) &&
				((_uX >= LSN_LEFT && _uX < LSN_RIGHT) || (_uX >= LSN_NEXT_TWO && _uX < LSN_DUMMY_BEGIN)) ) {
				if ( (_uX - LSN_LEFT) % 8 == 7 ) {
					sRet += "\r\n"
					"	// Increase v.H.\r\n"
					"	IncHorizontal();\r\n";
				}
				if ( _uX == LSN_RIGHT - 1 ) {
					sRet += "\r\n"
					"	// Increase v.V.\r\n"
					"	IncVertical();\r\n";
				}
			}

			// Transfer horizontal T -> V.
			if ( ((_uY >= 0 && _uY < ui61RenderHeight) || (_uY == _tDotHeight - 1)) &&
				(_uX == LSN_RIGHT) ) {
				sRet += "\r\n"
				"	m_paPpuAddrV.s.ui16NametableX = m_paPpuAddrT.s.ui16NametableX;\r\n"
				"	m_paPpuAddrV.s.ui16CourseX = m_paPpuAddrT.s.ui16CourseX;\r\n";
			}

			// Copy vertical T into V.
			if ( (_uY == _tDotHeight - 1) && (_uX >= 280 && _uX < 305) ) {
				sRet += "\r\n"
				"	m_paPpuAddrV.s.ui16FineY = m_paPpuAddrT.s.ui16FineY;\r\n"
				"	m_paPpuAddrV.s.ui16NametableY = m_paPpuAddrT.s.ui16NametableY;\r\n"
				"	m_paPpuAddrV.s.ui16CourseY = m_paPpuAddrT.s.ui16CourseY;\r\n";
			}

			sRet +=	
			"	}\r\n";

			// Swap render targets.
			if ( _uY == ui61RenderHeight && _uX == (1 + _tRenderW) ) {
				sRet += "\r\n"
				"	if ( m_pdhHost ) {\r\n"
				"		if ( m_pui8RenderTarget ) {\r\n"
				"			if ( DebugSideDisplay() ) {\r\n"
				"				for ( uint16_t I = 0; I < 2; ++I ) {\r\n"
				"					for ( uint16_t ui16TileY = 0; ui16TileY < 16; ++ui16TileY ) {\r\n"
				"						for ( uint16_t ui16TileX = 0; ui16TileX < 16; ++ui16TileX ) {\r\n"
				"							uint16_t ui16Offset = ui16TileY * 256 + ui16TileX * 16;\r\n"
				"							for ( uint16_t ui16Row = 0; ui16Row < 8; ++ui16Row ) {\r\n"
				"								uint8_t ui8TileLsb = Read<false, true>( 0x1000 * I + ui16Offset + ui16Row + 0 );\r\n"
				"								uint8_t ui8TileMsb = Read<false, true>( 0x1000 * I + ui16Offset + ui16Row + 8 );\r\n"
				"								for ( uint16_t ui16Col = 0; ui16Col < 8; ++ui16Col ) {\r\n"
				"									uint8_t ui8Pixel = (ui8TileLsb & 0x01) + (ui8TileMsb & 0x01);\r\n"
				"									ui8TileLsb >>= 1;\r\n"
				"									ui8TileMsb >>= 1;\r\n"
				"									uint16_t ui16X = ui16TileX * 8 + (7 - ui16Col);\r\n"
				"									ui16X += _tRenderW;\r\n"
				"\r\n"
				"									uint16_t ui16Y = I * (16 * 8) + ui16TileY * 8 + ui16Row;\r\n"
				"									ui16Y = (_tRender - 1) - ui16Y;\r\n"
				"									if ( ui16Y < _tRender ) {\r\n"
				"\r\n"
				"										uint8_t * pui8This = &m_pui8RenderTarget[ui16Y*m_stRenderTargetStride+ui16X*3];\r\n"
				"										uint8_t ui8Val = ui8Pixel * (255 / 4);\r\n"
				"										pui8This[0] = pui8This[1] = pui8This[2] = ui8Val;\r\n"
				"									}\r\n"
				"								}\r\n"
				"							}\r\n"
				"						}\r\n"
				"					}\r\n"
				"				}\r\n"
				"			}\r\n"
				"		}\r\n"
				"		m_pdhHost->Swap();\r\n"
				"	}\r\n";
				//"Pixel_Swap_Control();\r\n";
			}

			// Set V-blank and friends.
			if ( _uY == (_tPreRender + _tRender + _tPostRender) && _uX == 1 ) {
				sRet += "\r\n"
				"	// [1, 241] on NTSC.\r\n"
				"	// [1, 241] on PAL.\r\n"
				"	// [1, 291] on Dendy.\r\n"
				"	TriggerNmi();\r\n";
			}

			// Clear V-blank and friends.
			/*if ( _uY == _tDotHeight - 1 && _uX == 1 ) {
				sRet += "\r\n"
				"m_psPpuStatus.s.ui8VBlank = 0;\r\n"
				"m_psPpuStatus.s.ui8SpriteOverflow = 0;\r\n"
				"m_psPpuStatus.s.ui8Sprite0Hit = 0;\r\n"
				"m_bSuppressNmi = false;\r\n"
				"m_pnNmiTarget->ClearNmi();\r\n";
			}*/

			// Log the first rendered pixel's cycle.
			if ( _uX == LSN_LEFT && _uY == 0 ) {
				sRet += "\r\n"
				"	m_ui64RenderStartCycle = m_ui64Cycle;\r\n";
			}

			//// End cycle.
			//sRet += "\r\n"
			//"++m_stCurCycle;\r\n";

			//// End frame.
			//{
			//	if ( _uY == _tDotHeight - 1 && _uX == _tDotWidth - 1 ) {
			//		sRet += "\r\n"
			//		"if constexpr ( _bOddFrameShenanigans ) {\r\n"
			//		"	if ( ((m_ui64Frame & 0x1) == 1) && m_bRendering ) {\r\n"
			//		"		m_stCurCycle = 1;\r\n"
			//		"	}\r\n"
			//		"	else {\r\n"
			//		"		m_stCurCycle = 0;\r\n"
			//		"	}\r\n"
			//		"}\r\n"
			//		"else {\r\n"
			//		"	m_stCurCycle = 0;\r\n"
			//		"}\r\n"
			//		"++m_ui64Frame;\r\n";
			//	}
			//}
			
			// 339: Decide whether to skip the dot.
			if ( _uY == _tDotHeight - 1 && _uX == _tDotWidth - 2 ) {
				sRet += "\r\n"
				"	if constexpr ( _bOddFrameShenanigans ) {\r\n"
				"		m_bSkipDot = ((m_ui64Frame & 0x1) == m_ui64SkipFrameParity) && bool( m_dvPpuMaskDelay.MostRecentValue().s.ui8ShowBackground | m_dvPpuMaskDelay.MostRecentValue().s.ui8ShowSprites );\r\n"
				"	}\r\n";
			}
			// 340: Go to the next frame, skipping dot 0 based off m_bSkipDot.
			if ( _uY == _tDotHeight - 1 && _uX == _tDotWidth - 1 ) {
				sRet += "\r\n"
				"	if constexpr ( _bOddFrameShenanigans ) {\r\n"
				"		if ( m_bSkipDot ) {\r\n"
				"			m_stCurCycle = 1;\r\n"
				"			++m_ui64Frame;\r\n"
				"		}\r\n"
				"		else {\r\n"
				"			m_stCurCycle = 0;\r\n"
				"			++m_ui64Frame;\r\n"
				"		}\r\n"
				"	}\r\n"
				"	else {\r\n"
				"		m_stCurCycle = 0;\r\n"
				"		++m_ui64Frame;\r\n"
				"	}\r\n";
			}
			else {
				sRet += "\r\n"
				"	++m_stCurCycle;\r\n";
			}

			// Remove empty if(){} blocks.
			sRet = CUtilities::Replace( sRet, std::string( "	if ( m_bRendering ) {\r\n" "	}\r\n" ), std::string() );
			while ( sRet.size() >= 2 && sRet[0] == '\r' && sRet[1] == '\n' ) {
				sRet.erase( sRet.begin(), sRet.begin() + 2 );
			}

			return sRet;
#undef LSN_DUMMY_BEGIN
#undef LSN_NEXT_TWO
#undef LSN_SPR_EVAL_START
#undef LSN_RIGHT
#undef LSN_LEFT
		}

		/**
		 * Generates the PPU functions and the code to create the table.
		 */
		void											GenerateCycleFuncs() {
			struct LSN_TABLE_INDICES {
				uint16_t								ui16X;
				uint16_t								ui16Y;

				/*bool									operator < ( const LSN_TABLE_INDICES &_tiOther ) const {
				}*/
			};
			typedef std::vector<LSN_TABLE_INDICES>		CStringList;
			std::map<std::string, CStringList> mMap;

			LSN_TABLE_INDICES tiI = { 0, 0 };
			while ( tiI.ui16Y < _tDotHeight ) {
				while ( tiI.ui16X < _tDotWidth ) {
					std::string sThis = Cycle_Generate( tiI.ui16X, tiI.ui16Y );
					
					auto aInMap = mMap.find( sThis );
					if ( aInMap == mMap.end() ) {
						CStringList slList;
						slList.push_back( tiI );
						mMap.insert( std::make_pair( sThis, slList ) );
					}
					else {
						aInMap->second.push_back( tiI );
					}
					++tiI.ui16X;
				}
				++tiI.ui16Y;
				tiI.ui16X = 0;
			}

			auto FuncName = []( const CStringList &_slDots ) {
				std::string sName = "Cycle_" + std::to_string( GenFuncId() ) + "_";
				size_t I = 0;
				for ( ; I < _slDots.size() && I < 10; ++I ) {
					sName += "_" + std::to_string( _slDots[I].ui16X ) + "x" + std::to_string( _slDots[I].ui16Y );
				}
				if ( I < _slDots.size() ) {
					sName += "_X";
				}
				return sName;
			};

			
			::OutputDebugStringA( (std::string( "if constexpr ( _tRegCode == " ) + GenRegionName() + " ) {\r\n").c_str() );

			for ( auto I = mMap.begin(); I != mMap.end(); ++I ) {
				std::string sTmp;
				sTmp = "	{\r\n";
				sTmp += "		PfCycles pfTmp = &CPpu2C0X::" + FuncName( (*I).second ) + ";\r\n";
				::OutputDebugStringA( sTmp.c_str() );
				sTmp = "";
				for ( size_t J = 0; J < (*I).second.size(); ++J ) {
					sTmp += "		m_cCycle[" + std::to_string( (*I).second[J].ui16Y * _tDotWidth + (*I).second[J].ui16X ) +
						"] = pfTmp;\r\n";
					::OutputDebugStringA( sTmp.c_str() );
					sTmp = "";
				}
				//sTmp += "&CPpu2C0X::" + FuncName( (*I).second ) + ";\r\n";
				sTmp += "	}\r\n";
				::OutputDebugStringA( sTmp.c_str() );
			}
			::OutputDebugStringA( "}\r\n" );

			::OutputDebugStringA( "\r\n\r\n\r\n" );

			for ( auto I = mMap.begin(); I != mMap.end(); ++I ) {
				std::string sTmp = "void LSN_FASTCALL								" + FuncName( (*I).second ) + "() {\r\n" +
					(*I).first +
					"}\r\n\r\n\r\n";
				::OutputDebugStringA( sTmp.c_str() );
			}
			volatile int gjghg = 0;
			(void)gjghg;
		}
#endif	// #ifdef LSN_GEN_PPU

#include "LSNGenFuncsNtsc.inl"
#include "LSNGenFuncsNtscJ.inl"
#include "LSNGenFuncsPal.inl"
#include "LSNGenFuncsDendy.inl"
#include "LSNGenFuncsPalM.inl"
#include "LSNGenFuncsPalN.inl"
	};
	


	// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
	// DEFINITIONS
	// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
	// == Types.
#define LSN_PPU_TYPE( REGION )							LSN_PM_ ## REGION,																									\
														LSN_PM_ ## REGION ## _DOTS_X, LSN_PM_ ## REGION ## _SCANLINES,														\
														LSN_PM_ ## REGION ## _PRERENDER, LSN_PM_ ## REGION ## _RENDER_LINES, LSN_PM_ ## REGION ## _POSTRENDER_LINES,		\
														LSN_PM_ ## REGION ## _RENDER_WIDTH, LSN_PM_ ## REGION ## _H_BORDER
	/**
	 * An NTSC PPU.
	 */
	typedef CPpu2C0X<LSN_PPU_TYPE( NTSC_M ), true, 128, 105>												CNtscPpu;
	// 292.57142857142857142857142857143�240

	/**
	 * An NTSC-J (Famicom) PPU.  Its timing matches the NTSC-M PPU, but it is a separate type so that it has its own cycle table and reports
	 *	its own region (PpuRegion()).
	 */
	typedef CPpu2C0X<LSN_PPU_TYPE( NTSC_J ), true, 128, 105>												CNtscJPpu;
	// 292.57142857142857142857142857143�240

	/**
	 * A PAL PPU.
	 */
	typedef CPpu2C0X<LSN_PPU_TYPE( PAL ), false, 9440000, 6384411>
																											CPalPpu;
	// (59.0 * 125000.0) / (165.0 * (64489.0 / 2.0))
	// 14750000.0 / 10640685.0
	// 1.3861889530608226819983863820797
	// 354.8643719835706065915869138124�240
	// 354.8643719835706065915869138124 / 240 = 1.478601549931544194131612140885
	// 9440000.0 / 6384411.0 = 1.478601549931544194131612140885

	/**
	 * A Dendy PPU.
	 */
	typedef CPpu2C0X<LSN_PPU_TYPE( DENDY ), false, 9440000, 6384411>
																											CDendyPpu;
	// 354.86437198357060651687788777053356170654296875�240

	/**
	 * A PAL-M PPU.
	 */
	typedef CPpu2C0X<LSN_PPU_TYPE( PALM ), false, 128, 105>
																											CPalMPpu;
	// 292.57142857142857142857142857143�240

	/**
	 * A PAL-N PPU.
	 */
	typedef CPpu2C0X<LSN_PPU_TYPE( PALN ), true, 9440000, 6384411>
																											CPalNPpu;
	// 354.86437198357060651687788777053356170654296875�240

#undef LSN_PPU_TYPE


}	// namespace lsn

#undef LSN_CTRL_NAMETABLE_X
#undef LSN_CTRL_NAMETABLE_Y
