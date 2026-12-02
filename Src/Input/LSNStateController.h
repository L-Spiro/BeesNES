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

		/**
		 * Gets the number of buttons the controller has.
		 *
		 * \return Returns the number of buttons.
		 */
		virtual uint32_t										TotalButtons() const override { return m_ui32Buttons; }

		/**
		 * Polls the controller.  Its state is set by the platform code, so this only reports whether it is connected.
		 *
		 * \return Returns true if the controller is connected.
		 */
		virtual bool											Poll() override { return m_abConnected.load( std::memory_order_relaxed ); }

		/**
		 * Gets the state of a button.
		 *
		 * \param _ui8Idx The button index.
		 * \return Returns true if the button is pressed.
		 */
		virtual bool											PollButton( uint8_t _ui8Idx ) const override;

		/**
		 * Gets the position of an axis.
		 *
		 * \param _ui8Idx The axis index.
		 * \return Returns the position (-1000 to 1000).
		 */
		virtual long											PollAxis( uint8_t _ui8Idx ) const override;

		/**
		 * Gets the direction of a POV hat.
		 *
		 * \param _ui8Idx The POV index.
		 * \return Returns the direction in hundredths of a degree, or LSN_POV_CENTERED.
		 */
		virtual uint32_t										PollPov( uint8_t _ui8Idx ) const override;

		/**
		 * Starts listening for input:  the current axis positions are taken as their resting positions, and the controller must return to
		 *	neutral before an input is reported.
		 *
		 * \param _pclListener The listener that receives the first input.
		 */
		virtual void											BeginThread( CControllerListener * _pclListener = nullptr ) override;

		/**
		 * Gets the name of the controller.
		 *
		 * \return Returns the name.
		 */
		virtual const wchar_t *									InstanceName() const override { return m_wsName.c_str(); }

#ifdef _WIN32
		/**
		 * Gets the identifier of this controller (its vendor, product, and location).
		 *
		 * \return Returns the identifier.
		 */
		virtual const GUID *									UniqueId() const override { return reinterpret_cast<const GUID *>(m_ui8UniqueId); }

		/**
		 * Gets the identifier of the model of the controller (its vendor and product).
		 *
		 * \return Returns the identifier.
		 */
		virtual const GUID *									ProductId() const override { return reinterpret_cast<const GUID *>(m_ui8ProductId); }
#else
		/**
		 * Gets the identifier of this controller (its vendor, product, and location).
		 *
		 * \return Returns the identifier.
		 */
		virtual const uint8_t *									UniqueId() const override { return m_ui8UniqueId; }

		/**
		 * Gets the identifier of the model of the controller (its vendor and product).
		 *
		 * \return Returns the identifier.
		 */
		virtual const uint8_t *									ProductId() const override { return m_ui8ProductId; }
#endif

		/**
		 * Sets the name of the controller.
		 *
		 * \param _sUtf8 The UTF-8 name.
		 */
		void													SetName( const std::string &_sUtf8 );

		/**
		 * Sets the identifiers of the controller from its vendor, product, and location.
		 *
		 * \param _ui16Vendor The USB vendor ID.
		 * \param _ui16Product The USB product ID.
		 * \param _sLocation A string that identifies where the controller is connected.
		 */
		void													SetIds( uint16_t _ui16Vendor, uint16_t _ui16Product, const std::string &_sLocation );

		/**
		 * Determines whether the controller has the identifiers that a vendor, product, and location would give it.
		 *
		 * \param _ui16Vendor The USB vendor ID.
		 * \param _ui16Product The USB product ID.
		 * \param _sLocation A string that identifies where the controller is connected.
		 * \return Returns true if the identifiers match.
		 */
		bool													SameIds( uint16_t _ui16Vendor, uint16_t _ui16Product, const std::string &_sLocation ) const;

		/**
		 * Sets the number of buttons the controller has.
		 *
		 * \param _ui32Total The number of buttons.
		 */
		inline void												SetTotalButtons( uint32_t _ui32Total ) { m_ui32Buttons = _ui32Total; }

		/**
		 * Sets the state of a button.
		 *
		 * \param _sIdx The button index.
		 * \param _bDown True if the button is pressed.
		 */
		inline void												SetButton( size_t _sIdx, bool _bDown ) {
			if ( _sIdx < LSN_MAX_BUTTONS ) { m_abButtons[_sIdx].store( _bDown, std::memory_order_relaxed ); }
		}

		/**
		 * Sets the position of an axis.
		 *
		 * \param _sIdx The axis index.
		 * \param _lVal The position (-1000 to 1000).
		 */
		inline void												SetAxis( size_t _sIdx, long _lVal ) {
			if ( _sIdx < LSN_MAX_AXES ) { m_alAxes[_sIdx].store( std::clamp<long>( _lVal, -1000, 1000 ), std::memory_order_relaxed ); }
		}

		/**
		 * Sets the direction of a POV hat.
		 *
		 * \param _sIdx The POV index.
		 * \param _ui32Val The direction in hundredths of a degree, or LSN_POV_CENTERED.
		 */
		inline void												SetPov( size_t _sIdx, uint32_t _ui32Val ) {
			if ( _sIdx < LSN_MAX_POVS ) { m_aui32Povs[_sIdx].store( _ui32Val, std::memory_order_relaxed ); }
		}

		/**
		 * Sets whether the controller is connected.
		 *
		 * \param _bConnected True if the controller is connected.
		 */
		inline void												SetConnected( bool _bConnected ) { m_abConnected.store( _bConnected ); }

		/**
		 * Determines whether the controller is connected.
		 *
		 * \return Returns true if the controller is connected.
		 */
		inline bool												Connected() const { return m_abConnected.load(); }

		/**
		 * Releases every button, centers every axis, and centers every POV hat.
		 */
		void													ResetState();

		/**
		 * Scales a raw axis value to the range -1000 to 1000.
		 *
		 * \param _lVal The raw value.
		 * \param _lMin The lowest raw value.
		 * \param _lMax The highest raw value.
		 * \return Returns the scaled value, or 0 if the range is empty.
		 */
		static long												ScaleAxis( long _lVal, long _lMin, long _lMax );

		/**
		 * Converts the raw value of a 4- or 8-position hat switch to a POV direction.
		 *
		 * \param _lVal The raw value.
		 * \param _lMin The lowest raw value (up).
		 * \param _lMax The highest raw value.
		 * \return Returns the direction in hundredths of a degree, or LSN_POV_CENTERED if the value is out of range.
		 */
		static uint32_t											HatToPov( long _lVal, long _lMin, long _lMax );

		/**
		 * Converts the states of four direction buttons to a POV direction.  Opposite directions cancel.
		 *
		 * \param _bUp True if up is pressed.
		 * \param _bDown True if down is pressed.
		 * \param _bLeft True if left is pressed.
		 * \param _bRight True if right is pressed.
		 * \return Returns the direction in hundredths of a degree, or LSN_POV_CENTERED.
		 */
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

		/**
		 * Checks for input while listening:  once the controller has been neutral, reports the first pressed button, POV, or moved axis to
		 *	the listener.
		 *
		 * \param _ptThread The thread data.
		 * \return Returns false once an input has been reported (to stop the thread), otherwise true.
		 */
		virtual bool											ThreadFunc( LSN_THREAD * _ptThread ) override;

		/**
		 * Determines whether no button is pressed, every POV is centered, and every axis is near its resting position.
		 *
		 * \return Returns true if the controller is neutral.
		 */
		bool													IsNeutral() const;
	};

}
