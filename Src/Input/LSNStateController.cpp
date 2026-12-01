#include "LSNStateController.h"
#include "../Utilities/LSNUtilities.h"
#include "LSNControllerListener.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

namespace lsn {

	CStateController::CStateController() :
		m_abConnected( false ) {
		std::memset( m_ui8UniqueId, 0, sizeof( m_ui8UniqueId ) );
		std::memset( m_ui8ProductId, 0, sizeof( m_ui8ProductId ) );
		for ( auto & lThis : m_lRestAxes ) { lThis = 0; }
		ResetState();
	}

	bool CStateController::PollButton( uint8_t _ui8Idx ) const {
		return _ui8Idx < LSN_MAX_BUTTONS && m_abButtons[_ui8Idx].load( std::memory_order_relaxed );
	}

	long CStateController::PollAxis( uint8_t _ui8Idx ) const {
		return _ui8Idx < LSN_MAX_AXES ? m_alAxes[_ui8Idx].load( std::memory_order_relaxed ) : 0;
	}

	uint32_t CStateController::PollPov( uint8_t _ui8Idx ) const {
		return _ui8Idx < LSN_MAX_POVS ? m_aui32Povs[_ui8Idx].load( std::memory_order_relaxed ) : LSN_POV_CENTERED;
	}

	void CStateController::BeginThread( CControllerListener * _pclListener ) {
		StopThread();
		for ( size_t I = 0; I < LSN_MAX_AXES; ++I ) { m_lRestAxes[I] = m_alAxes[I].load( std::memory_order_relaxed ); }
		m_bStateCleared = false;
		CUsbControllerBase::BeginThread( _pclListener );
	}

	void CStateController::SetName( const std::string &_sUtf8 ) {
		try {
			std::u16string u16Name = CUtilities::Utf8ToUtf16( reinterpret_cast<const char8_t *>(_sUtf8.c_str()) );
			m_wsName = CUtilities::XStringToWString( u16Name.c_str(), u16Name.size() );
		}
		catch ( ... ) {}
	}

	void CStateController::SetIds( uint16_t _ui16Vendor, uint16_t _ui16Product, const std::string &_sLocation ) {
		std::memset( m_ui8ProductId, 0, sizeof( m_ui8ProductId ) );
		const uint32_t ui32VidPid = uint32_t( _ui16Vendor ) | (uint32_t( _ui16Product ) << 16);
		for ( size_t I = 0; I < 4; ++I ) { m_ui8ProductId[I] = uint8_t( ui32VidPid >> (I * 8) ); }
		static const uint8_t ui8Tail[] = { 0x00, 0x00, 'P', 'I', 'D', 'V', 'I', 'D' };
		std::memcpy( m_ui8ProductId + 8, ui8Tail, sizeof( ui8Tail ) );

		uint64_t ui64HashA = 0xCBF29CE484222325ULL, ui64HashB = 0x84222325CBF29CE4ULL;
		for ( unsigned char ucThis : _sLocation ) {
			ui64HashA = (ui64HashA ^ ucThis) * 0x00000100000001B3ULL;
			ui64HashB = (ui64HashB ^ ucThis) * 0x00000100000001B3ULL;
		}
		for ( size_t I = 0; I < 4; ++I ) { m_ui8UniqueId[I] = m_ui8ProductId[I]; }
		for ( size_t I = 0; I < 8; ++I ) { m_ui8UniqueId[4+I] = uint8_t( ui64HashA >> (I * 8) ); }
		for ( size_t I = 0; I < 4; ++I ) { m_ui8UniqueId[12+I] = uint8_t( ui64HashB >> (I * 8) ); }
	}

	bool CStateController::SameIds( uint16_t _ui16Vendor, uint16_t _ui16Product, const std::string &_sLocation ) const {
		CStateController scTmp;
		scTmp.SetIds( _ui16Vendor, _ui16Product, _sLocation );
		return std::memcmp( scTmp.m_ui8UniqueId, m_ui8UniqueId, sizeof( m_ui8UniqueId ) ) == 0;
	}

	void CStateController::ResetState() {
		for ( auto & abThis : m_abButtons ) { abThis.store( false, std::memory_order_relaxed ); }
		for ( auto & alThis : m_alAxes ) { alThis.store( 0, std::memory_order_relaxed ); }
		for ( auto & aui32This : m_aui32Povs ) { aui32This.store( LSN_POV_CENTERED, std::memory_order_relaxed ); }
	}

	long CStateController::ScaleAxis( long _lVal, long _lMin, long _lMax ) {
		if ( _lMax <= _lMin ) { return 0; }
		const double dNorm = (double( _lVal ) - double( _lMin )) / (double( _lMax ) - double( _lMin ));
		return std::clamp<long>( long( std::lround( dNorm * 2000.0 - 1000.0 ) ), -1000, 1000 );
	}

	uint32_t CStateController::HatToPov( long _lVal, long _lMin, long _lMax ) {
		if ( _lVal < _lMin || _lVal > _lMax ) { return LSN_POV_CENTERED; }
		const long lPositions = _lMax - _lMin + 1;
		if ( lPositions == 8 ) { return uint32_t( (_lVal - _lMin) * 4500 ); }
		if ( lPositions == 4 ) { return uint32_t( (_lVal - _lMin) * 9000 ); }
		return LSN_POV_CENTERED;
	}

	uint32_t CStateController::DirectionsToPov( bool _bUp, bool _bDown, bool _bLeft, bool _bRight ) {
		if ( _bUp && _bDown ) { _bUp = _bDown = false; }
		if ( _bLeft && _bRight ) { _bLeft = _bRight = false; }
		if ( _bUp ) {
			if ( _bRight ) { return 4500; }
			if ( _bLeft ) { return 31500; }
			return 0;
		}
		if ( _bDown ) {
			if ( _bRight ) { return 13500; }
			if ( _bLeft ) { return 22500; }
			return 18000;
		}
		if ( _bRight ) { return 9000; }
		if ( _bLeft ) { return 27000; }
		return LSN_POV_CENTERED;
	}

	bool CStateController::ThreadFunc( LSN_THREAD * _ptThread ) {
		if ( !Connected() ) { return true; }
		if ( !m_bStateCleared ) {
			if ( IsNeutral() ) { m_bStateCleared = true; }
			return true;
		}
		for ( size_t I = 0; I < LSN_MAX_BUTTONS; ++I ) {
			if ( m_abButtons[I].load( std::memory_order_relaxed ) ) {
				LSN_INPUT_EVENT ieEvent;
				ieEvent.stIdx = I;
				ieEvent.icType = LSN_IC_BUTTON;
				ieEvent.u.bButton = true;
				if ( _ptThread->m_pclListener ) { _ptThread->m_pclListener->OnInput( _ptThread->m_pucbThis, ieEvent ); }
				return false;
			}
		}
		for ( size_t I = 0; I < LSN_MAX_POVS; ++I ) {
			const uint32_t ui32Pov = m_aui32Povs[I].load( std::memory_order_relaxed );
			if ( ui32Pov != LSN_POV_CENTERED ) {
				LSN_INPUT_EVENT ieEvent;
				ieEvent.stIdx = I;
				ieEvent.icType = LSN_IC_POV;
				ieEvent.u.dwPov = ui32Pov;
				if ( _ptThread->m_pclListener ) { _ptThread->m_pclListener->OnInput( _ptThread->m_pucbThis, ieEvent ); }
				return false;
			}
		}
		for ( size_t I = 0; I < LSN_MAX_AXES; ++I ) {
			const long lAxis = m_alAxes[I].load( std::memory_order_relaxed );
			if ( (lAxis < -500 || lAxis > 500) && std::labs( lAxis - m_lRestAxes[I] ) > 500 ) {
				LSN_INPUT_EVENT ieEvent;
				ieEvent.stIdx = I;
				ieEvent.icType = LSN_IC_AXIS;
				ieEvent.u.lAxis = lAxis;
				if ( _ptThread->m_pclListener ) { _ptThread->m_pclListener->OnInput( _ptThread->m_pucbThis, ieEvent ); }
				return false;
			}
		}
		return true;
	}

	bool CStateController::IsNeutral() const {
		for ( size_t I = 0; I < LSN_MAX_BUTTONS; ++I ) {
			if ( m_abButtons[I].load( std::memory_order_relaxed ) ) { return false; }
		}
		for ( size_t I = 0; I < LSN_MAX_POVS; ++I ) {
			if ( m_aui32Povs[I].load( std::memory_order_relaxed ) != LSN_POV_CENTERED ) { return false; }
		}
		for ( size_t I = 0; I < LSN_MAX_AXES; ++I ) {
			const long lAxis = m_alAxes[I].load( std::memory_order_relaxed );
			if ( (lAxis < -500 || lAxis > 500) && std::labs( lAxis - m_lRestAxes[I] ) > 500 ) { return false; }
		}
		return true;
	}

}
