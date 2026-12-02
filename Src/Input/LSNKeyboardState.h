#pragma once

#include "../LSNLSpiroNes.h"

#include <atomic>

namespace lsn {

	class CKeyboardState {
	public :
		/**
		 * Converts a native key code to a key value (the native code + 1, so that 0 means no key).
		 *
		 * \param _ui32Native The native key code.
		 * \return Returns the key value, or 0 if the code is out of range.
		 */
		static inline uint16_t								FromNative( uint32_t _ui32Native ) { return _ui32Native + 1 < LSN_KEYS ? uint16_t( _ui32Native + 1 ) : 0; }

		/**
		 * Converts a key value to a native key code.
		 *
		 * \param _ui16Key The key value.
		 * \return Returns the native key code.
		 */
		static inline uint32_t								ToNative( uint16_t _ui16Key ) { return _ui16Key ? uint32_t( _ui16Key - 1 ) : 0; }

		/**
		 * Sets the state of a key.
		 *
		 * \param _ui16Key The key value.
		 * \param _bDown True if the key is pressed.
		 */
		static inline void									SetKey( uint16_t _ui16Key, bool _bDown ) {
			if ( _ui16Key && _ui16Key < LSN_KEYS ) { m_abKeys[_ui16Key].store( _bDown, std::memory_order_relaxed ); }
		}

		/**
		 * Determines whether a key is pressed.
		 *
		 * \param _ui16Key The key value.
		 * \return Returns true if the key is pressed.
		 */
		static inline bool									KeyDown( uint16_t _ui16Key ) {
			return _ui16Key && _ui16Key < LSN_KEYS && m_abKeys[_ui16Key].load( std::memory_order_relaxed );
		}

		/**
		 * Releases every key.
		 */
		static inline void									Clear() {
			for ( auto & abThis : m_abKeys ) { abThis.store( false, std::memory_order_relaxed ); }
		}

		static constexpr size_t								LSN_KEYS = 1024;

	protected :
		static inline std::atomic<bool>						m_abKeys[LSN_KEYS];
	};

}
