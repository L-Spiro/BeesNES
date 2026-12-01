#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNUsbControllerBase.h"

#include <algorithm>
#include <atomic>
#include <string>

namespace lsn {

	class CStateController : public CUsbControllerBase {
	public :
		CStateController();

		virtual uint32_t										TotalButtons() const override { return m_ui32Buttons; }

		virtual bool											Poll() override { return m_abConnected.load( std::memory_order_relaxed ); }

		virtual bool											PollButton( uint8_t _ui8Idx ) const override;

		virtual long											PollAxis( uint8_t _ui8Idx ) const override;

		virtual uint32_t										PollPov( uint8_t _ui8Idx ) const override;

		virtual void											BeginThread( CControllerListener * _pclListener = nullptr ) override;

		virtual const wchar_t *									InstanceName() const override { return m_wsName.c_str(); }

#ifdef _WIN32
		virtual const GUID *									UniqueId() const override { return reinterpret_cast<const GUID *>(m_ui8UniqueId); }

		virtual const GUID *									ProductId() const override { return reinterpret_cast<const GUID *>(m_ui8ProductId); }
#else
		virtual const uint8_t *									UniqueId() const override { return m_ui8UniqueId; }

		virtual const uint8_t *									ProductId() const override { return m_ui8ProductId; }
#endif

		void													SetName( const std::string &_sUtf8 );

		void													SetIds( uint16_t _ui16Vendor, uint16_t _ui16Product, const std::string &_sLocation );

		bool													SameIds( uint16_t _ui16Vendor, uint16_t _ui16Product, const std::string &_sLocation ) const;

		inline void												SetTotalButtons( uint32_t _ui32Total ) { m_ui32Buttons = _ui32Total; }

		inline void												SetButton( size_t _sIdx, bool _bDown ) {
			if ( _sIdx < LSN_MAX_BUTTONS ) { m_abButtons[_sIdx].store( _bDown, std::memory_order_relaxed ); }
		}

		inline void												SetAxis( size_t _sIdx, long _lVal ) {
			if ( _sIdx < LSN_MAX_AXES ) { m_alAxes[_sIdx].store( std::clamp<long>( _lVal, -1000, 1000 ), std::memory_order_relaxed ); }
		}

		inline void												SetPov( size_t _sIdx, uint32_t _ui32Val ) {
			if ( _sIdx < LSN_MAX_POVS ) { m_aui32Povs[_sIdx].store( _ui32Val, std::memory_order_relaxed ); }
		}

		inline void												SetConnected( bool _bConnected ) { m_abConnected.store( _bConnected ); }

		inline bool												Connected() const { return m_abConnected.load(); }

		void													ResetState();

		static long												ScaleAxis( long _lVal, long _lMin, long _lMax );

		static uint32_t											HatToPov( long _lVal, long _lMin, long _lMax );

		static uint32_t											DirectionsToPov( bool _bUp, bool _bDown, bool _bLeft, bool _bRight );

		static constexpr size_t									LSN_MAX_BUTTONS = 128;
		static constexpr size_t									LSN_MAX_AXES = 8;
		static constexpr size_t									LSN_MAX_POVS = 4;
		static constexpr uint32_t								LSN_POV_CENTERED = 0xFFFFFFFF;

	protected :
		std::atomic<bool>										m_abButtons[LSN_MAX_BUTTONS];
		std::atomic<long>										m_alAxes[LSN_MAX_AXES];
		std::atomic<uint32_t>									m_aui32Povs[LSN_MAX_POVS];
		long													m_lRestAxes[LSN_MAX_AXES];
		std::atomic<bool>										m_abConnected;
		uint8_t													m_ui8UniqueId[16];
		uint8_t													m_ui8ProductId[16];
		std::wstring											m_wsName;
		uint32_t												m_ui32Buttons = 0;
		bool													m_bStateCleared = false;

		virtual bool											ThreadFunc( LSN_THREAD * _ptThread ) override;

		bool													IsNeutral() const;
	};

}
