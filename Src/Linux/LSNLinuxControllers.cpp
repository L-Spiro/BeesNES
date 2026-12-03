#ifdef __linux__

#include "../Input/LSNControllerManager.h"

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstring>
#include <map>
#include <thread>

namespace lsn {

	namespace {

		/**
		 * Tests a bit in an evdev bit array.
		 *
		 * \param _pulBits The bit array.
		 * \param _sBit The bit to test.
		 * \return Returns true if the bit is set.
		 */
		inline bool											TestBit( const unsigned long * _pulBits, size_t _sBit ) {
			constexpr size_t sBitsPer = sizeof( unsigned long ) * 8;
			return (_pulBits[_sBit/sBitsPer] >> (_sBit % sBitsPer)) & 1UL;
		}

		constexpr size_t									LSN_LONGS( size_t _sBits ) { return (_sBits + sizeof( unsigned long ) * 8 - 1) / (sizeof( unsigned long ) * 8); }

		/**
		 * Determines whether an evdev key code is a joystick or gamepad button.
		 *
		 * \param _sCode The key code.
		 * \return Returns true if the code is a joystick or gamepad button.
		 */
		inline bool											IsJoystickButton( size_t _sCode ) {
			return (_sCode >= BTN_JOYSTICK && _sCode < BTN_DIGI) || (_sCode >= BTN_TRIGGER_HAPPY && _sCode < BTN_TRIGGER_HAPPY + 40);
		}

	}

	/**
	 * Struct CControllerManager
	 * \brief The Linux (evdev) implementation of the controller manager.
	 *
	 * Description: The Linux (evdev) implementation of the controller manager.
	 */
	struct CControllerManager::LSN_IMPL {
		/**
		 * Struct LSN_DEVICE
		 * \brief A connected evdev device.
		 *
		 * Description: A connected evdev device.
		 */
		struct LSN_DEVICE {
			int												iFd = -1;					/**< The file descriptor of the device. */
			CStateController *								pscController = nullptr;	/**< The controller that receives the device's input. */
			std::map<uint16_t, size_t>						mButtons;					/**< The indices of the buttons, by evdev key code. */
			/**
			 * Struct LSN_ABS
			 * \brief The range and value of an absolute axis.
			 *
			 * Description: The range and value of an absolute axis.
			 */
			struct LSN_ABS {
				int32_t										i32Min = 0;					/**< The minimum value. */
				int32_t										i32Max = 0;					/**< The maximum value. */
				int32_t										i32Value = 0;				/**< The current value. */
			};
			LSN_ABS											aAbs[ABS_CNT];				/**< The absolute axes, by evdev axis code. */
			bool											bDpad[4] = {};				/**< The states of the D-pad (up, right, down, left). */
			bool											bHasDpadButtons = false;	/**< Whether the device reports its D-pad as buttons (rather than as a hat). */
		};

		CControllerManager *								pcmManager = nullptr;		/**< The controller manager. */
		std::thread											tThread;					/**< The thread that reads the devices. */
		std::atomic<bool>									abStop{ false };			/**< Set to stop the thread. */
		int													iWake[2] = { -1, -1 };		/**< The pipe that wakes the thread (read end, write end). */
		std::map<std::string, LSN_DEVICE>					mDevices;					/**< The connected devices, by device path. */

		/**
		 * The body of the controller thread:  rescans /dev/input every second and reads the devices until told to stop.
		 */
		void												Run() {
			auto aLastScan = std::chrono::steady_clock::now() - std::chrono::seconds( 10 );
			while ( !abStop ) {
				const auto aNow = std::chrono::steady_clock::now();
				if ( aNow - aLastScan >= std::chrono::seconds( 1 ) ) {
					Scan();
					aLastScan = aNow;
				}
				std::vector<pollfd> vFds;
				std::vector<std::string> vPaths;
				pollfd pfdWake = {};
				pfdWake.fd = iWake[0];
				pfdWake.events = POLLIN;
				vFds.push_back( pfdWake );
				vPaths.push_back( std::string() );
				for ( auto & aThis : mDevices ) {
					pollfd pfdThis = {};
					pfdThis.fd = aThis.second.iFd;
					pfdThis.events = POLLIN;
					vFds.push_back( pfdThis );
					vPaths.push_back( aThis.first );
				}
				int iRet = ::poll( vFds.data(), nfds_t( vFds.size() ), 250 );
				if ( iRet <= 0 ) { continue; }
				if ( vFds[0].revents & POLLIN ) {
					char cBuffer[16];
					while ( ::read( iWake[0], cBuffer, sizeof( cBuffer ) ) > 0 ) {}
				}
				for ( size_t I = 1; I < vFds.size(); ++I ) {
					if ( !vFds[I].revents ) { continue; }
					auto aDev = mDevices.find( vPaths[I] );
					if ( aDev == mDevices.end() ) { continue; }
					if ( (vFds[I].revents & (POLLERR | POLLHUP | POLLNVAL)) || !ReadDevice( aDev->second ) ) {
						Close( aDev->second );
						mDevices.erase( aDev );
					}
				}
			}
			for ( auto & aThis : mDevices ) { Close( aThis.second ); }
			mDevices.clear();
		}

		/**
		 * Opens the /dev/input event devices that are not open yet.
		 */
		void												Scan() {
			DIR * pdDir = ::opendir( "/dev/input" );
			if ( !pdDir ) { return; }
			while ( dirent * pdeEntry = ::readdir( pdDir ) ) {
				if ( std::strncmp( pdeEntry->d_name, "event", 5 ) != 0 ) { continue; }
				std::string sPath = std::string( "/dev/input/" ) + pdeEntry->d_name;
				if ( mDevices.find( sPath ) != mDevices.end() ) { continue; }
				Open( sPath );
			}
			::closedir( pdDir );
		}

		/**
		 * Opens an event device and, if it is a joystick or gamepad, connects it as a controller.
		 *
		 * \param _sPath The path of the device.
		 */
		void												Open( const std::string &_sPath ) {
			int iFd = ::open( _sPath.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC );
			if ( iFd < 0 ) { return; }
			unsigned long ulEv[LSN_LONGS( EV_CNT )] = {};
			unsigned long ulKeys[LSN_LONGS( KEY_CNT )] = {};
			unsigned long ulAbs[LSN_LONGS( ABS_CNT )] = {};
			if ( ::ioctl( iFd, EVIOCGBIT( 0, sizeof( ulEv ) ), ulEv ) < 0 ) {
				::close( iFd );
				return;
			}
			if ( TestBit( ulEv, EV_KEY ) ) { ::ioctl( iFd, EVIOCGBIT( EV_KEY, sizeof( ulKeys ) ), ulKeys ); }
			if ( TestBit( ulEv, EV_ABS ) ) { ::ioctl( iFd, EVIOCGBIT( EV_ABS, sizeof( ulAbs ) ), ulAbs ); }

			LSN_DEVICE dDevice;
			size_t sButtons = 0;
			for ( size_t I = BTN_JOYSTICK; I < KEY_CNT; ++I ) {
				if ( IsJoystickButton( I ) && TestBit( ulKeys, I ) ) {
					dDevice.mButtons[uint16_t( I )] = sButtons++;
				}
			}
			if ( !sButtons ) {
				::close( iFd );
				return;
			}
			for ( size_t I = BTN_DPAD_UP; I <= BTN_DPAD_RIGHT; ++I ) {
				if ( TestBit( ulKeys, I ) ) { dDevice.bHasDpadButtons = true; }
			}
			for ( size_t I = 0; I < ABS_CNT; ++I ) {
				if ( !TestBit( ulAbs, I ) ) { continue; }
				input_absinfo aiInfo = {};
				if ( ::ioctl( iFd, EVIOCGABS( I ), &aiInfo ) == 0 ) {
					dDevice.aAbs[I].i32Min = aiInfo.minimum;
					dDevice.aAbs[I].i32Max = aiInfo.maximum;
					dDevice.aAbs[I].i32Value = aiInfo.value;
				}
			}

			char szName[256] = {};
			char szPhys[256] = {};
			char szUniq[256] = {};
			::ioctl( iFd, EVIOCGNAME( sizeof( szName ) - 1 ), szName );
			::ioctl( iFd, EVIOCGPHYS( sizeof( szPhys ) - 1 ), szPhys );
			::ioctl( iFd, EVIOCGUNIQ( sizeof( szUniq ) - 1 ), szUniq );
			input_id iiId = {};
			::ioctl( iFd, EVIOCGID, &iiId );
			std::string sLocation = std::string( szPhys ) + "|" + szUniq;
			if ( !szPhys[0] && !szUniq[0] ) { sLocation = _sPath; }

			dDevice.iFd = iFd;
			dDevice.pscController = pcmManager->Connect( iiId.vendor, iiId.product, sLocation, szName[0] ? std::string( szName ) : _sPath );
			if ( !dDevice.pscController ) {
				::close( iFd );
				return;
			}
			dDevice.pscController->SetTotalButtons( uint32_t( sButtons ) );
			unsigned long ulKeyState[LSN_LONGS( KEY_CNT )] = {};
			if ( ::ioctl( iFd, EVIOCGKEY( sizeof( ulKeyState ) ), ulKeyState ) >= 0 ) {
				for ( auto & aThis : dDevice.mButtons ) {
					dDevice.pscController->SetButton( aThis.second, TestBit( ulKeyState, aThis.first ) );
				}
			}
			for ( size_t I = 0; I < ABS_CNT; ++I ) {
				if ( TestBit( ulAbs, I ) ) { ApplyAbs( dDevice, uint16_t( I ) ); }
			}
			try {
				mDevices[_sPath] = dDevice;
			}
			catch ( ... ) {
				pcmManager->Disconnect( dDevice.pscController );
				::close( iFd );
			}
		}

		/**
		 * Closes a device and disconnects its controller.
		 *
		 * \param _dDevice The device.
		 */
		void												Close( LSN_DEVICE &_dDevice ) {
			if ( _dDevice.iFd >= 0 ) { ::close( _dDevice.iFd ); }
			_dDevice.iFd = -1;
			pcmManager->Disconnect( _dDevice.pscController );
			_dDevice.pscController = nullptr;
		}

		/**
		 * Reads the pending events of a device and updates its controller.
		 *
		 * \param _dDevice The device.
		 * \return Returns false if the device has gone.
		 */
		bool												ReadDevice( LSN_DEVICE &_dDevice ) {
			input_event ieEvents[64];
			while ( true ) {
				ssize_t sRead = ::read( _dDevice.iFd, ieEvents, sizeof( ieEvents ) );
				if ( sRead < 0 ) { return errno == EAGAIN || errno == EINTR; }
				if ( sRead == 0 ) { return false; }
				const size_t sTotal = size_t( sRead ) / sizeof( input_event );
				for ( size_t I = 0; I < sTotal; ++I ) {
					const input_event & ieThis = ieEvents[I];
					switch ( ieThis.type ) {
						case EV_KEY : {
							auto aButton = _dDevice.mButtons.find( ieThis.code );
							if ( aButton != _dDevice.mButtons.end() ) { _dDevice.pscController->SetButton( aButton->second, ieThis.value != 0 ); }
							if ( ieThis.code >= BTN_DPAD_UP && ieThis.code <= BTN_DPAD_RIGHT ) {
								_dDevice.bDpad[ieThis.code-BTN_DPAD_UP] = ieThis.value != 0;
								_dDevice.pscController->SetPov( 0, CStateController::DirectionsToPov( _dDevice.bDpad[0], _dDevice.bDpad[1], _dDevice.bDpad[2], _dDevice.bDpad[3] ) );
							}
							break;
						}
						case EV_ABS : {
							if ( ieThis.code < ABS_CNT ) {
								_dDevice.aAbs[ieThis.code].i32Value = ieThis.value;
								ApplyAbs( _dDevice, ieThis.code );
							}
							break;
						}
						default : {}
					}
				}
			}
		}

		/**
		 * Applies the value of an absolute axis to the controller of a device (as an axis or a POV hat).
		 *
		 * \param _dDevice The device.
		 * \param _ui16Code The axis code.
		 */
		void												ApplyAbs( LSN_DEVICE &_dDevice, uint16_t _ui16Code ) {
			const auto & aAbs = _dDevice.aAbs[_ui16Code];
			if ( _ui16Code <= ABS_RUDDER ) {
				_dDevice.pscController->SetAxis( _ui16Code, CStateController::ScaleAxis( aAbs.i32Value, aAbs.i32Min, aAbs.i32Max ) );
			}
			else if ( _ui16Code >= ABS_HAT0X && _ui16Code <= ABS_HAT3Y ) {
				const size_t sHat = (_ui16Code - ABS_HAT0X) / 2;
				const auto & aX = _dDevice.aAbs[ABS_HAT0X+sHat*2];
				const auto & aY = _dDevice.aAbs[ABS_HAT0X+sHat*2+1];
				if ( sHat == 0 && _dDevice.bHasDpadButtons ) { return; }
				_dDevice.pscController->SetPov( sHat, CStateController::DirectionsToPov( aY.i32Value < 0, aY.i32Value > 0, aX.i32Value < 0, aX.i32Value > 0 ) );
			}
		}
	};

	CControllerManager::CControllerManager() :
		m_aui64Generation( 0 ) {
	}
	CControllerManager::~CControllerManager() {
		Stop();
	}

	/**
	 * Starts watching for controllers on a background thread.
	 *
	 * \return Returns true if the thread is running.
	 */
	bool CControllerManager::Start() {
		if ( m_piImpl ) { return true; }
		try {
			m_piImpl = std::make_unique<LSN_IMPL>();
		}
		catch ( ... ) { return false; }
		m_piImpl->pcmManager = this;
		if ( ::pipe2( m_piImpl->iWake, O_NONBLOCK | O_CLOEXEC ) != 0 ) {
			m_piImpl.reset();
			return false;
		}
		m_piImpl->Scan();
		try {
			m_piImpl->tThread = std::thread( [this]() { m_piImpl->Run(); } );
		}
		catch ( ... ) {
			::close( m_piImpl->iWake[0] );
			::close( m_piImpl->iWake[1] );
			m_piImpl.reset();
			return false;
		}
		return true;
	}

	/**
	 * Stops the controller thread and disconnects every controller.
	 */
	void CControllerManager::Stop() {
		if ( !m_piImpl ) { return; }
		StopListening();
		m_piImpl->abStop = true;
		char cWake = 1;
		[[maybe_unused]] ssize_t sRet = ::write( m_piImpl->iWake[1], &cWake, 1 );
		if ( m_piImpl->tThread.joinable() ) { m_piImpl->tThread.join(); }
		::close( m_piImpl->iWake[0] );
		::close( m_piImpl->iWake[1] );
		m_piImpl.reset();
	}

}

#endif
