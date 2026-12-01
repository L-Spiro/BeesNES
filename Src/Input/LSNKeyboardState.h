#pragma once

#include "../LSNLSpiroNes.h"

#include <atomic>

namespace lsn {

	class CKeyboardState {
	public :
		static inline uint16_t								FromNative( uint32_t _ui32Native ) { return _ui32Native + 1 < LSN_KEYS ? uint16_t( _ui32Native + 1 ) : 0; }

		static inline uint32_t								ToNative( uint16_t _ui16Key ) { return _ui16Key ? uint32_t( _ui16Key - 1 ) : 0; }

		static inline void									SetKey( uint16_t _ui16Key, bool _bDown ) {
			if ( _ui16Key && _ui16Key < LSN_KEYS ) { m_abKeys[_ui16Key].store( _bDown, std::memory_order_relaxed ); }
		}

		static inline bool									KeyDown( uint16_t _ui16Key ) {
			return _ui16Key && _ui16Key < LSN_KEYS && m_abKeys[_ui16Key].load( std::memory_order_relaxed );
		}

		static inline void									Clear() {
			for ( auto & abThis : m_abKeys ) { abThis.store( false, std::memory_order_relaxed ); }
		}

		static constexpr size_t								LSN_KEYS = 1024;

	protected :
		static inline std::atomic<bool>						m_abKeys[LSN_KEYS];
	};

}
