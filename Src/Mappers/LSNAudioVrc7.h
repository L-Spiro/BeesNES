/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Konami VRC7 audio (a 6-channel YM2413/OPLL derivative).  The synthesis model (tables, envelope generator, LFOs, and
 *	patch set) follows emu2413 by Mitsutaka Okazaki (MIT License, https://github.com/digital-sound-antiques/emu2413), which refers to
 *	andete's YM2413 notes and Nuke.YKT's VRC7 patch dump.
 */


#pragma once

#include "../LSNLSpiroNes.h"

#include <algorithm>
#include <cmath>
#include <cstring>


namespace lsn {

	/**
	 * Class CAudioVrc7
	 * \brief Konami VRC7 audio.
	 *
	 * Description: Konami VRC7 audio.  6 FM channels of 2 operators each, 15 fixed instruments plus 1 custom instrument, updated at
	 *	3.58 MHz / 72 (every 36 NTSC CPU cycles).
	 */
	class CAudioVrc7 {
	public :
		CAudioVrc7() {
			InitTables();
			Reset();
		}


		// == Functions.
		/**
		 * Resets the chip: all registers are cleared and every operator is silenced.
		 */
		void											Reset() {
			std::memset( m_ui8Regs, 0, sizeof( m_ui8Regs ) );
			std::memset( m_pPatches, 0, sizeof( m_pPatches ) );
			for ( size_t I = 1; I < 16; ++I ) {
				DumpToPatch( &Presets()[I*8], &m_pPatches[I*2] );
			}
			for ( size_t I = 0; I < LSN_SLOTS; ++I ) {
				ResetSlot( m_sSlots[I], I );
			}
			for ( size_t I = 0; I < LSN_CHANNELS; ++I ) {
				SetPatch( I, 0 );
			}
			m_ui32PmPhase = 0;
			m_ui32AmPhase = 0;
			m_ui32EgCounter = 0;
			m_ui32SlotKeyStatus = 0;
			m_ui8LfoAm = 0;
			m_ui8Test = 0;
			m_ui8Address = 0;
			m_ui8Divider = 0;
			m_i32Output = 0;
			for ( uint8_t I = 0; I < 0x40; ++I ) {
				WriteRegister( I, 0 );
			}
		}

		/**
		 * Writes the register-select port ($9010).
		 *
		 * \param _ui8Val The register index.
		 */
		inline void										WriteAddress( uint8_t _ui8Val ) {
			if ( !m_bInReset ) { m_ui8Address = _ui8Val; }
		}

		/**
		 * Writes the data port ($9030): the value goes to the register selected through $9010.
		 *
		 * \param _ui8Val The value to write.
		 */
		inline void										WriteData( uint8_t _ui8Val ) {
			if ( !m_bInReset ) { WriteRegister( m_ui8Address, _ui8Val ); }
		}

		/**
		 * Holds the chip in reset or releases it ($E000 bit 6).  While held, the chip is silent, its registers are cleared, and writes are ignored.
		 *
		 * \param _bReset True to hold the chip in reset.
		 */
		void											SetReset( bool _bReset ) {
			if ( _bReset && !m_bInReset ) {
				Reset();
			}
			m_bInReset = _bReset;
		}

		/**
		 * Is the chip held in reset?
		 *
		 * \return Returns true if $E000 bit 6 holds the chip in reset.
		 */
		inline bool										InReset() const { return m_bInReset; }

		/**
		 * Ticks with the CPU.  The chip produces a new sample every 36 CPU cycles.
		 */
		inline void										Tick() {
			if LSN_UNLIKELY( m_bInReset ) { return; }
			if LSN_UNLIKELY( ++m_ui8Divider == 36 ) {
				m_ui8Divider = 0;
				Update();
			}
		}

		/**
		 * Gets the current output sample.
		 *
		 * \return Returns the sum of the 6 channels, scaled so that 1 channel at full volume peaks near 1 APU pulse channel at full volume.
		 */
		inline float									Sample() const {
			return float( m_i32Output ) * LSN_OUTPUT_SCALE;
		}

		/**
		 * Gets the raw output of the last update (the sum of the 6 channels, each in the range -2047..2047).
		 *
		 * \return Returns the raw output.
		 */
		inline int32_t									RawOutput() const { return m_i32Output; }

		/**
		 * Writes a chip register directly.
		 *
		 * \param _ui8Reg The register index.
		 * \param _ui8Val The value to write.
		 */
		void											WriteRegister( uint8_t _ui8Reg, uint8_t _ui8Val ) {
			if ( _ui8Reg >= 0x40 ) { return; }
			m_ui8Regs[_ui8Reg] = _ui8Val;
			switch ( _ui8Reg ) {
				case 0x00 : {}
				case 0x01 : {
					LSN_PATCH &pPatch = m_pPatches[_ui8Reg];
					pPatch.ui8Am = (_ui8Val >> 7) & 1;
					pPatch.ui8Pm = (_ui8Val >> 6) & 1;
					pPatch.ui8Eg = (_ui8Val >> 5) & 1;
					pPatch.ui8Kr = (_ui8Val >> 4) & 1;
					pPatch.ui8Ml = _ui8Val & 15;
					RequestUserPatchUpdate( _ui8Reg, LSN_U_RKS | LSN_U_EG );
					break;
				}
				case 0x02 : {
					m_pPatches[0].ui8Kl = (_ui8Val >> 6) & 3;
					m_pPatches[0].ui8Tl = _ui8Val & 63;
					RequestUserPatchUpdate( 0, LSN_U_TLL );
					break;
				}
				case 0x03 : {
					m_pPatches[1].ui8Kl = (_ui8Val >> 6) & 3;
					m_pPatches[1].ui8Ws = (_ui8Val >> 4) & 1;
					m_pPatches[0].ui8Ws = (_ui8Val >> 3) & 1;
					m_pPatches[0].ui8Fb = _ui8Val & 7;
					RequestUserPatchUpdate( 0, LSN_U_WS );
					RequestUserPatchUpdate( 1, LSN_U_WS | LSN_U_TLL );
					break;
				}
				case 0x04 : {}
				case 0x05 : {
					LSN_PATCH &pPatch = m_pPatches[_ui8Reg-0x04];
					pPatch.ui8Ar = (_ui8Val >> 4) & 15;
					pPatch.ui8Dr = _ui8Val & 15;
					RequestUserPatchUpdate( _ui8Reg - 0x04, LSN_U_EG );
					break;
				}
				case 0x06 : {}
				case 0x07 : {
					LSN_PATCH &pPatch = m_pPatches[_ui8Reg-0x06];
					pPatch.ui8Sl = (_ui8Val >> 4) & 15;
					pPatch.ui8Rr = _ui8Val & 15;
					RequestUserPatchUpdate( _ui8Reg - 0x06, LSN_U_EG );
					break;
				}
				case 0x0F : {
					m_ui8Test = _ui8Val;
					break;
				}
				case 0x10 : {}
				case 0x11 : {}
				case 0x12 : {}
				case 0x13 : {}
				case 0x14 : {}
				case 0x15 : {
					const size_t sCh = _ui8Reg - 0x10;
					SetFNumber( sCh, _ui8Val + ((m_ui8Regs[0x20+sCh] & 1) << 8) );
					break;
				}
				case 0x20 : {}
				case 0x21 : {}
				case 0x22 : {}
				case 0x23 : {}
				case 0x24 : {}
				case 0x25 : {
					const size_t sCh = _ui8Reg - 0x20;
					SetFNumber( sCh, ((_ui8Val & 1) << 8) + m_ui8Regs[0x10+sCh] );
					SetBlock( sCh, (_ui8Val >> 1) & 7 );
					Car( sCh ).ui8SusFlag = (_ui8Val >> 5) & 1;
					Car( sCh ).ui8UpdateRequests |= LSN_U_EG;
					UpdateKeyStatus();
					break;
				}
				case 0x30 : {}
				case 0x31 : {}
				case 0x32 : {}
				case 0x33 : {}
				case 0x34 : {}
				case 0x35 : {
					const size_t sCh = _ui8Reg - 0x30;
					SetPatch( sCh, (_ui8Val >> 4) & 15 );
					Car( sCh ).ui8Volume = uint8_t( (_ui8Val & 15) << 2 );
					Car( sCh ).ui8UpdateRequests |= LSN_U_TLL;
					break;
				}
				default : {}
			}
		}


	protected :
		// == Enumerations.
		/** Envelope states. */
		enum LSN_EG_STATE : uint8_t {
			LSN_EG_ATTACK,															/**< Attack. */
			LSN_EG_DECAY,															/**< Decay toward the sustain level. */
			LSN_EG_SUSTAIN,															/**< Sustain (or a percussive tone's release at RR). */
			LSN_EG_RELEASE,															/**< Release after key-off. */
			LSN_EG_DAMP,															/**< The quick decay before an attack (after key-on). */
		};

		/** Pending slot updates. */
		enum LSN_UPDATE : uint8_t {
			LSN_U_WS										= 1,					/**< The waveform. */
			LSN_U_TLL										= 2,					/**< The total level and key-scale level. */
			LSN_U_RKS										= 4,					/**< The rate key scaling. */
			LSN_U_EG										= 8,					/**< The envelope rate. */
			LSN_U_ALL										= 0xFF,					/**< Everything. */
		};


		// == Types.
		/** One operator's instrument parameters. */
		struct LSN_PATCH {
			uint8_t										ui8Tl;									/**< Total level (modulator). */
			uint8_t										ui8Fb;									/**< Feedback (modulator). */
			uint8_t										ui8Eg;									/**< Sustained (1) or percussive (0) envelope. */
			uint8_t										ui8Ml;									/**< Frequency multiplier. */
			uint8_t										ui8Ar;									/**< Attack rate. */
			uint8_t										ui8Dr;									/**< Decay rate. */
			uint8_t										ui8Sl;									/**< Sustain level. */
			uint8_t										ui8Rr;									/**< Release rate. */
			uint8_t										ui8Kr;									/**< Key rate scaling. */
			uint8_t										ui8Kl;									/**< Key scale level. */
			uint8_t										ui8Am;									/**< Tremolo. */
			uint8_t										ui8Pm;									/**< Vibrato. */
			uint8_t										ui8Ws;									/**< Waveform (0 = sine, 1 = half-wave rectified sine). */
		};

		/** One operator. */
		struct LSN_SLOT {
			const LSN_PATCH *							ppPatch;								/**< The operator's patch. */
			const uint16_t *							pui16Wave;								/**< The waveform table. */
			uint32_t									ui32PgPhase;							/**< The 19-bit phase accumulator. */
			uint32_t									ui32PgOut;								/**< The 10-bit waveform index. */
			int16_t										i16Output[2];							/**< The last 2 outputs (for the modulator's feedback). */
			uint16_t									ui16BlkFnum;							/**< Block (3 bits) and F-number (9 bits). */
			uint16_t									ui16Fnum;								/**< F-number. */
			uint16_t									ui16Tll;								/**< Total level plus key-scale level, in envelope steps. */
			uint8_t										ui8Blk;									/**< Block (octave). */
			uint8_t										ui8Type;								/**< 0 = modulator, 1 = carrier. */
			uint8_t										ui8EgState;								/**< The envelope state (LSN_EG_STATE). */
			uint8_t										ui8EgOut;								/**< The 7-bit envelope attenuation. */
			uint8_t										ui8EgRateH;								/**< The high part of the envelope rate. */
			uint8_t										ui8EgRateL;								/**< The low part of the envelope rate. */
			uint8_t										ui8EgShift;								/**< The envelope counter shift. */
			uint8_t										ui8Rks;									/**< The rate key scaling. */
			uint8_t										ui8KeyFlag;								/**< Keyed on. */
			uint8_t										ui8SusFlag;								/**< The channel's sustain bit ($2X bit 5). */
			uint8_t										ui8Volume;								/**< The channel volume (carrier), in 0.75 dB units. */
			uint8_t										ui8UpdateRequests;						/**< Pending updates (LSN_UPDATE). */
		};


		// == Members.
		static constexpr size_t							LSN_CHANNELS = 6;						/**< The number of channels. */
		static constexpr size_t							LSN_SLOTS = LSN_CHANNELS * 2;			/**< The number of operators. */
		static constexpr uint8_t						LSN_EG_MUTE = 127;						/**< The fully attenuated envelope. */
		static constexpr uint8_t						LSN_EG_MAX = LSN_EG_MUTE - 4;			/**< The envelope level at which an operator is silent. */
		static constexpr uint8_t						LSN_DAMPER_RATE = 12;					/**< The damp rate before an attack. */
		static constexpr float							LSN_OUTPUT_SCALE = 0.149f / 2047.0f;	/**< The output scale. */

		LSN_SLOT										m_sSlots[LSN_SLOTS];					/**< The operators (even = modulator, odd = carrier). */
		LSN_PATCH										m_pPatches[16*2];						/**< The instruments (0 = custom), modulator then carrier. */
		uint32_t										m_ui32PmPhase = 0;						/**< The vibrato LFO phase. */
		uint32_t										m_ui32AmPhase = 0;						/**< The tremolo LFO phase. */
		uint32_t										m_ui32EgCounter = 0;					/**< The envelope counter. */
		uint32_t										m_ui32SlotKeyStatus = 0;				/**< The keyed operators, 1 bit each. */
		int32_t											m_i32Output = 0;						/**< The last output. */
		uint8_t											m_ui8Regs[0x40] = {};					/**< The registers. */
		uint8_t											m_ui8PatchNumber[LSN_CHANNELS] = {};	/**< Each channel's instrument. */
		uint8_t											m_ui8LfoAm = 0;							/**< The tremolo LFO output. */
		uint8_t											m_ui8Test = 0;							/**< The test register ($0F). */
		uint8_t											m_ui8Address = 0;						/**< The register selected through $9010. */
		uint8_t											m_ui8Divider = 0;						/**< Counts CPU cycles to the next update. */
		bool											m_bInReset = false;						/**< The chip is held in reset ($E000 bit 6). */


		// == Functions.
		/**
		 * Gets the fixed instruments (8 bytes each; instrument 0 is the custom instrument and is unused here).
		 *
		 * \return Returns the instrument table.
		 */
		static const uint8_t *							Presets() {
			static const uint8_t ui8Presets[16*8] = {
				0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
				0x03, 0x21, 0x05, 0x06, 0xE8, 0x81, 0x42, 0x27,
				0x13, 0x41, 0x14, 0x0D, 0xD8, 0xF6, 0x23, 0x12,
				0x11, 0x11, 0x08, 0x08, 0xFA, 0xB2, 0x20, 0x12,
				0x31, 0x61, 0x0C, 0x07, 0xA8, 0x64, 0x61, 0x27,
				0x32, 0x21, 0x1E, 0x06, 0xE1, 0x76, 0x01, 0x28,
				0x02, 0x01, 0x06, 0x00, 0xA3, 0xE2, 0xF4, 0xF4,
				0x21, 0x61, 0x1D, 0x07, 0x82, 0x81, 0x11, 0x07,
				0x23, 0x21, 0x22, 0x17, 0xA2, 0x72, 0x01, 0x17,
				0x35, 0x11, 0x25, 0x00, 0x40, 0x73, 0x72, 0x01,
				0xB5, 0x01, 0x0F, 0x0F, 0xA8, 0xA5, 0x51, 0x02,
				0x17, 0xC1, 0x24, 0x07, 0xF8, 0xF8, 0x22, 0x12,
				0x71, 0x23, 0x11, 0x06, 0x65, 0x74, 0x18, 0x16,
				0x01, 0x02, 0xD3, 0x05, 0xC9, 0x95, 0x03, 0x02,
				0x61, 0x63, 0x0C, 0x00, 0x94, 0xC0, 0x33, 0xF6,
				0x21, 0x72, 0x0D, 0x00, 0xC1, 0xD5, 0x56, 0x06,
			};
			return ui8Presets;
		}

		/**
		 * Gets the exponent table: round((2^(x / 256) - 1) * 1024).
		 *
		 * \return Returns the 256-entry table.
		 */
		static uint16_t *								ExpTable() {
			static uint16_t ui16Table[256];
			return ui16Table;
		}

		/**
		 * Gets the full log-sine table: round(-log2(sin((x + 0.5) * pi / 512)) * 256) for the first quarter, mirrored, with bit 15 set for the
		 *	negative half.
		 *
		 * \return Returns the 1024-entry table.
		 */
		static uint16_t *								FullSinTable() {
			static uint16_t ui16Table[1024];
			return ui16Table;
		}

		/**
		 * Gets the half-wave rectified log-sine table (the negative half is fully attenuated).
		 *
		 * \return Returns the 1024-entry table.
		 */
		static uint16_t *								HalfSinTable() {
			static uint16_t ui16Table[1024];
			return ui16Table;
		}

		/**
		 * Gets the key-scale level table, indexed by (block << 4) | (F-number >> 5) and the key-scale level setting.
		 *
		 * \return Returns the 128 x 4 table.
		 */
		static uint16_t ( *								TllTable() )[4] {
			static uint16_t ui16Table[8*16][4];
			return ui16Table;
		}

		/**
		 * Builds the static tables.
		 */
		static void										InitTables() {
			static bool bInit = false;
			if ( bInit ) { return; }
			const double dPi = 3.14159265358979323846264338327950288;
			for ( int I = 0; I < 256; ++I ) {
				ExpTable()[I] = uint16_t( std::round( (std::exp2( double( I ) / 256.0 ) - 1.0) * 1024.0 ) );
			}
			uint16_t * pui16Full = FullSinTable();
			for ( int I = 0; I < 256; ++I ) {
				pui16Full[I] = uint16_t( std::round( -std::log2( std::sin( (double( I ) + 0.5) * dPi / 256.0 / 2.0 ) ) * 256.0 ) );
			}
			for ( int I = 0; I < 256; ++I ) {
				pui16Full[256+I] = pui16Full[255-I];
			}
			for ( int I = 0; I < 512; ++I ) {
				pui16Full[512+I] = uint16_t( 0x8000 | pui16Full[I] );
			}
			uint16_t * pui16Half = HalfSinTable();
			for ( int I = 0; I < 512; ++I ) {
				pui16Half[I] = pui16Full[I];
				pui16Half[512+I] = 0x0FFF;
			}
			static const double dKl[16] = { 0.000, 9.000, 12.000, 13.875, 15.000, 16.125, 16.875, 17.625, 18.000, 18.750, 19.125, 19.500, 19.875, 20.250, 20.625, 21.000 };
			for ( int32_t i32Fnum = 0; i32Fnum < 16; ++i32Fnum ) {
				for ( int32_t i32Block = 0; i32Block < 8; ++i32Block ) {
					for ( int32_t i32Kl = 0; i32Kl < 4; ++i32Kl ) {
						uint16_t &ui16Dst = TllTable()[(i32Block<<4)|i32Fnum][i32Kl];
						if ( i32Kl == 0 ) {
							ui16Dst = 0;
						}
						else {
							const int32_t i32Tmp = int32_t( dKl[i32Fnum] * 2.0 - 3.0 * 2.0 * (7 - i32Block) );
							ui16Dst = (i32Tmp <= 0) ? 0 : uint16_t( double( i32Tmp >> (3 - i32Kl) ) / 0.375 );
						}
					}
				}
			}
			bInit = true;
		}

		/**
		 * Decodes 8 instrument bytes into a modulator and a carrier patch.
		 *
		 * \param _pui8Dump The 8 instrument bytes.
		 * \param _ppPatch The modulator and carrier patches to fill.
		 */
		static void										DumpToPatch( const uint8_t * _pui8Dump, LSN_PATCH * _ppPatch ) {
			for ( size_t I = 0; I < 2; ++I ) {
				_ppPatch[I].ui8Am = (_pui8Dump[I] >> 7) & 1;
				_ppPatch[I].ui8Pm = (_pui8Dump[I] >> 6) & 1;
				_ppPatch[I].ui8Eg = (_pui8Dump[I] >> 5) & 1;
				_ppPatch[I].ui8Kr = (_pui8Dump[I] >> 4) & 1;
				_ppPatch[I].ui8Ml = _pui8Dump[I] & 15;
				_ppPatch[I].ui8Kl = (_pui8Dump[2+I] >> 6) & 3;
				_ppPatch[I].ui8Ar = (_pui8Dump[4+I] >> 4) & 15;
				_ppPatch[I].ui8Dr = _pui8Dump[4+I] & 15;
				_ppPatch[I].ui8Sl = (_pui8Dump[6+I] >> 4) & 15;
				_ppPatch[I].ui8Rr = _pui8Dump[6+I] & 15;
			}
			_ppPatch[0].ui8Tl = _pui8Dump[2] & 63;
			_ppPatch[1].ui8Tl = 0;
			_ppPatch[0].ui8Fb = _pui8Dump[3] & 7;
			_ppPatch[1].ui8Fb = 0;
			_ppPatch[0].ui8Ws = (_pui8Dump[3] >> 3) & 1;
			_ppPatch[1].ui8Ws = (_pui8Dump[3] >> 4) & 1;
		}

		/**
		 * Gets a channel's modulator.
		 *
		 * \param _sCh The channel.
		 * \return Returns the modulator.
		 */
		inline LSN_SLOT &								Mod( size_t _sCh ) { return m_sSlots[_sCh<<1]; }

		/**
		 * Gets a channel's carrier.
		 *
		 * \param _sCh The channel.
		 * \return Returns the carrier.
		 */
		inline LSN_SLOT &								Car( size_t _sCh ) { return m_sSlots[(_sCh<<1)|1]; }

		/**
		 * Resets an operator.
		 *
		 * \param _sSlot The operator.
		 * \param _sNumber The operator's index.
		 */
		void											ResetSlot( LSN_SLOT &_sSlot, size_t _sNumber ) {
			std::memset( &_sSlot, 0, sizeof( _sSlot ) );
			_sSlot.ui8Type = uint8_t( _sNumber % 2 );
			_sSlot.pui16Wave = FullSinTable();
			_sSlot.ui8EgState = LSN_EG_RELEASE;
			_sSlot.ui8EgOut = LSN_EG_MUTE;
			_sSlot.ppPatch = &m_pPatches[_sNumber%2];
		}

		/**
		 * Requests updates for the operators of every channel that uses the custom instrument.
		 *
		 * \param _sOp 0 for the modulators, 1 for the carriers.
		 * \param _ui8Flags The updates (LSN_UPDATE).
		 */
		void											RequestUserPatchUpdate( size_t _sOp, uint8_t _ui8Flags ) {
			for ( size_t I = 0; I < LSN_CHANNELS; ++I ) {
				if ( m_ui8PatchNumber[I] == 0 ) {
					m_sSlots[(I<<1)|_sOp].ui8UpdateRequests |= _ui8Flags;
				}
			}
		}

		/**
		 * Selects a channel's instrument.
		 *
		 * \param _sCh The channel.
		 * \param _ui8Num The instrument (0 = custom).
		 */
		void											SetPatch( size_t _sCh, uint8_t _ui8Num ) {
			m_ui8PatchNumber[_sCh] = _ui8Num;
			Mod( _sCh ).ppPatch = &m_pPatches[_ui8Num*2];
			Car( _sCh ).ppPatch = &m_pPatches[_ui8Num*2+1];
			Mod( _sCh ).ui8UpdateRequests |= LSN_U_ALL;
			Car( _sCh ).ui8UpdateRequests |= LSN_U_ALL;
		}

		/**
		 * Sets a channel's F-number.
		 *
		 * \param _sCh The channel.
		 * \param _ui32Fnum The 9-bit F-number.
		 */
		void											SetFNumber( size_t _sCh, uint32_t _ui32Fnum ) {
			for ( size_t I = 0; I < 2; ++I ) {
				LSN_SLOT &sSlot = m_sSlots[(_sCh<<1)|I];
				sSlot.ui16Fnum = uint16_t( _ui32Fnum );
				sSlot.ui16BlkFnum = uint16_t( (sSlot.ui16BlkFnum & 0xE00) | (_ui32Fnum & 0x1FF) );
				sSlot.ui8UpdateRequests |= LSN_U_EG | LSN_U_RKS | LSN_U_TLL;
			}
		}

		/**
		 * Sets a channel's block (octave).
		 *
		 * \param _sCh The channel.
		 * \param _ui8Blk The 3-bit block.
		 */
		void											SetBlock( size_t _sCh, uint8_t _ui8Blk ) {
			for ( size_t I = 0; I < 2; ++I ) {
				LSN_SLOT &sSlot = m_sSlots[(_sCh<<1)|I];
				sSlot.ui8Blk = _ui8Blk;
				sSlot.ui16BlkFnum = uint16_t( ((_ui8Blk & 7) << 9) | (sSlot.ui16BlkFnum & 0x1FF) );
				sSlot.ui8UpdateRequests |= LSN_U_EG | LSN_U_RKS | LSN_U_TLL;
			}
		}

		/**
		 * Keys operators on or off to match the $2X key bits.  Key-on starts the damp phase; key-off releases the carrier.
		 */
		void											UpdateKeyStatus() {
			uint32_t ui32New = 0;
			for ( size_t I = 0; I < LSN_CHANNELS; ++I ) {
				if ( m_ui8Regs[0x20+I] & 0x10 ) {
					ui32New |= 3U << (I * 2);
				}
			}
			const uint32_t ui32Changed = m_ui32SlotKeyStatus ^ ui32New;
			for ( size_t I = 0; I < LSN_SLOTS; ++I ) {
				if ( (ui32Changed >> I) & 1 ) {
					LSN_SLOT &sSlot = m_sSlots[I];
					if ( (ui32New >> I) & 1 ) {
						sSlot.ui8KeyFlag = 1;
						sSlot.ui8EgState = LSN_EG_DAMP;
					}
					else {
						sSlot.ui8KeyFlag = 0;
						if ( sSlot.ui8Type & 1 ) {
							sSlot.ui8EgState = LSN_EG_RELEASE;
						}
					}
					sSlot.ui8UpdateRequests |= LSN_U_EG;
				}
			}
			m_ui32SlotKeyStatus = ui32New;
		}

		/**
		 * Gets an operator's envelope parameter rate for its current state.
		 *
		 * \param _sSlot The operator.
		 * \return Returns the 4-bit rate.
		 */
		static inline uint8_t							ParameterRate( const LSN_SLOT &_sSlot ) {
			if ( (_sSlot.ui8Type & 1) == 0 && _sSlot.ui8KeyFlag == 0 ) { return 0; }
			switch ( _sSlot.ui8EgState ) {
				case LSN_EG_ATTACK : { return _sSlot.ppPatch->ui8Ar; }
				case LSN_EG_DECAY : { return _sSlot.ppPatch->ui8Dr; }
				case LSN_EG_SUSTAIN : { return _sSlot.ppPatch->ui8Eg ? 0 : _sSlot.ppPatch->ui8Rr; }
				case LSN_EG_RELEASE : {
					if ( _sSlot.ui8SusFlag ) { return 5; }
					return _sSlot.ppPatch->ui8Eg ? _sSlot.ppPatch->ui8Rr : 7;
				}
				case LSN_EG_DAMP : { return LSN_DAMPER_RATE; }
				default : { return 0; }
			}
		}

		/**
		 * Applies an operator's pending updates.
		 *
		 * \param _sSlot The operator.
		 */
		void											CommitSlotUpdate( LSN_SLOT &_sSlot ) {
			if ( _sSlot.ui8UpdateRequests & LSN_U_WS ) {
				_sSlot.pui16Wave = _sSlot.ppPatch->ui8Ws ? HalfSinTable() : FullSinTable();
			}
			if ( _sSlot.ui8UpdateRequests & LSN_U_TLL ) {
				const uint8_t ui8Tl = ((_sSlot.ui8Type & 1) == 0) ? _sSlot.ppPatch->ui8Tl : _sSlot.ui8Volume;
				_sSlot.ui16Tll = uint16_t( TllTable()[_sSlot.ui16BlkFnum>>5][_sSlot.ppPatch->ui8Kl] + (ui8Tl << 1) );
			}
			if ( _sSlot.ui8UpdateRequests & LSN_U_RKS ) {
				const uint32_t ui32Idx = _sSlot.ui16BlkFnum >> 8;
				_sSlot.ui8Rks = _sSlot.ppPatch->ui8Kr ? uint8_t( ui32Idx ) : uint8_t( ui32Idx >> 2 );
			}
			if ( _sSlot.ui8UpdateRequests & (LSN_U_RKS | LSN_U_EG) ) {
				const uint8_t ui8Rate = ParameterRate( _sSlot );
				if ( ui8Rate == 0 ) {
					_sSlot.ui8EgShift = 0;
					_sSlot.ui8EgRateH = 0;
					_sSlot.ui8EgRateL = 0;
				}
				else {
					_sSlot.ui8EgRateH = uint8_t( std::min( 15, ui8Rate + (_sSlot.ui8Rks >> 2) ) );
					_sSlot.ui8EgRateL = _sSlot.ui8Rks & 3;
					if ( _sSlot.ui8EgState == LSN_EG_ATTACK ) {
						_sSlot.ui8EgShift = (0 < _sSlot.ui8EgRateH && _sSlot.ui8EgRateH < 12) ? uint8_t( 13 - _sSlot.ui8EgRateH ) : 0;
					}
					else {
						_sSlot.ui8EgShift = (_sSlot.ui8EgRateH < 13) ? uint8_t( 13 - _sSlot.ui8EgRateH ) : 0;
					}
				}
			}
			_sSlot.ui8UpdateRequests = 0;
		}

		/**
		 * Gets the envelope step pattern.
		 *
		 * \param _ui8RateL The low part of the rate.
		 * \param _ui32Idx The step index (0-7).
		 * \return Returns 0 or 1.
		 */
		static inline uint8_t							EgStep( uint8_t _ui8RateL, uint32_t _ui32Idx ) {
			static const uint8_t ui8Steps[4][8] = {
				{ 0, 1, 0, 1, 0, 1, 0, 1 },
				{ 0, 1, 0, 1, 1, 1, 0, 1 },
				{ 0, 1, 1, 1, 0, 1, 1, 1 },
				{ 0, 1, 1, 1, 1, 1, 1, 1 },
			};
			return ui8Steps[_ui8RateL][_ui32Idx&7];
		}

		/**
		 * Gets the attack step for the current envelope counter.
		 *
		 * \param _sSlot The operator.
		 * \param _ui32Counter The envelope counter.
		 * \return Returns the attack shift, or 0 for no step.
		 */
		static inline uint8_t							AttackStep( const LSN_SLOT &_sSlot, uint32_t _ui32Counter ) {
			switch ( _sSlot.ui8EgRateH ) {
				case 12 : { return uint8_t( 4 - EgStep( _sSlot.ui8EgRateL, (_ui32Counter & 0xC) >> 1 ) ); }
				case 13 : { return uint8_t( 3 - EgStep( _sSlot.ui8EgRateL, (_ui32Counter & 0xC) >> 1 ) ); }
				case 14 : { return uint8_t( 2 - EgStep( _sSlot.ui8EgRateL, (_ui32Counter & 0xC) >> 1 ) ); }
				case 0 : {}
				case 15 : { return 0; }
				default : { return EgStep( _sSlot.ui8EgRateL, _ui32Counter >> _sSlot.ui8EgShift ) ? 4 : 0; }
			}
		}

		/**
		 * Gets the decay step for the current envelope counter.
		 *
		 * \param _sSlot The operator.
		 * \param _ui32Counter The envelope counter.
		 * \return Returns the amount by which the attenuation increases.
		 */
		static inline uint8_t							DecayStep( const LSN_SLOT &_sSlot, uint32_t _ui32Counter ) {
			switch ( _sSlot.ui8EgRateH ) {
				case 0 : { return 0; }
				case 13 : { return EgStep( _sSlot.ui8EgRateL, ((_ui32Counter & 0xC) >> 1) | (_ui32Counter & 1) ); }
				case 14 : { return uint8_t( EgStep( _sSlot.ui8EgRateL, (_ui32Counter & 0xC) >> 1 ) + 1 ); }
				case 15 : { return 2; }
				default : { return EgStep( _sSlot.ui8EgRateL, _ui32Counter >> _sSlot.ui8EgShift ); }
			}
		}

		/**
		 * Starts the attack (or skips straight to the decay if the attack rate is 15).
		 *
		 * \param _sSlot The operator.
		 */
		static void										StartEnvelope( LSN_SLOT &_sSlot ) {
			if ( std::min( 15, _sSlot.ppPatch->ui8Ar + (_sSlot.ui8Rks >> 2) ) == 15 ) {
				_sSlot.ui8EgState = LSN_EG_DECAY;
				_sSlot.ui8EgOut = 0;
			}
			else {
				_sSlot.ui8EgState = LSN_EG_ATTACK;
			}
			_sSlot.ui8UpdateRequests |= LSN_U_EG;
		}

		/**
		 * Advances an operator's envelope.
		 *
		 * \param _sSlot The operator.
		 * \param _psBuddy The other operator of the channel.
		 * \param _ui32Counter The envelope counter.
		 * \param _bTest True if the test register forces full volume.
		 */
		static void										CalcEnvelope( LSN_SLOT &_sSlot, LSN_SLOT * _psBuddy, uint32_t _ui32Counter, bool _bTest ) {
			if ( !_bTest && (_sSlot.ui8EgState == LSN_EG_SUSTAIN || _sSlot.ui8EgState == LSN_EG_RELEASE) &&
				(_sSlot.ui8EgOut >= LSN_EG_MUTE || _sSlot.ui8EgRateH == 0) ) {
				return;
			}
			const uint32_t ui32Counter = _ui32Counter & 0xFFFF;
			const uint32_t ui32Mask = (1U << _sSlot.ui8EgShift) - 1;
			if ( _sSlot.ui8EgState == LSN_EG_ATTACK ) {
				if ( 0 < _sSlot.ui8EgOut && 0 < _sSlot.ui8EgRateH && (ui32Counter & ui32Mask & ~3U) == 0 ) {
					const uint8_t ui8S = AttackStep( _sSlot, ui32Counter );
					if ( 0 < ui8S ) {
						_sSlot.ui8EgOut = uint8_t( std::max( 0, int( _sSlot.ui8EgOut ) - (_sSlot.ui8EgOut >> ui8S) - 1 ) );
					}
				}
			}
			else if ( _sSlot.ui8EgState == LSN_EG_DECAY ) {
				if ( (_sSlot.ui8EgOut >> 3) != _sSlot.ppPatch->ui8Sl ) {
					if ( _sSlot.ui8EgRateH > 0 && (ui32Counter & ui32Mask) == 0 ) {
						_sSlot.ui8EgOut = uint8_t( std::min<int>( LSN_EG_MUTE, _sSlot.ui8EgOut + DecayStep( _sSlot, ui32Counter ) ) );
					}
				}
			}
			else {
				if ( _sSlot.ui8EgRateH > 0 && (ui32Counter & ui32Mask) == 0 ) {
					_sSlot.ui8EgOut = uint8_t( std::min<int>( LSN_EG_MUTE, _sSlot.ui8EgOut + DecayStep( _sSlot, ui32Counter ) ) );
				}
			}
			switch ( _sSlot.ui8EgState ) {
				case LSN_EG_DAMP : {
					if ( _sSlot.ui8EgOut >= LSN_EG_MAX && (ui32Counter & ui32Mask) == 0 ) {
						StartEnvelope( _sSlot );
						if ( _sSlot.ui8Type & 1 ) {
							_sSlot.ui32PgPhase = 0;
							if ( _psBuddy ) {
								_psBuddy->ui32PgPhase = 0;
							}
						}
					}
					break;
				}
				case LSN_EG_ATTACK : {
					if ( _sSlot.ui8EgOut == 0 ) {
						_sSlot.ui8EgState = LSN_EG_DECAY;
						_sSlot.ui8UpdateRequests |= LSN_U_EG;
					}
					break;
				}
				case LSN_EG_DECAY : {
					if ( (_sSlot.ui8EgOut >> 3) == _sSlot.ppPatch->ui8Sl ) {
						_sSlot.ui8EgState = LSN_EG_SUSTAIN;
						_sSlot.ui8UpdateRequests |= LSN_U_EG;
					}
					break;
				}
				default : {}
			}
			if ( _bTest ) {
				_sSlot.ui8EgOut = 0;
			}
		}

		/**
		 * Advances an operator's phase.
		 *
		 * \param _sSlot The operator.
		 * \param _ui32PmPhase The vibrato LFO phase.
		 * \param _bReset True if the test register resets the phase.
		 */
		static inline void								CalcPhase( LSN_SLOT &_sSlot, uint32_t _ui32PmPhase, bool _bReset ) {
			static const int8_t i8Pm[8][8] = {
				{ 0, 0, 0, 0, 0, 0, 0, 0 },
				{ 0, 0, 1, 0, 0, 0, -1, 0 },
				{ 0, 1, 2, 1, 0, -1, -2, -1 },
				{ 0, 1, 3, 1, 0, -1, -3, -1 },
				{ 0, 2, 4, 2, 0, -2, -4, -2 },
				{ 0, 2, 5, 2, 0, -2, -5, -2 },
				{ 0, 3, 6, 3, 0, -3, -6, -3 },
				{ 0, 3, 7, 3, 0, -3, -7, -3 },
			};
			static const uint32_t ui32Ml[16] = { 1, 1 * 2, 2 * 2, 3 * 2, 4 * 2, 5 * 2, 6 * 2, 7 * 2, 8 * 2, 9 * 2, 10 * 2, 10 * 2, 12 * 2, 12 * 2, 15 * 2, 15 * 2 };
			const int32_t i32Pm = _sSlot.ppPatch->ui8Pm ? i8Pm[(_sSlot.ui16Fnum >> 6) & 7][(_ui32PmPhase >> 10) & 7] : 0;
			if ( _bReset ) {
				_sSlot.ui32PgPhase = 0;
			}
			_sSlot.ui32PgPhase += uint32_t( ((int32_t( _sSlot.ui16Fnum & 0x1FF ) * 2 + i32Pm) * int32_t( ui32Ml[_sSlot.ppPatch->ui8Ml] )) << _sSlot.ui8Blk ) >> 2;
			_sSlot.ui32PgPhase &= (1U << 19) - 1;
			_sSlot.ui32PgOut = _sSlot.ui32PgPhase >> 9;
		}

		/**
		 * Converts a log-domain value to linear output.
		 *
		 * \param _ui32Val The log-domain value (bit 15 = negative).
		 * \return Returns the output in the range -4095..4095.
		 */
		static inline int16_t							LookupExp( uint32_t _ui32Val ) {
			const int32_t i32T = ExpTable()[(_ui32Val & 0xFF) ^ 0xFF] + 1024;
			const uint32_t ui32Shift = (_ui32Val & 0x7F00) >> 8;
			const int32_t i32Res = (ui32Shift < 16) ? (i32T >> ui32Shift) : 0;
			return int16_t( ((_ui32Val & 0x8000) ? ~i32Res : i32Res) * 2 );
		}

		/**
		 * Applies an operator's envelope, total level, and tremolo to a waveform sample.
		 *
		 * \param _ui16Wave The log-sine waveform value.
		 * \param _sSlot The operator.
		 * \param _ui8Am The tremolo attenuation.
		 * \return Returns the linear output.
		 */
		static inline int16_t							ToLinear( uint16_t _ui16Wave, const LSN_SLOT &_sSlot, uint8_t _ui8Am ) {
			if ( _sSlot.ui8EgOut > LSN_EG_MAX ) { return 0; }
			const uint32_t ui32Att = uint32_t( std::min<int>( LSN_EG_MUTE, _sSlot.ui8EgOut + _sSlot.ui16Tll + _ui8Am ) ) << 4;
			return LookupExp( _ui16Wave + ui32Att );
		}

		/**
		 * Produces one sample: advances the LFOs, the envelopes, and the phases, then mixes the 6 channels.
		 */
		void											Update() {
			static const uint8_t ui8Am[210] = {
				0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3,
				4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 7,
				8, 8, 8, 8, 8, 8, 8, 8, 9, 9, 9, 9, 9, 9, 9, 9, 10, 10, 10, 10, 10, 10, 10, 10, 11, 11, 11, 11, 11, 11, 11, 11,
				12, 12, 12, 12, 12, 12, 12, 12, 13, 13, 13, 12, 12, 12, 12, 12, 12, 12, 12,
				11, 11, 11, 11, 11, 11, 11, 11, 10, 10, 10, 10, 10, 10, 10, 10, 9, 9, 9, 9, 9, 9, 9, 9, 8, 8, 8, 8, 8, 8, 8, 8,
				7, 7, 7, 7, 7, 7, 7, 7, 6, 6, 6, 6, 6, 6, 6, 6, 5, 5, 5, 5, 5, 5, 5, 5, 4, 4, 4, 4, 4, 4, 4, 4,
				3, 3, 3, 3, 3, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0,
			};
			if ( m_ui8Test & 2 ) {
				m_ui32PmPhase = 0;
				m_ui32AmPhase = 0;
			}
			else {
				m_ui32PmPhase += (m_ui8Test & 8) ? 1024 : 1;
				m_ui32AmPhase += (m_ui8Test & 8) ? 64 : 1;
			}
			m_ui8LfoAm = ui8Am[(m_ui32AmPhase >> 6) % sizeof( ui8Am )];

			++m_ui32EgCounter;
			for ( size_t I = 0; I < LSN_SLOTS; ++I ) {
				LSN_SLOT &sSlot = m_sSlots[I];
				if ( sSlot.ui8UpdateRequests ) {
					CommitSlotUpdate( sSlot );
				}
				CalcEnvelope( sSlot, &m_sSlots[I^1], m_ui32EgCounter, (m_ui8Test & 1) != 0 );
				CalcPhase( sSlot, m_ui32PmPhase, (m_ui8Test & 4) != 0 );
			}

			int32_t i32Out = 0;
			for ( size_t I = 0; I < LSN_CHANNELS; ++I ) {
				LSN_SLOT &sMod = Mod( I );
				const int32_t i32Fb = sMod.ppPatch->ui8Fb > 0 ? ((sMod.i16Output[1] + sMod.i16Output[0]) >> (9 - sMod.ppPatch->ui8Fb)) : 0;
				sMod.i16Output[1] = sMod.i16Output[0];
				sMod.i16Output[0] = ToLinear( sMod.pui16Wave[(sMod.ui32PgOut + uint32_t( i32Fb )) & 1023], sMod, sMod.ppPatch->ui8Am ? m_ui8LfoAm : 0 );

				LSN_SLOT &sCar = Car( I );
				const int32_t i32Fm = sMod.i16Output[0];
				sCar.i16Output[1] = sCar.i16Output[0];
				sCar.i16Output[0] = ToLinear( sCar.pui16Wave[(sCar.ui32PgOut + uint32_t( 2 * (i32Fm >> 1) )) & 1023], sCar, sCar.ppPatch->ui8Am ? m_ui8LfoAm : 0 );
				i32Out += (-sCar.i16Output[0]) >> 1;
			}
			m_i32Output = i32Out;
		}
	};

}	// namespace lsn
