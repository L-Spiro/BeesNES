#include "LSNStdController.h"
#ifndef LSN_WINDOWS
#include "../Input/LSNKeyboardState.h"
#endif


namespace lsn {

	// == Functions.
	/**
	 * Handles a read of $4016/$4017.
	 * 
	 * \return Returns the desired read value.
	 **/
	uint8_t CStdController::Read() {
		if ( m_bStrobe ) {
			Write( 0b00000001, m_bPoll );	// The held strobe keeps reloading the buttons.
			return (m_ui8Status & 0x80) != 0;
		}
		uint8_t ui8Ret = ((m_ui8Status & 0x80) != 0);	// Upper 3 bits will be forced to open bus.
		m_ui8Status = uint8_t( (m_ui8Status << 1) | 1 );	// Reads after the 8th return 1.
		return ui8Ret;
	}

	/**
	 * Handles the write to $4016.
	 * 
	 * \param _ui8Val The value being written.
	 * \param _bPoll If false, the inputs are not read and nothing reads as pressed.
	 **/
	void CStdController::Write( uint8_t _ui8Val, bool _bPoll ) {
		m_bStrobe = (_ui8Val & 0b00000001) != 0;
		m_bPoll = _bPoll;
		// Poll for all 8 buttons.
		if ( m_bStrobe ) {
			m_ui8Status = 0;
			m_bMicrophone = false;
			if ( m_bPlayback ) {
				m_ui8Status = m_ui8PlaybackButtons;
				if ( m_bFamicomController2 ) { m_ui8Status &= ~uint8_t( LSN_IB_START | LSN_IB_SELECT ); }
				return;
			}
			if ( !m_bPoll ) { return; }

			{
				// Get Left and Right controls together.
				uint8_t ui8Left = Poll( LSN_B_LEFT );
				uint8_t ui8Right = Poll( LSN_B_RIGHT );
				uint8_t ui8LeftSrc = ui8Left;
				uint8_t ui8RightSrc = ui8Right;
				if ( m_bDisallowInvalidDpad ) {
					// Only one or the other may be pressed.
					if ( !m_ui8PrevStatus[LSN_B_LEFT] && ui8Left ) {
						// Left is just now being pressed, so it overrides Right.
						ui8Right = 0;
					}
					else if ( !m_ui8PrevStatus[LSN_B_RIGHT] && ui8Right ) {
						// Right is just now being pressed, so it overrides Left.
						ui8Left = 0;
					}
					else if ( ui8Left && ui8Right ) {
						// Both must have been held at the same time.  Just cancel out the input.
						ui8Left = ui8Right = 0;
					}
				}
				m_ui8Status |= ui8Left * LSN_IB_LEFT;
				m_ui8Status |= ui8Right * LSN_IB_RIGHT;
				m_ui8PrevStatus[LSN_B_LEFT] = ui8LeftSrc;
				m_ui8PrevStatus[LSN_B_RIGHT] = ui8RightSrc;
			}
			{
				// Get Up and Down controls together.
				uint8_t ui8Up = Poll( LSN_B_UP );
				uint8_t ui8Down = Poll( LSN_B_DOWN );
				uint8_t ui8UpSrc = ui8Up;
				uint8_t ui8DownSrc = ui8Down;
				if ( m_bDisallowInvalidDpad ) {
					// Only one or the other may be pressed.
					if ( !m_ui8PrevStatus[LSN_B_UP] && ui8Up ) {
						// Up is just now being pressed, so it overrides Down.
						ui8Down = 0;
					}
					else if ( !m_ui8PrevStatus[LSN_B_DOWN] && ui8Down ) {
						// Down is just now being pressed, so it overrides Up.
						ui8Up = 0;
					}
					else if ( ui8Up && ui8Down ) {
						// Both must have been held at the same time.  Just cancel out the input.
						ui8Up = ui8Down = 0;
					}
				}
				m_ui8Status |= ui8Up * LSN_IB_UP;
				m_ui8Status |= ui8Down * LSN_IB_DOWN;
				m_ui8PrevStatus[LSN_B_UP] = ui8UpSrc;
				m_ui8PrevStatus[LSN_B_DOWN] = ui8DownSrc;
			}

			uint8_t ui8Tmp;
#define LSN_POLLME( BUTTON )		m_ui8Status |= (ui8Tmp = Poll( LSN_B_ ## BUTTON )) * LSN_IB_ ## BUTTON; m_ui8PrevStatus[LSN_B_ ## BUTTON] = ui8Tmp
			LSN_POLLME( A );
			LSN_POLLME( B );
			LSN_POLLME( START );
			LSN_POLLME( SELECT );
#undef LSN_POLLME
			if ( m_bFamicomController2 ) {
				// The second controller of a Famicom has a microphone in place of Select and Start, which read as 0.
				m_bMicrophone = (m_ui8Status & (LSN_IB_START | LSN_IB_SELECT)) != 0;
				m_ui8Status &= ~uint8_t( LSN_IB_START | LSN_IB_SELECT );
			}
		}
	}

	/**
	 * Called when the console is reset and at start-up.
	 **/
	void CStdController::Reset() {
		m_ui8Status = 0;
		m_bStrobe = false;
		m_bMicrophone = false;
		std::memset( m_ui8PrevStatus, 0, sizeof( m_ui8PrevStatus ) );

		for ( size_t B = 0; B < LSN_B_TOTAL; ++B ) {
			m_vNormalPollFuncs[B].clear();
			m_vTurboPollFuncs[B].clear();
			m_vMappings[B].clear();
			m_vTurboMappings[B].clear();
		}
	}

	/**
	 * Called when controllers are detached from the system.
	 **/
	void CStdController::ControllerDetached() {
		// For each button.
		for ( size_t B = 0; B < LSN_B_TOTAL; ++B ) {
			// For each assignment on that button.
			// Normal:
			for ( auto A = m_vMappings[B].size(); A--; ) {
				if ( m_vMappings[B][A].pucbController ) {
					m_vMappings[B].erase( m_vMappings[B].begin() + A );
					m_vNormalPollFuncs[B].erase( m_vNormalPollFuncs[B].begin() + A );
				}
			}
			// Turbo:
			for ( auto A = m_vTurboMappings[B].size(); A--; ) {
				if ( m_vTurboMappings[B][A].pucbController ) {
					m_vTurboMappings[B].erase( m_vTurboMappings[B].begin() + A );
					m_vTurboPollFuncs[B].erase( m_vTurboPollFuncs[B].begin() + A );
				}
			}
		}
	}

	/**
	 * Applies controller configurations to the perpheral.
	 * 
	 * \param _ieConfig The configuration to apply.  [LSN_IS_INPUT_SETS] configurations, [LSN_B_TOTAL] buttons.
	 * \param _ieTurboConfig The turbo configuration to apply.  [LSN_IS_INPUT_SETS] configurations, [LSN_B_TOTAL] buttons.
	 * \param _vUsbControllers The attached USB controllers/devices.
	 * \param _icarRecord An in/out record of what controllers have been accessed and how.
	 * \param _bStrictApply If true, USB controllers should only connect to the specific devices that were used to configur inputs.
	 * \return Returns true if all buttons were able to be applied.
	 **/
	bool CStdController::ApplyConfiguration( lsn::LSN_INPUT_EVENT _ieConfig[LSN_IS_INPUT_SETS][LSN_B_TOTAL], lsn::LSN_INPUT_EVENT _ieTurboConfig[LSN_IS_INPUT_SETS][LSN_B_TOTAL],
		const std::vector<CUsbControllerBase *> &_vUsbControllers,
		LSN_INPUT_CONFIGURATION_APPLICATION_RECORD &_icarRecord,
		bool _bStrictApply ) {
		try {
			// For each button.
			for ( size_t B = 0; B < LSN_B_TOTAL; ++B ) {
				if ( _bStrictApply ) {	// Pass 1.
					m_vNormalPollFuncs[B].clear();
					m_vTurboPollFuncs[B].clear();
					m_vMappings[B].clear();
					m_vTurboMappings[B].clear();
				}
				// For each alternative key.
				for ( size_t A = 0; A < LSN_IS_INPUT_SETS; ++A ) {
					// Normal buttons.
					switch ( _ieConfig[A][B].dtType ) {
						case LSN_INPUT_EVENT::LSN_DT_KEYBOARD : {
							if ( _bStrictApply ) {
								if ( _ieConfig[A][B].HasKey() ) {
									m_vNormalPollFuncs[B].push_back( KeyBoardPoll );
									LSN_RUNTIME_POLL rpPoll = { .ieEvent = _ieConfig[A][B] };
									m_vMappings[B].push_back( rpPoll );
								}
							}
							break;
						}
						case LSN_INPUT_EVENT::LSN_DT_USB_CONTROLLER : {
							auto * pucbController = GetPreferredController( _ieConfig[A][B], _vUsbControllers, _icarRecord, _bStrictApply );
							if ( pucbController ) {
								LSN_INPUT_CONFIGURATION_APPLICATION_RECORD::LSN_USED_MAPPING umAssignment = { .ppbPeripheral = static_cast<IPeripheralBase *>(this),
									.pucbController = pucbController, .ieEvent = _ieConfig[A][B], .sButtonIdx = B };

								if ( !CheckForExistingMapping( umAssignment, _icarRecord ) ) {
									switch ( _ieConfig[A][B].u.cont.ieEvent.icType ) {
										case CUsbControllerBase::LSN_IC_AXIS : {
											if ( _ieConfig[A][B].u.cont.ieEvent.u.lAxis < 0 ) {
												m_vNormalPollFuncs[B].push_back( UsbController_AxisNegativePoll );
												LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieConfig[A][B] };
												m_vMappings[B].push_back( rpPoll );
											}
											else {
												m_vNormalPollFuncs[B].push_back( UsbController_AxisPositivePoll );
												LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieConfig[A][B] };
												m_vMappings[B].push_back( rpPoll );
											}

											LSN_INPUT_CONFIGURATION_APPLICATION_RECORD::LSN_PERIPHERAL_USB_PAIR pupPairing = { .ppbPeripheral = static_cast<IPeripheralBase *>(this),
												.pucbController = pucbController };
											_icarRecord.sPairings.insert( pupPairing );

											_icarRecord.vAssignments.push_back( umAssignment );
											break;
										}
										case CUsbControllerBase::LSN_IC_POV : {
											if ( PovIsUp( _ieConfig[A][B].u.cont.ieEvent.u.dwPov ) ) {
												m_vNormalPollFuncs[B].push_back( UsbController_PovUpPoll );
												LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieConfig[A][B] };
												m_vMappings[B].push_back( rpPoll );
											}
											else if ( PovIsLeft( _ieConfig[A][B].u.cont.ieEvent.u.dwPov ) ) {
												m_vNormalPollFuncs[B].push_back( UsbController_PovLeftPoll );
												LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieConfig[A][B] };
												m_vMappings[B].push_back( rpPoll );
											}
											else if ( PovIsRight( _ieConfig[A][B].u.cont.ieEvent.u.dwPov ) ) {
												m_vNormalPollFuncs[B].push_back( UsbController_PovRightPoll );
												LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieConfig[A][B] };
												m_vMappings[B].push_back( rpPoll );
											}
											else if ( PovIsDown( _ieConfig[A][B].u.cont.ieEvent.u.dwPov ) ) {
												m_vNormalPollFuncs[B].push_back( UsbController_PovDownPoll );
												LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieConfig[A][B] };
												m_vMappings[B].push_back( rpPoll );
											}

											LSN_INPUT_CONFIGURATION_APPLICATION_RECORD::LSN_PERIPHERAL_USB_PAIR pupPairing = { .ppbPeripheral = static_cast<IPeripheralBase *>(this),
												.pucbController = pucbController };
											_icarRecord.sPairings.insert( pupPairing );

											_icarRecord.vAssignments.push_back( umAssignment );
											break;
										}
										case CUsbControllerBase::LSN_IC_BUTTON : {
											m_vNormalPollFuncs[B].push_back( UsbController_ButtonPoll );
											LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieConfig[A][B] };
											m_vMappings[B].push_back( rpPoll );

											LSN_INPUT_CONFIGURATION_APPLICATION_RECORD::LSN_PERIPHERAL_USB_PAIR pupPairing = { .ppbPeripheral = static_cast<IPeripheralBase *>(this),
												.pucbController = pucbController };
											_icarRecord.sPairings.insert( pupPairing );

											_icarRecord.vAssignments.push_back( umAssignment );
											break;
										}
									}
								}
							}
							break;
						}
					}

					// Turbo buttons.
					const size_t sTurboBefore = m_vTurboMappings[B].size();
					switch ( _ieTurboConfig[A][B].dtType ) {
						case LSN_INPUT_EVENT::LSN_DT_KEYBOARD : {
							if ( _bStrictApply ) {
								if ( _ieTurboConfig[A][B].HasKey() ) {
									m_vTurboPollFuncs[B].push_back( KeyBoardPoll );
									LSN_RUNTIME_POLL rpPoll = { .ieEvent = _ieTurboConfig[A][B] };
									m_vTurboMappings[B].push_back( rpPoll );
								}
							}
							break;
						}
						case LSN_INPUT_EVENT::LSN_DT_USB_CONTROLLER : {
							auto * pucbController = GetPreferredController( _ieTurboConfig[A][B], _vUsbControllers, _icarRecord, _bStrictApply );
							if ( pucbController ) {
								LSN_INPUT_CONFIGURATION_APPLICATION_RECORD::LSN_USED_MAPPING umAssignment = { .ppbPeripheral = static_cast<IPeripheralBase *>(this),
									.pucbController = pucbController, .ieEvent = _ieTurboConfig[A][B], .sButtonIdx = B };

								if ( !CheckForExistingMapping( umAssignment, _icarRecord ) ) {
									switch ( _ieTurboConfig[A][B].u.cont.ieEvent.icType ) {
										case CUsbControllerBase::LSN_IC_AXIS : {
											if ( _ieTurboConfig[A][B].u.cont.ieEvent.u.lAxis < 0 ) {
												m_vTurboPollFuncs[B].push_back( UsbController_AxisNegativePoll );
												LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieTurboConfig[A][B] };
												m_vTurboMappings[B].push_back( rpPoll );
											}
											else {
												m_vTurboPollFuncs[B].push_back( UsbController_AxisPositivePoll );
												LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieTurboConfig[A][B] };
												m_vTurboMappings[B].push_back( rpPoll );
											}

											LSN_INPUT_CONFIGURATION_APPLICATION_RECORD::LSN_PERIPHERAL_USB_PAIR pupPairing = { .ppbPeripheral = static_cast<IPeripheralBase *>(this),
												.pucbController = pucbController };
											_icarRecord.sPairings.insert( pupPairing );

											_icarRecord.vAssignments.push_back( umAssignment );
											break;
										}
										case CUsbControllerBase::LSN_IC_POV : {
											if ( PovIsUp( _ieTurboConfig[A][B].u.cont.ieEvent.u.dwPov ) ) {
												m_vTurboPollFuncs[B].push_back( UsbController_PovUpPoll );
												LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieTurboConfig[A][B] };
												m_vTurboMappings[B].push_back( rpPoll );
											}
											else if ( PovIsLeft( _ieTurboConfig[A][B].u.cont.ieEvent.u.dwPov ) ) {
												m_vTurboPollFuncs[B].push_back( UsbController_PovLeftPoll );
												LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieTurboConfig[A][B] };
												m_vTurboMappings[B].push_back( rpPoll );
											}
											else if ( PovIsRight( _ieTurboConfig[A][B].u.cont.ieEvent.u.dwPov ) ) {
												m_vTurboPollFuncs[B].push_back( UsbController_PovRightPoll );
												LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieTurboConfig[A][B] };
												m_vTurboMappings[B].push_back( rpPoll );
											}
											else if ( PovIsDown( _ieTurboConfig[A][B].u.cont.ieEvent.u.dwPov ) ) {
												m_vTurboPollFuncs[B].push_back( UsbController_PovDownPoll );
												LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieTurboConfig[A][B] };
												m_vTurboMappings[B].push_back( rpPoll );
											}

											LSN_INPUT_CONFIGURATION_APPLICATION_RECORD::LSN_PERIPHERAL_USB_PAIR pupPairing = { .ppbPeripheral = static_cast<IPeripheralBase *>(this),
												.pucbController = pucbController };
											_icarRecord.sPairings.insert( pupPairing );

											_icarRecord.vAssignments.push_back( umAssignment );
											break;
										}
										case CUsbControllerBase::LSN_IC_BUTTON : {
											m_vTurboPollFuncs[B].push_back( UsbController_ButtonPoll );
											LSN_RUNTIME_POLL rpPoll = { .pucbController = pucbController, .ieEvent = _ieTurboConfig[A][B] };
											m_vTurboMappings[B].push_back( rpPoll );

											LSN_INPUT_CONFIGURATION_APPLICATION_RECORD::LSN_PERIPHERAL_USB_PAIR pupPairing = { .ppbPeripheral = static_cast<IPeripheralBase *>(this),
												.pucbController = pucbController };
											_icarRecord.sPairings.insert( pupPairing );

											_icarRecord.vAssignments.push_back( umAssignment );
											break;
										}
									}
								}
							}
							break;
						}
					}
					// The turbo buttons added for this configuration play its pattern.
					for ( size_t T = sTurboBefore; T < m_vTurboMappings[B].size(); ++T ) {
						m_vTurboMappings[B][T].tpTurbo = m_tpTurboPatterns[A][B];
						m_vTurboMappings[B][T].tsTurbo = LSN_TURBO_STATE();
					}
				}
			}
			return true;
		}
		catch ( ... ) {}
		for ( size_t I = LSN_B_TOTAL; I--; ) {
			m_vNormalPollFuncs[I].clear();
			m_vTurboPollFuncs[I].clear();
			m_vMappings[I].clear();
			m_vTurboMappings[I].clear();
		}
		return false;
	}

	/**
	 * Finds a preferred USB controller to use for polling for a given button.
	 * 
	 * \param _ieConfig The input event describing the controller to seek.
	 * \param _vUsbControllers The array of USB controllers attached to the PC.
	 * \param _icarRecord A record of past attachments, used to avoid double-pairing on the same device when _bStrict is false. Ignored when _bStrict is true.
	 * \param _bStrict AIf true, only the specific device specified by _ieConfig.u.cont.guId is selected. Otherwise any device of the same product can be select if it has not been
	 *	already.
	 * \return Returns the preferred controller for the given button or nullptr.
	 **/
	CUsbControllerBase * CStdController::GetPreferredController( lsn::LSN_INPUT_EVENT _ieConfig,
		const std::vector<CUsbControllerBase *> &_vUsbControllers,
		LSN_INPUT_CONFIGURATION_APPLICATION_RECORD &_icarRecord, bool _bStrict ) {
		for ( size_t I = 0; I < _vUsbControllers.size(); ++I ) {
#ifdef LSN_WINDOWS
			const void * pvId = &_ieConfig.u.cont.guId;
			const void * pvProductId = &_ieConfig.u.cont.guProductId;
#else
			const void * pvId = _ieConfig.u.cont.ui8Id;
			const void * pvProductId = _ieConfig.u.cont.ui8ProductId;
#endif
			constexpr size_t sIdSize = 16;
			if ( std::memcmp( pvId, _vUsbControllers[I]->UniqueId(), sIdSize ) == 0 ) {
				return _vUsbControllers[I];
			}
			if ( _bStrict ) { continue; }

			if ( std::memcmp( pvProductId, _vUsbControllers[I]->ProductId(), sIdSize ) == 0 ) {
				// Same product.  Is it in use by some other peripheral?
				bool bUsedByOther = false;
				for ( const auto & C : _icarRecord.sPairings ) {
					if ( C.pucbController == _vUsbControllers[I] && C.ppbPeripheral != static_cast<IPeripheralBase *>(this) ) {
						bUsedByOther = true;
						break;
					}
				}
				if ( !bUsedByOther ) {
					// Not used by any other peripheral.  Ours for the taking.
					return _vUsbControllers[I];
				}
			}
		}
		return nullptr;
	}

	/**
	 * Determines if the supplied button mapping has already been made.
	 * 
	 * \param _umAssignment The button mapping to check for existing in _icarRecord.
	 * \param _icarRecord The record of mappings to check for the existence of _umAssignment.
	 * \return Returns true if the given button map exists in the record.
	 **/
	bool CStdController::CheckForExistingMapping( const LSN_INPUT_CONFIGURATION_APPLICATION_RECORD::LSN_USED_MAPPING &_umAssignment,
		const LSN_INPUT_CONFIGURATION_APPLICATION_RECORD &_icarRecord ) {
		for ( auto I = _icarRecord.vAssignments.size(); I--; ) {
			if ( std::memcmp( &_umAssignment, &_icarRecord.vAssignments[I], sizeof( LSN_INPUT_CONFIGURATION_APPLICATION_RECORD::LSN_USED_MAPPING ) ) == 0 ) { return true; }
		}
		return false;
	}

	/**
	 * Sets the turbo patterns of the turbo buttons and the global turbo speed multiplier.  Call before ApplyConfiguration().
	 *
	 * \param _tpPatterns The patterns.  [LSN_IS_INPUT_SETS] configurations, [LSN_B_TOTAL] buttons.
	 * \param _ui32Speed The global turbo speed multiplier (1-LSN_TURBO_SPEED_MAX).
	 **/
	void CStdController::SetTurboPatterns( const LSN_TURBO_PLAYBACK _tpPatterns[LSN_IS_INPUT_SETS][LSN_B_TOTAL], uint32_t _ui32Speed ) {
		for ( size_t A = 0; A < LSN_IS_INPUT_SETS; ++A ) {
			for ( size_t B = 0; B < LSN_B_TOTAL; ++B ) {
				m_tpTurboPatterns[A][B] = _tpPatterns[A][B];
			}
		}
		m_ui32TurboSpeed = std::clamp<uint32_t>( _ui32Speed, 1, LSN_TURBO_SPEED_MAX );
	}

	/**
	 * Polls a button, returning 1 if it is pressed, 0 otherwise.
	 * 
	 * \param _bButton The button to poll.
	 * \return Returns 1 if the given button is pressed, 0 otherwise.
	 **/
	uint8_t CStdController::Poll( LSN_BUTTONS _bButton ) {
		// Test turbo first.  Each held turbo button plays its pattern (advancing once per frame, however often the game polls); the first
		//	held one decides the button.
		size_t sHeldTurbo = m_vTurboPollFuncs[_bButton].size();
		for ( size_t I = 0; I < m_vTurboPollFuncs[_bButton].size(); ++I ) {
			LSN_RUNTIME_POLL & rpThis = m_vTurboMappings[_bButton][I];
			if ( sHeldTurbo == m_vTurboPollFuncs[_bButton].size() && (*m_vTurboPollFuncs[_bButton][I])( rpThis ) ) {
				sHeldTurbo = I;
			}
			else {
				rpThis.tsTurbo.Released();
			}
		}
		if ( sHeldTurbo < m_vTurboPollFuncs[_bButton].size() ) {
			LSN_RUNTIME_POLL & rpThis = m_vTurboMappings[_bButton][sHeldTurbo];
			m_ui8PrevPhysicalStatus[_bButton] = true;
			return rpThis.tsTurbo.Held( rpThis.tpTurbo, m_ui64Frame, m_ui32TurboSpeed ) ? 1 : 0;
		}
		// Normal buttons.
		for ( size_t I = 0; I < m_vNormalPollFuncs[_bButton].size(); ++I ) {
			if ( (*m_vNormalPollFuncs[_bButton][I])( m_vMappings[_bButton][I] ) ) {
				m_ui8PrevPhysicalStatus[_bButton] = true;
				return 1;
			}
		}
		m_ui8PrevPhysicalStatus[_bButton] = false;
		return 0;
	}

	/**
	 * Polls the keyboard for a given button.
	 * 
	 * \param _rpPollData Contains which key to poll.
	 * \return Returns true if the given key is pressed.
	 **/
	bool CStdController::KeyBoardPoll( const LSN_RUNTIME_POLL &_rpPollData ) {
#ifdef LSN_WINDOWS
		SHORT sPoll = ::GetAsyncKeyState( _rpPollData.ieEvent.u.kb.kKey.bKeyCode );
		return (sPoll & 0x8000) != 0;
#else
		return CKeyboardState::KeyDown( _rpPollData.ieEvent.u.kb.kcKey );
#endif	// #ifdef LSN_WINDOWS
	}

	/**
	 * Polls a USB controller for a given button being pressed.
	 * 
	 * \param _rpPollData Contains the data for which button to poll.
	 * \return Returns true if the assigned button is pressed on the given controller.
	 **/
	bool CStdController::UsbController_ButtonPoll( const LSN_RUNTIME_POLL &_rpPollData ) {
		return _rpPollData.pucbController->PollButton( uint8_t( _rpPollData.ieEvent.u.cont.ieEvent.stIdx ) ) != 0;
	}

	/**
	 * Polls a USB controller for the POV being Up.
	 * 
	 * \param _rpPollData Contains the data for the controller whose POV is to be tested.
	 * \return Returns true if the controller's POV is in the Up direction.
	 **/
	bool CStdController::UsbController_PovUpPoll( const LSN_RUNTIME_POLL &_rpPollData ) {
		return PovIsUp( _rpPollData.pucbController->PollPov( uint8_t( _rpPollData.ieEvent.u.cont.ieEvent.stIdx ) ) );
	}

	/**
	 * Polls a USB controller for the POV being Left.
	 * 
	 * \param _rpPollData Contains the data for the controller whose POV is to be tested.
	 * \return Returns true if the controller's POV is in the Left direction.
	 **/
	bool CStdController::UsbController_PovLeftPoll( const LSN_RUNTIME_POLL &_rpPollData ) {
		return PovIsLeft( _rpPollData.pucbController->PollPov( uint8_t( _rpPollData.ieEvent.u.cont.ieEvent.stIdx ) ) );
	}

	/**
	 * Polls a USB controller for the POV being Right.
	 * 
	 * \param _rpPollData Contains the data for the controller whose POV is to be tested.
	 * \return Returns true if the controller's POV is in the Right direction.
	 **/
	bool CStdController::UsbController_PovRightPoll( const LSN_RUNTIME_POLL &_rpPollData ) {
		return PovIsRight( _rpPollData.pucbController->PollPov( uint8_t( _rpPollData.ieEvent.u.cont.ieEvent.stIdx ) ) );
	}

	/**
	 * Polls a USB controller for the POV being Down.
	 * 
	 * \param _rpPollData Contains the data for the controller whose POV is to be tested.
	 * \return Returns true if the controller's POV is in the Down direction.
	 **/
	bool CStdController::UsbController_PovDownPoll( const LSN_RUNTIME_POLL &_rpPollData ) {
		return PovIsDown( _rpPollData.pucbController->PollPov( uint8_t( _rpPollData.ieEvent.u.cont.ieEvent.stIdx ) ) );
	}

	/**
	 * Polls a USB controller for having a positive axis.
	 * 
	 * \param _rpPollData Contains the data for the controller whose axes are to be tested and the deadzone for said axis.
	 * \return Returns true if the desired axis is above the threshold in the positive direction.
	 **/
	bool CStdController::UsbController_AxisPositivePoll( const LSN_RUNTIME_POLL &_rpPollData ) {
		long lVal = _rpPollData.pucbController->PollAxis( uint8_t( _rpPollData.ieEvent.u.cont.ieEvent.stIdx ) );
		return lVal / 1000.0f > _rpPollData.ieEvent.u.cont.fDeadzone;
	}

	/**
	 * Polls a USB controller for having a negative axis.
	 * 
	 * \param _rpPollData Contains the data for the controller whose axes are to be tested and the deadzone for said axis.
	 * \return Returns true if the desired axis is above the threshold in the negative direction.
	 **/
	bool CStdController::UsbController_AxisNegativePoll( const LSN_RUNTIME_POLL &_rpPollData ) {
		return _rpPollData.pucbController->PollAxis( uint8_t( _rpPollData.ieEvent.u.cont.ieEvent.stIdx ) ) / 1000.0f < -_rpPollData.ieEvent.u.cont.fDeadzone;
	}

}	// namespace lsn
