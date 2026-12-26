/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Lets MHS X attach to BeesNES as a debugger.  On Windows, BeesNES exports the functions of the MHS X emulator interface
 *	(see MhsXEmulatorApi.h), which MHS X calls inside this process to view and edit the emulated memory, inspect the mappings of the
 *	busses, perform real bus accesses, and read and write the CPU's registers.
 *
 * The exports run on threads that MHS X creates, so they take the debug-access lock, which the emulation thread holds while it
 *	ticks and which is held while a ROM is loaded, closed, or reset.  Nothing that the exports touch changes while they hold it.
 *	The emulation thread never holds the lock while it sleeps (including while paused), and it lets waiting exports go first.
 */


#pragma once

#include "../LSNLSpiroNes.h"

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>


namespace lsn {

	class CBeesNes;

	/**
	 * Class CMhsXExports
	 * \brief Lets MHS X attach to BeesNES as a debugger.
	 *
	 * Description: Lets MHS X attach to BeesNES as a debugger.  On Windows, BeesNES exports the functions of the MHS X emulator
	 *	interface (see MhsXEmulatorApi.h), which MHS X calls inside this process to view and edit the emulated memory.
	 */
	class CMhsXExports {
	public :
		// == Enumerations.
		/** Limits. */
		enum LSN_LIMITS : uint32_t {
			LSN_MAX_YIELDS									= 2000,			/**< The most times LSN_DEBUG_LOCK yields to waiting exports before taking the lock anyway. */
		};


		// == Types.
		/** Holds the debug-access lock for the life of the object.  Used by everything that changes what the exports read. */
		struct LSN_DEBUG_LOCK {
			LSN_DEBUG_LOCK() {
				for ( uint32_t I = 0; I < LSN_MAX_YIELDS && Waiters().load( std::memory_order_relaxed ); ++I ) { std::this_thread::yield(); }
				Mutex().lock();
			}
			~LSN_DEBUG_LOCK() {
				Mutex().unlock();
			}


		private :
			LSN_DEBUG_LOCK( const LSN_DEBUG_LOCK & ) = delete;
			LSN_DEBUG_LOCK &							operator = ( const LSN_DEBUG_LOCK & ) = delete;
		};

		/** Tries to take the debug-access lock for a limited time.  Used by the exports, which must never wait forever. */
		struct LSN_DEBUG_TRY_LOCK {
			LSN_DEBUG_TRY_LOCK() {
				Waiters().fetch_add( 1, std::memory_order_relaxed );
				bLocked = Mutex().try_lock_for( std::chrono::milliseconds( 250 ) );
				Waiters().fetch_sub( 1, std::memory_order_relaxed );
			}
			~LSN_DEBUG_TRY_LOCK() {
				if ( bLocked ) { Mutex().unlock(); }
			}


			// == Members.
			bool										bLocked = false;				/**< True if the lock was taken. */


		private :
			LSN_DEBUG_TRY_LOCK( const LSN_DEBUG_TRY_LOCK & ) = delete;
			LSN_DEBUG_TRY_LOCK &						operator = ( const LSN_DEBUG_TRY_LOCK & ) = delete;
		};


		// == Functions.
		/**
		 * Gets the debug-access lock.
		 *
		 * \return Returns the debug-access lock.
		 */
		static inline std::recursive_timed_mutex &		Mutex() {
			static std::recursive_timed_mutex rtmMutex;
			return rtmMutex;
		}

		/**
		 * Gets the number of exports waiting for the debug-access lock.  The emulation thread yields after a tick while any are waiting.
		 *
		 * \return Returns the counter of waiting exports.
		 */
		static inline std::atomic<uint32_t> &			Waiters() {
			static std::atomic<uint32_t> aui32Waiters { 0 };
			return aui32Waiters;
		}

#ifdef LSN_WINDOWS
		/**
		 * Sets the emulator whose memory the exports access.  Call with nullptr before the emulator is destroyed.
		 *
		 * \param _pbnEmulator The emulator, or nullptr.
		 */
		static void										SetEmulator( CBeesNes * _pbnEmulator );
#endif	// #ifdef LSN_WINDOWS
	};

}	// namespace lsn
