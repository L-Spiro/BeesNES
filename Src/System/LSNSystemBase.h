/**
 * Copyright L. Spiro 2022
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: System base class.  Provides the interface for all regional systems.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "../Audio/LSNAudioOptions.h"
#include "../Bus/LSNBus.h"
#include "../Display/LSNDisplayClient.h"
#include "../Input/LSNInputPoller.h"
#include "../Mappers/LSNAllMappers.h"
#include "../Palette/LSNPalette.h"
#include "../Ppu/LSNPpuBase.h"
#include "../Time/LSNClock.h"
#include "../Wav/LSNWavFile.h"


namespace lsn {

	class CCpu6502;

	class CApuBase;

	/**
	 * Class CSystemBase
	 * \brief System base class.
	 *
	 * Description: System base class.  Provides the interface for all regional systems.
	 */
	class CSystemBase {
	public :
		CSystemBase() :
			m_ui64TickCount( 0 ),
			m_ui64AccumTime( 0 ),
			m_ui64LastRealTime( 0 ),
			m_ui64MasterCounter( 0 ),
			m_ui64CurMasterCounter( 0 ),
			m_bPaused( false ) {
		}
		virtual ~CSystemBase() {
		}


		// == Types.
		/** A function called after the CPU bus is remapped.  Receives the parameter given to SetBusMappedCallback() and the CPU bus. */
		typedef void (*									PfBusMappedFunc)( void * _pvParm, CCpuBus * _pbBus );



		// == Types.
		/** Scoped pausing for system events such as resizing the main window. */
		struct LSN_TEMP_PAUSE {
			LSN_TEMP_PAUSE( CSystemBase &_sbSystem ) :
				sbSystem( _sbSystem ) {
				sbSystem.TemporaryPause();
			}
			~LSN_TEMP_PAUSE() {
				sbSystem.TemporaryUnpause();
			}


		private :
			// == Members.
			CSystemBase &								sbSystem;
		};


		// == Functions.
		/**
		 * Resets all of the counters etc. to prepare for running a new emulation from the beginning.
		 * 
		 * \param _bAnalog If true, a soft reset is performed on the CPU, otherwise the CPU is reset to a known state.
		 */
		virtual void									ResetState( bool /*_bAnalog*/ ) = 0;

		/**
		 * Performs an update of the system state.  This means getting the amount of time that has passed since this was last called,
		 *	determining how many cycles need to be run for each hardware component, and running all of them.
		 */
		virtual void									Tick() = 0;

		/**
		 * Loads a ROM image.
		 *
		 * \param _rRom The ROM data to load, previously populated by a call to LoadRom().
		 * \return Returns true if the image was loaded, false otherwise.
		 */
		virtual bool									LoadRom( LSN_ROM &/*_rRom*/ ) = 0;

		/**
		 * Closes the ROM image.
		 * 
		 * \return Returns true if no ROM was opened or if everything went as-expected.  False indicates both a ROM being loaded and some kind of failure during its closing process.  Typically it means the ROM will not have been able
		 *	to save some data to a file that it needed, such as its battery-backed RAM.
		 **/
		virtual bool									CloseRom() = 0;

		/**
		 * Pauses the current ROM.
		 **/
		virtual void									PauseRom() = 0;

		/**
		 * Unpauses the current ROM.
		 **/
		virtual void									UnpauseRom() = 0;

		/**
		 * Toggles the current ROM's pause state.
		 **/
		virtual void									TogglePauseRom() = 0;

		/**
		 * A temporary pause for some kind of system action (such as resizing the main window). Increments m_i32PauseCount.
		 **/
		virtual void									TemporaryPause() { ++m_i32PauseCount; }

		/**
		 * Unpauses after a call to TemporaryPause(). Decrements m_i32PauseCount.
		 **/
		virtual void									TemporaryUnpause() { --m_i32PauseCount; }

		/**
		 * Determines whether emulation is paused, either by the user or temporarily.
		 *
		 * \return Returns true if Tick() would not advance the emulation.
		 */
		inline bool										IsPaused() const { return m_bPaused || m_i32PauseCount; }

		/**
		 * Does what Tick() does while paused, without sleeping: keeps the real-time clock current so that resuming does not try to
		 *	catch up on the time spent paused.  Lets the emulation thread sleep while paused without holding the debug-access lock.
		 */
		virtual void									PausedTick() {}

		/**
		 * Determines whether the ROM is paused or not.
		 * 
		 * \return Returns true if the ROM is paused.
		 **/
		virtual bool									RomIsPaused() const = 0;

		/**
		 * Reset the ROM.
		 **/
		virtual void									ResetRom() = 0;

		/**
		 * Reset the ROM.
		 **/
		virtual void									PowerCycle() = 0;

		/**
		 * Sets the phase at which the PPU powers up relative to the CPU, and when the CPU starts its reset sequence.  Takes effect at the next
		 *	power-on.
		 *
		 * \param _poaAlignment The alignment.
		 */
		virtual void									SetPowerOnAlignment( LSN_POWER_ON_ALIGNMENT /*_poaAlignment*/ ) {}

		/**
		 * Sets the input poller.
		 *
		 * \param _pipPoller The input poller pointer.
		 */
		virtual void									SetInputPoller( CInputPoller * /*_pipPoller*/ ) {}

		/**
		 * Gets the accumulated real time.
		 *
		 * \return Returns the accumulated real time.
		 */
		inline uint64_t									GetAccumulatedRealTime() const { return m_ui64AccumTime; }

		/**
		 * Gets the total number of ticks.
		 *
		 * \return Returns the total number of ticks.
		 */
		inline uint64_t									GetTickCount() const { return m_ui64TickCount; }

		/**
		 * Gets the master counter.
		 *
		 * \return Returns the master counter.
		 */
		inline uint64_t									GetMasterCounter() const { return m_ui64MasterCounter; }

		/**
		 * Gets the current master counter.  During a Tick(), the components are marched toward GetMasterCounter().  The Tick() doesn't end until all of the components have ticked up to GetMasterCounter().
		 *	But during the Tick(), GetCurMasterCounter() provides the time of the last-updated component.  Typically only components access this, and it tells the component the actual time of its update.
		 * 
		 * \return If accessed by the currently updating component, the update time of that component is returned.  If accessed by the outside, the returned value represents the last time any component was updated.
		 **/
		inline uint64_t									GetCurMasterCounter() const { return m_ui64CurMasterCounter; }

		/**
		 * Gets the current counter for the CPU.
		 * 
		 * \return Returns the CPU's current counter.
		 **/
		virtual uint64_t								GetCpuCounter() const { return 0; }

		/**
		 * Gets the current counter for the APU.
		 * 
		 * \return Returns the APU's current counter.
		 **/
		virtual uint64_t								GetApuCounter() const { return 0; }

		/**
		 * Gets the current counter for the PPU.
		 * 
		 * \return Returns the PPU's current counter.
		 **/
		virtual uint64_t								GetPpuCounter() const { return 0; }

		/**
		 * Gets the clock resolution.
		 *
		 * \return Returns the clock resolution.
		 */
		inline uint64_t									GetClockResolution() const { return m_cClock.GetResolution(); }

		/**
		 * Gets the clock.
		 *
		 * \return Returns the clock.
		 */
		inline const CClock &							GetClock() const { return m_cClock; }

		/**
		 * Determnines is a ROM is loaded or not.
		 *
		 * \return Returns true if a ROM is loaded.
		 */
		bool											IsRomLoaded() const {
			return !!m_rRom.vPrgRom.size();
		}

		/**
		 * Gets the master Hz.
		 *
		 * \return Returns the master Hz.
		 */
		virtual uint64_t								GetMasterHz() const { return 0; }

		/**
		 * Gets the master divider.
		 *
		 * \return Returns the master divider.
		 */
		virtual uint64_t								GetMasterDiv() const { return 0; }

		/**
		 * Gets the CPU divider.
		 *
		 * \return Returns the CPU divider.
		 */
		virtual uint64_t								GetCpuDiv() const { return 0; }

		/**
		 * Gets the PPU divider.
		 *
		 * \return Returns the PPU divider.
		 */
		virtual uint64_t								GetPpuDiv() const { return 0; }

		/**
		 * Gets the APU divider.
		 *
		 * \return Returns the APU divider.
		 */
		virtual uint64_t								GetApuDiv() const { return 0; }

		/**
		 * Gets the APU Hz.
		 * 
		 * \return Returns the APU Hz.
		 **/
		virtual double									GetApuHz() const { return 0.0; }

		/**
		 * Gets the PPU frame count
		 *
		 * \return Returns the PPU frame count.
		 */
		virtual uint64_t								GetPpuFrameCount() const { return 0; }

		/**
		 * Gets the number of vertical blanks that have started since power-on.  A row of an input-playback file starts with each.
		 *
		 * \return Returns the number of vertical blanks that have started since power-on.
		 */
		virtual uint64_t								GetVBlankCount() const { return 0; }

		/**
		 * Makes the current Tick() return after the component that is running, so that the caller can act between ticks.  The time not
		 *	run is run by the next Tick().
		 */
		virtual void									EndTickEarly() {}

		/**
		 * Gets the current PPU cycle.
		 * 
		 * \return Returns the current PPU cycle.
		 **/
		virtual inline uint64_t							GetPpuCycle() const { return 0; }

		/**
		 * Gets the PPU as a display client.
		 *
		 * \return Returns the PPU as a CDisplayClient *.
		 */
		virtual CDisplayClient *						GetDisplayClient() { return nullptr; }

		/**
		 * Gets the PPU as a CPpuBase (for the dots it outputs).
		 *
		 * \return Returns the PPU as a CPpuBase *.
		 */
		virtual const CPpuBase *						GetPpuBase() const { return nullptr; }

		/**
		 * Gets a pointer to the palette.
		 *
		 * \return Returns a pointer to the palette.
		 */
		virtual LSN_PALETTE *							Palette() { return nullptr; }

		/**
		 * Gets a pointer to loaded ROM or nullptr if no ROM is loaded.
		 *
		 * \return Returns a pointer to the palette.
		 */
		virtual const LSN_ROM *							GetRom() const { return IsRomLoaded() ? &m_rRom : nullptr; }

		/**
		 * Sets the audio options.
		 * 
		 * \param _aoOptions The options to set.
		 **/
		virtual void									SetAudioOptions( const LSN_AUDIO_OPTIONS &/*_aoOptions*/ ) {}

		/**
		 * Sets whether the application is in the background (the speakers then get the background volume).
		 * 
		 * \param _bInBg True if the application is in the background.
		 **/
		virtual void									SetInBackground( bool /*_bInBg*/ ) {}

		/**
		 * Gets the $4010 register value.
		 * 
		 * \return Returns the $4010 register value.
		 **/
		virtual uint8_t									Get4010() const { return 0; }

		/**
		 * Gets the $4012 register value.
		 * 
		 * \return Returns the $4012 register value.
		 **/
		virtual uint8_t									Get4012() const { return 0; }

		/**
		 * Gets the $4013 register value.
		 * 
		 * \return Returns the $4013 register value.
		 **/
		virtual uint8_t									Get4013() const { return 0; }

		/**
		 * Gets the DMC DMA address.
		 * 
		 * \return Returns the DMC DMA address.
		 **/
		virtual uint16_t								DmcDmaAddress() const { return 0; }

		/**
		 * Determines whether a pending DMC DMA may halt the CPU.
		 *
		 * \return Returns true if the DMC allows its DMA to halt the CPU.
		 **/
		virtual bool									DmcDmaAllowed() const { return true; }

		/**
		 * Hands the DMC DMA value off to the APU.
		 * 
		 * \param _ui8Value The value to hand off to the APU.
		 **/
		virtual void									ReceiveDmcSample( uint8_t /*_ui8Value*/ ) {}

		/**
		 * Sets the raw stream-to-file pointer.
		 * 
		 * \param _pfStream The stream-to-file pointer to set.
		 **/
		virtual void									SetRawStream( CWavFile * /*_pfStream*/ ) {}

		/**
		 * Sets the output-capture stream-to-file pointer.
		 * 
		 * \param _pfStream The stream-to-file pointer to set.
		 **/
		virtual void									SetOutStream( CWavFile * /*_pfStream*/ ) {}

		/**
		 * Sets as inactive (another system is being played).
		 **/
		virtual void									SetAsInactive() {}

		/**
		 * Gets the APU.
		 *
		 * \return Returns a pointer to the APU or nullptr if the system has none.
		 */
		virtual CApuBase *								GetApu() { return nullptr; }

		/**
		 * Sets the parameters needed for metadata streaming via our APU.
		 * 
		 * \param _pvParm Holds the returned pointer to our APU as a void *.
		 * \param _pfAddMetaFunc Holds a pointer to the APU's add function.
		 * \param _pfAddMetaFuncRaw Holds a pointer to the APU's add function for the raw stream.
		 * \param _pfMetaThreadFunc Holds a pointer to the APU's thread function for either metadata stream.
		 **/
		virtual void									SetMetaDataStreamParms( void * &/*_pvParm*/, CWavFile::PfAddMetaDataFunc &/*_pfAddMetaFunc*/, CWavFile::PfAddMetaDataFunc &/*_pfAddMetaFuncRaw*/,
			CWavFile::PfMetaDataThreadFunc &/*_pfMetaThreadFunc*/ ) {}

		/**
		 * Loads a ROM into the given LSN_ROM object.
		 *
		 * \param _vRom The in-memory ROM fille.
		 * \param _rRom The LSN_ROM target object.
		 * \param _s16Path The ROM file path.
		 * \return Returns true if the ROM was loaded.
		 */
		static bool										LoadRom( const std::vector<uint8_t> &_vRom, LSN_ROM &_rRom, const std::u16string &_s16Path );

		/**
		 * Sets the function called each time the CPU bus is remapped (on a power-on/hard reset, including when a ROM is loaded), after the
		 *	mapper has applied its map.  Things that insert trampolines into the bus (such as cheats) use it to insert them again, since
		 *	remapping replaces every read/write function.  It is called on the thread that performs the reset.
		 *
		 * \param _pfFunc The function to call or nullptr.
		 * \param _pvParm The parameter to pass to _pfFunc.
		 */
		inline void										SetBusMappedCallback( PfBusMappedFunc _pfFunc, void * _pvParm ) {
			m_pfBusMapped = _pfFunc;
			m_pvBusMappedParm = _pvParm;
		}

		/**
		 * Gets the CPU bus.  It is shared by all systems.
		 *
		 * \return Returns a pointer to the CPU bus.
		 */
		static inline CCpuBus *							CpuBus() { return &m_bBus; }

		/**
		 * Gets the PPU bus of the system.
		 *
		 * \return Returns a pointer to the PPU bus, or nullptr if the system has none.
		 */
		virtual CPpuBus *								PpuBus() { return nullptr; }

		/**
		 * Gets the primary OAM of the system's PPU.
		 *
		 * \return Returns a pointer to the bytes of the primary OAM, or nullptr if the system has none.
		 */
		virtual uint8_t *								Oam() { return nullptr; }

		/**
		 * Gets the size of the primary OAM of the system's PPU.
		 *
		 * \return Returns the size of the primary OAM in bytes, or 0 if the system has none.
		 */
		virtual size_t									OamSize() const { return 0; }

		/**
		 * Gets the mapper of the loaded cartridge.
		 *
		 * \return Returns the mapper, or nullptr if no cartridge is loaded.
		 */
		inline CMapperBase *							Mapper() { return m_pmbMapper.get(); }

		/**
		 * Gets the system's 6502-family CPU.
		 *
		 * \return Returns the CPU, or nullptr if the system has none.
		 */
		virtual CCpu6502 *								Cpu6502() { return nullptr; }

		/**
		 * Gets the display name of the system's CPU.
		 *
		 * \return Returns a static UTF-8 string, or nullptr if unknown.
		 */
		virtual const char *							CpuName() const { return nullptr; }


	protected :
		// == Members.
		CClock											m_cClock;							/**< The master clock. */
		uint64_t										m_ui64TickCount;					/**< The number of times the emulator has ticked. */
		uint64_t										m_ui64AccumTime;					/**< The master accumulated real time. */
		uint64_t										m_ui64LastRealTime;					/**< The last real time value read from the clock. */
		uint64_t										m_ui64MasterCounter;				/**< Keeps track of how many master virtual cycles have accumulated. */
		uint64_t										m_ui64CurMasterCounter;				/**< The time of the last component's update, or the time of the current component being updated if accessed by the CPU, PPU, or APU. */
		LSN_ROM											m_rRom;								/**< The current cartridge. */
		std::unique_ptr<CMapperBase>					m_pmbMapper;						/**< The mapper. */
		volatile std::atomic<int32_t>					m_i32PauseCount = 0;				/**< The pause count.  For the game to run, m_bPaused must be false and this must be 0. */
		volatile bool									m_bPaused = false;					/**< Pause flag. */
		PfBusMappedFunc									m_pfBusMapped = nullptr;			/**< Called after the CPU bus is remapped (see SetBusMappedCallback()). */
		void *											m_pvBusMappedParm = nullptr;		/**< The parameter passed to m_pfBusMapped. */


		static CCpuBus									m_bBus;								/**< The bus. */


		// == Functions.
		/**
		 * Loads a ROM image in .NES format.
		 *
		 * \param _vRom The ROM image to load.
		 * \return Returns true if the image was loaded, false otherwise.
		 */
		static bool										LoadNes( const std::vector<uint8_t> &_vRom, LSN_ROM &_rRom );

		/**
		 * Repeats the contents of a non-empty ROM buffer until it is at least a given size, as the unconnected address lines of a smaller chip
		 *	would.  This keeps mappers from reading past the end of PRG/CHR ROM images smaller than one bank.
		 *
		 * \param _vRom The ROM buffer to extend.
		 * \param _sMinSize The minimum size.
		 */
		static void										MirrorToMinimum( std::vector<uint8_t> &_vRom, size_t _sMinSize );
	};

}	// namespace lsn
