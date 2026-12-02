#pragma once

#include "../LSNLSpiroNes.h"
#include "LSNStateController.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace lsn {

	class CControllerManager {
	public :
		CControllerManager();
		~CControllerManager();

		/**
		 * Starts watching for controllers.
		 *
		 * \return Returns true if watching started (or was already running).
		 */
		bool													Start();

		/**
		 * Stops watching for controllers and disconnects every controller.
		 */
		void													Stop();

		/**
		 * Gets the connected controllers.
		 *
		 * \return Returns the connected controllers.
		 */
		std::vector<CUsbControllerBase *>						Controllers() {
			std::lock_guard<std::mutex> lgLock( m_mMutex );
			std::vector<CUsbControllerBase *> vRet;
			try {
				for ( auto & upThis : m_vControllers ) {
					if ( upThis->Connected() ) { vRet.push_back( upThis.get() ); }
				}
			}
			catch ( ... ) {}
			return vRet;
		}

		/**
		 * Gets every controller seen so far, with whether it is connected.
		 *
		 * \return Returns the names and connection states of the controllers.
		 */
		std::vector<std::pair<std::wstring, bool>>				Devices() {
			std::lock_guard<std::mutex> lgLock( m_mMutex );
			std::vector<std::pair<std::wstring, bool>> vRet;
			try {
				for ( auto & upThis : m_vControllers ) { vRet.emplace_back( upThis->InstanceName(), upThis->Connected() ); }
			}
			catch ( ... ) {}
			return vRet;
		}

		/**
		 * Gets a number that changes whenever a controller is connected or disconnected.
		 *
		 * \return Returns the generation.
		 */
		inline uint64_t											Generation() const { return m_aui64Generation.load(); }

		/**
		 * Stops every controller from listening for input.
		 */
		void													StopListening() {
			std::vector<CStateController *> vAll;
			{
				std::lock_guard<std::mutex> lgLock( m_mMutex );
				try {
					for ( auto & upThis : m_vControllers ) { vAll.push_back( upThis.get() ); }
				}
				catch ( ... ) {}
			}
			for ( auto pscThis : vAll ) { pscThis->StopThread(); }
		}

	protected :
		struct LSN_IMPL;

		std::mutex												m_mMutex;
		std::vector<std::unique_ptr<CStateController>>			m_vControllers;
		std::atomic<uint64_t>									m_aui64Generation;
		std::unique_ptr<LSN_IMPL>								m_piImpl;

		/**
		 * Connects a controller, reusing the disconnected controller with the same identifiers if there is one.
		 *
		 * \param _ui16Vendor The USB vendor ID.
		 * \param _ui16Product The USB product ID.
		 * \param _sLocation A string that identifies where the controller is connected.
		 * \param _sName The UTF-8 name of the controller.
		 * \return Returns the controller, or nullptr on failure.
		 */
		CStateController *										Connect( uint16_t _ui16Vendor, uint16_t _ui16Product, const std::string &_sLocation, const std::string &_sName ) {
			CStateController * pscRet = nullptr;
			{
				std::lock_guard<std::mutex> lgLock( m_mMutex );
				try {
					for ( auto & upThis : m_vControllers ) {
						if ( !upThis->Connected() && upThis->SameIds( _ui16Vendor, _ui16Product, _sLocation ) ) {
							pscRet = upThis.get();
							break;
						}
					}
					if ( !pscRet ) {
						m_vControllers.push_back( std::make_unique<CStateController>() );
						pscRet = m_vControllers.back().get();
						pscRet->SetIds( _ui16Vendor, _ui16Product, _sLocation );
					}
				}
				catch ( ... ) { return nullptr; }
				pscRet->SetName( _sName );
				pscRet->ResetState();
				pscRet->SetConnected( true );
			}
			++m_aui64Generation;
			return pscRet;
		}

		/**
		 * Marks a controller as disconnected and resets its state.
		 *
		 * \param _pscController The controller, or nullptr.
		 */
		void													Disconnect( CStateController * _pscController ) {
			if ( !_pscController ) { return; }
			_pscController->SetConnected( false );
			_pscController->ResetState();
			++m_aui64Generation;
		}
	};

}
