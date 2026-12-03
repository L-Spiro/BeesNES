#ifdef __APPLE__

#include "../Input/LSNControllerManager.h"

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDLib.h>

#include <map>

namespace lsn {

	namespace {

		constexpr uint32_t									LSN_PAGE_GENERIC_DESKTOP = 0x01;
		constexpr uint32_t									LSN_PAGE_BUTTON = 0x09;
		constexpr uint32_t									LSN_USAGE_JOYSTICK = 0x04;
		constexpr uint32_t									LSN_USAGE_GAME_PAD = 0x05;
		constexpr uint32_t									LSN_USAGE_MULTI_AXIS = 0x08;
		constexpr uint32_t									LSN_USAGE_X = 0x30;
		constexpr uint32_t									LSN_USAGE_WHEEL = 0x38;
		constexpr uint32_t									LSN_USAGE_HAT = 0x39;
		constexpr uint32_t									LSN_USAGE_DPAD_UP = 0x90;
		constexpr uint32_t									LSN_USAGE_DPAD_LEFT = 0x93;

	}

	/**
	 * Struct CControllerManager
	 * \brief The macOS (IOKit HID) implementation of the controller manager.
	 *
	 * Description: The macOS (IOKit HID) implementation of the controller manager.
	 */
	struct CControllerManager::LSN_IMPL {
		/** The kinds of HID elements. */
		enum LSN_KIND : uint8_t {
			LSN_K_BUTTON,	/**< A button. */
			LSN_K_AXIS,		/**< An axis. */
			LSN_K_HAT,		/**< A hat switch. */
			LSN_K_DPAD,		/**< A D-pad button. */
		};

		/**
		 * Struct LSN_ELEMENT
		 * \brief A HID element of a device.
		 *
		 * Description: A HID element of a device.
		 */
		struct LSN_ELEMENT {
			LSN_KIND										kKind = LSN_K_BUTTON;	/**< The kind of element. */
			size_t											sIdx = 0;				/**< The index of the button or axis. */
			long											lMin = 0;				/**< The minimum value of the element. */
			long											lMax = 0;				/**< The maximum value of the element. */
		};

		/**
		 * Struct LSN_DEVICE
		 * \brief A connected HID device.
		 *
		 * Description: A connected HID device.
		 */
		struct LSN_DEVICE {
			CStateController *								pscController = nullptr;	/**< The controller that receives the device's input. */
			std::map<IOHIDElementRef, LSN_ELEMENT>			mElements;					/**< The elements of the device. */
			bool											bDpad[4] = {};				/**< The states of the D-pad buttons (up, right, down, left). */
		};

		CControllerManager *								pcmManager = nullptr;		/**< The controller manager. */
		IOHIDManagerRef										hmrManager = nullptr;		/**< The HID manager. */
		std::map<IOHIDDeviceRef, LSN_DEVICE>				mDevices;					/**< The connected devices. */

		/**
		 * Creates an IOHIDManager matching dictionary for a usage.
		 *
		 * \param _ui32Page The usage page.
		 * \param _ui32Usage The usage.
		 * \return Returns the dictionary (owned by the caller), or nullptr.
		 */
		static CFMutableDictionaryRef						Matching( uint32_t _ui32Page, uint32_t _ui32Usage ) {
			CFMutableDictionaryRef mdRet = ::CFDictionaryCreateMutable( kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks );
			if ( !mdRet ) { return nullptr; }
			int32_t i32Page = int32_t( _ui32Page ), i32Usage = int32_t( _ui32Usage );
			CFNumberRef nPage = ::CFNumberCreate( kCFAllocatorDefault, kCFNumberSInt32Type, &i32Page );
			CFNumberRef nUsage = ::CFNumberCreate( kCFAllocatorDefault, kCFNumberSInt32Type, &i32Usage );
			if ( nPage ) {
				::CFDictionarySetValue( mdRet, CFSTR( kIOHIDDeviceUsagePageKey ), nPage );
				::CFRelease( nPage );
			}
			if ( nUsage ) {
				::CFDictionarySetValue( mdRet, CFSTR( kIOHIDDeviceUsageKey ), nUsage );
				::CFRelease( nUsage );
			}
			return mdRet;
		}

		/**
		 * Gets an integer property of a HID device.
		 *
		 * \param _hdrDevice The device.
		 * \param _sKey The property key.
		 * \return Returns the value, or 0 if the property is missing or not a number.
		 */
		static long											IntProperty( IOHIDDeviceRef _hdrDevice, CFStringRef _sKey ) {
			CFTypeRef trRef = ::IOHIDDeviceGetProperty( _hdrDevice, _sKey );
			long lRet = 0;
			if ( trRef && ::CFGetTypeID( trRef ) == ::CFNumberGetTypeID() ) {
				::CFNumberGetValue( static_cast<CFNumberRef>(trRef), kCFNumberLongType, &lRet );
			}
			return lRet;
		}

		/**
		 * Gets a string property of a HID device.
		 *
		 * \param _hdrDevice The device.
		 * \param _sKey The property key.
		 * \return Returns the UTF-8 value, or an empty string if the property is missing or not a string.
		 */
		static std::string									StringProperty( IOHIDDeviceRef _hdrDevice, CFStringRef _sKey ) {
			CFTypeRef trRef = ::IOHIDDeviceGetProperty( _hdrDevice, _sKey );
			if ( !trRef || ::CFGetTypeID( trRef ) != ::CFStringGetTypeID() ) { return std::string(); }
			char szBuffer[512] = {};
			if ( !::CFStringGetCString( static_cast<CFStringRef>(trRef), szBuffer, sizeof( szBuffer ), kCFStringEncodingUTF8 ) ) { return std::string(); }
			return std::string( szBuffer );
		}

		/**
		 * Called by the HID manager when a device is connected.
		 *
		 * \param _pvContext The LSN_IMPL.
		 * \param _hdrDevice The device.
		 */
		static void											DeviceMatched( void * _pvContext, IOReturn, void *, IOHIDDeviceRef _hdrDevice ) {
			static_cast<LSN_IMPL *>(_pvContext)->Added( _hdrDevice );
		}

		/**
		 * Called by the HID manager when a device is disconnected.
		 *
		 * \param _pvContext The LSN_IMPL.
		 * \param _hdrDevice The device.
		 */
		static void											DeviceRemoved( void * _pvContext, IOReturn, void *, IOHIDDeviceRef _hdrDevice ) {
			static_cast<LSN_IMPL *>(_pvContext)->Removed( _hdrDevice );
		}

		/**
		 * Called by the HID manager when an element of a device changes.
		 *
		 * \param _pvContext The LSN_IMPL.
		 * \param _hvrValue The new value.
		 */
		static void											InputValue( void * _pvContext, IOReturn, void *, IOHIDValueRef _hvrValue ) {
			static_cast<LSN_IMPL *>(_pvContext)->Value( _hvrValue );
		}

		/**
		 * Connects a device as a controller and maps its buttons, axes, hats, and D-pad.
		 *
		 * \param _hdrDevice The device.
		 */
		void												Added( IOHIDDeviceRef _hdrDevice ) {
			if ( !_hdrDevice || mDevices.find( _hdrDevice ) != mDevices.end() ) { return; }
			LSN_DEVICE dDevice;
			uint32_t ui32Buttons = 0;
			size_t sHats = 0;
			CFArrayRef arElements = ::IOHIDDeviceCopyMatchingElements( _hdrDevice, nullptr, kIOHIDOptionsTypeNone );
			if ( arElements ) {
				const CFIndex iTotal = ::CFArrayGetCount( arElements );
				for ( CFIndex I = 0; I < iTotal; ++I ) {
					IOHIDElementRef herElement = static_cast<IOHIDElementRef>(const_cast<void *>(::CFArrayGetValueAtIndex( arElements, I )));
					if ( !herElement ) { continue; }
					const IOHIDElementType etType = ::IOHIDElementGetType( herElement );
					if ( etType != kIOHIDElementTypeInput_Misc && etType != kIOHIDElementTypeInput_Button && etType != kIOHIDElementTypeInput_Axis ) { continue; }
					const uint32_t ui32Page = ::IOHIDElementGetUsagePage( herElement );
					const uint32_t ui32Usage = ::IOHIDElementGetUsage( herElement );
					LSN_ELEMENT eElement;
					eElement.lMin = long( ::IOHIDElementGetLogicalMin( herElement ) );
					eElement.lMax = long( ::IOHIDElementGetLogicalMax( herElement ) );
					if ( ui32Page == LSN_PAGE_BUTTON ) {
						if ( ui32Usage < 1 || ui32Usage > CStateController::LSN_MAX_BUTTONS ) { continue; }
						eElement.kKind = LSN_K_BUTTON;
						eElement.sIdx = ui32Usage - 1;
						ui32Buttons = std::max( ui32Buttons, ui32Usage );
					}
					else if ( ui32Page == LSN_PAGE_GENERIC_DESKTOP ) {
						if ( ui32Usage >= LSN_USAGE_X && ui32Usage <= LSN_USAGE_WHEEL ) {
							eElement.kKind = LSN_K_AXIS;
							eElement.sIdx = std::min<size_t>( ui32Usage - LSN_USAGE_X, CStateController::LSN_MAX_AXES - 1 );
						}
						else if ( ui32Usage == LSN_USAGE_HAT ) {
							if ( sHats >= CStateController::LSN_MAX_POVS ) { continue; }
							eElement.kKind = LSN_K_HAT;
							eElement.sIdx = sHats++;
						}
						else if ( ui32Usage >= LSN_USAGE_DPAD_UP && ui32Usage <= LSN_USAGE_DPAD_LEFT ) {
							eElement.kKind = LSN_K_DPAD;
							eElement.sIdx = ui32Usage - LSN_USAGE_DPAD_UP;
						}
						else { continue; }
					}
					else { continue; }
					try {
						dDevice.mElements[herElement] = eElement;
					}
					catch ( ... ) {}
				}
				::CFRelease( arElements );
			}
			if ( dDevice.mElements.empty() ) { return; }

			const long lVendor = IntProperty( _hdrDevice, CFSTR( kIOHIDVendorIDKey ) );
			const long lProduct = IntProperty( _hdrDevice, CFSTR( kIOHIDProductIDKey ) );
			const long lLocation = IntProperty( _hdrDevice, CFSTR( kIOHIDLocationIDKey ) );
			std::string sName = StringProperty( _hdrDevice, CFSTR( kIOHIDProductKey ) );
			std::string sLocation = std::to_string( lLocation ) + "|" + StringProperty( _hdrDevice, CFSTR( kIOHIDSerialNumberKey ) );
			if ( sName.empty() ) { sName = "USB Controller"; }
			dDevice.pscController = pcmManager->Connect( uint16_t( lVendor ), uint16_t( lProduct ), sLocation, sName );
			if ( !dDevice.pscController ) { return; }
			dDevice.pscController->SetTotalButtons( ui32Buttons );
			try {
				auto & dAdded = mDevices[_hdrDevice];
				dAdded = dDevice;
				for ( auto & aThis : dAdded.mElements ) {
					IOHIDValueRef hvrValue = nullptr;
					if ( ::IOHIDDeviceGetValue( _hdrDevice, aThis.first, &hvrValue ) == kIOReturnSuccess && hvrValue ) {
						Apply( dAdded, aThis.second, long( ::IOHIDValueGetIntegerValue( hvrValue ) ) );
					}
				}
			}
			catch ( ... ) {
				pcmManager->Disconnect( dDevice.pscController );
			}
		}

		/**
		 * Disconnects the controller of a device.
		 *
		 * \param _hdrDevice The device.
		 */
		void												Removed( IOHIDDeviceRef _hdrDevice ) {
			auto aDev = mDevices.find( _hdrDevice );
			if ( aDev == mDevices.end() ) { return; }
			pcmManager->Disconnect( aDev->second.pscController );
			mDevices.erase( aDev );
		}

		/**
		 * Applies a changed value to the controller of its device.
		 *
		 * \param _hvrValue The value.
		 */
		void												Value( IOHIDValueRef _hvrValue ) {
			if ( !_hvrValue ) { return; }
			IOHIDElementRef herElement = ::IOHIDValueGetElement( _hvrValue );
			if ( !herElement ) { return; }
			auto aDev = mDevices.find( ::IOHIDElementGetDevice( herElement ) );
			if ( aDev == mDevices.end() ) { return; }
			auto aElement = aDev->second.mElements.find( herElement );
			if ( aElement == aDev->second.mElements.end() ) { return; }
			Apply( aDev->second, aElement->second, long( ::IOHIDValueGetIntegerValue( _hvrValue ) ) );
		}

		/**
		 * Applies the value of an element to the controller of a device.
		 *
		 * \param _dDevice The device.
		 * \param _eElement The element.
		 * \param _lVal The value.
		 */
		void												Apply( LSN_DEVICE &_dDevice, const LSN_ELEMENT &_eElement, long _lVal ) {
			switch ( _eElement.kKind ) {
				case LSN_K_BUTTON : {
					_dDevice.pscController->SetButton( _eElement.sIdx, _lVal != 0 );
					break;
				}
				case LSN_K_AXIS : {
					_dDevice.pscController->SetAxis( _eElement.sIdx, CStateController::ScaleAxis( _lVal, _eElement.lMin, _eElement.lMax ) );
					break;
				}
				case LSN_K_HAT : {
					_dDevice.pscController->SetPov( _eElement.sIdx, CStateController::HatToPov( _lVal, _eElement.lMin, _eElement.lMax ) );
					break;
				}
				case LSN_K_DPAD : {
					_dDevice.bDpad[_eElement.sIdx&3] = _lVal != 0;
					_dDevice.pscController->SetPov( 0, CStateController::DirectionsToPov( _dDevice.bDpad[0], _dDevice.bDpad[1], _dDevice.bDpad[3], _dDevice.bDpad[2] ) );
					break;
				}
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
	 * Starts watching for controllers with an IOHIDManager on the main run loop.
	 *
	 * \return Returns true if the manager was opened.
	 */
	bool CControllerManager::Start() {
		if ( m_piImpl ) { return true; }
		try {
			m_piImpl = std::make_unique<LSN_IMPL>();
		}
		catch ( ... ) { return false; }
		m_piImpl->pcmManager = this;
		m_piImpl->hmrManager = ::IOHIDManagerCreate( kCFAllocatorDefault, kIOHIDOptionsTypeNone );
		if ( !m_piImpl->hmrManager ) {
			m_piImpl.reset();
			return false;
		}
		CFMutableArrayRef marMatch = ::CFArrayCreateMutable( kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks );
		if ( marMatch ) {
			const uint32_t ui32Usages[] = { LSN_USAGE_JOYSTICK, LSN_USAGE_GAME_PAD, LSN_USAGE_MULTI_AXIS };
			for ( auto ui32Usage : ui32Usages ) {
				CFMutableDictionaryRef mdMatch = LSN_IMPL::Matching( LSN_PAGE_GENERIC_DESKTOP, ui32Usage );
				if ( mdMatch ) {
					::CFArrayAppendValue( marMatch, mdMatch );
					::CFRelease( mdMatch );
				}
			}
			::IOHIDManagerSetDeviceMatchingMultiple( m_piImpl->hmrManager, marMatch );
			::CFRelease( marMatch );
		}
		::IOHIDManagerRegisterDeviceMatchingCallback( m_piImpl->hmrManager, LSN_IMPL::DeviceMatched, m_piImpl.get() );
		::IOHIDManagerRegisterDeviceRemovalCallback( m_piImpl->hmrManager, LSN_IMPL::DeviceRemoved, m_piImpl.get() );
		::IOHIDManagerRegisterInputValueCallback( m_piImpl->hmrManager, LSN_IMPL::InputValue, m_piImpl.get() );
		::IOHIDManagerScheduleWithRunLoop( m_piImpl->hmrManager, ::CFRunLoopGetMain(), kCFRunLoopCommonModes );
		::IOHIDManagerOpen( m_piImpl->hmrManager, kIOHIDOptionsTypeNone );
		return true;
	}

	/**
	 * Stops watching for controllers and disconnects every controller.
	 */
	void CControllerManager::Stop() {
		if ( !m_piImpl ) { return; }
		StopListening();
		if ( m_piImpl->hmrManager ) {
			::IOHIDManagerRegisterInputValueCallback( m_piImpl->hmrManager, nullptr, nullptr );
			::IOHIDManagerUnscheduleFromRunLoop( m_piImpl->hmrManager, ::CFRunLoopGetMain(), kCFRunLoopCommonModes );
			::IOHIDManagerClose( m_piImpl->hmrManager, kIOHIDOptionsTypeNone );
			::CFRelease( m_piImpl->hmrManager );
			m_piImpl->hmrManager = nullptr;
		}
		for ( auto & aThis : m_piImpl->mDevices ) { Disconnect( aThis.second.pscController ); }
		m_piImpl->mDevices.clear();
		m_piImpl.reset();
	}

}

#endif
