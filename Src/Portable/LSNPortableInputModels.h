#pragma once

#include "../LSNLSpiroNes.h"
#include "../Input/LSNControllerListener.h"
#include "../Input/LSNTurboPattern.h"
#include "../Options/LSNOptions.h"
#include "../Peripherals/LSNPeripheralBase.h"

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace lsn {

	/**
	 * Struct LSN_UI_CHOICE
	 * \brief A choice of a combo box:
	 *
	 * Description: A choice of a combo box: its text and value.
	 */
	struct LSN_UI_CHOICE {
		std::string												sText;			/**< The UTF-8 text of the choice. */
		int64_t													i64Value = 0;	/**< The value of the choice. */
	};

	/**
	 * Class CInputPageModel
	 * \brief The platform-independent logic of the main Input page (the console, players, and expansion port).
	 *
	 * Description: The platform-independent logic of the main Input page (the console, players, and expansion port).
	 */
	class CInputPageModel {
	public :
		/**
		 * Starts editing a set of input options.  The options are copied and only written back by Save().
		 *
		 * \param _pioOptions The options to edit (global or per-game).  Can be nullptr.
		 */
		void													Init( LSN_INPUT_OPTIONS * _pioOptions );

		/**
		 * Gets the copy of the options being edited.
		 *
		 * \return Returns the options being edited.
		 */
		inline LSN_INPUT_OPTIONS &								Options() { return m_ioTmp; }

		/**
		 * Writes the edited options back to the options passed to Init(), keeping their "use global" setting.
		 */
		void													Save();

		/**
		 * Gets the console types that can be selected.
		 *
		 * \return Returns the console choices (NES and Famicom).
		 */
		std::vector<LSN_UI_CHOICE>								ConsoleChoices() const;

		/**
		 * Gets the controllers that can be selected for a player.  Players 1 and 2 on a Famicom always have standard controllers.
		 *
		 * \param _sPlayer The player index (0-3).
		 * \return Returns the controller choices for the player.
		 */
		std::vector<LSN_UI_CHOICE>								PlayerChoices( size_t _sPlayer ) const;

		/**
		 * Gets the Famicom expansion-port devices that can be selected.
		 *
		 * \return Returns the expansion-port choices.
		 */
		std::vector<LSN_UI_CHOICE>								ExpansionChoices() const;

		/**
		 * Determines whether the console being edited is a Famicom.
		 *
		 * \return Returns true if the console type is Famicom.
		 */
		inline bool												IsFamicom() const { return m_ioTmp.ui8ConsoleType == LSN_CT_FAMICOM; }

		/**
		 * Determines whether the Four Score option applies (NES only).
		 *
		 * \return Returns true if the Four Score option should be shown.
		 */
		inline bool												ShowFourScore() const { return !IsFamicom(); }

		/**
		 * Determines whether the expansion-port option applies (Famicom only).
		 *
		 * \return Returns true if the expansion-port option should be shown.
		 */
		inline bool												ShowExpansion() const { return IsFamicom(); }

		/**
		 * Determines whether players 3 and 4 are available:  an NES with a Four Score or a Famicom with a four-player adapter.
		 *
		 * \return Returns true if players 3 and 4 should be shown.
		 */
		bool													ShowPlayers34() const;

		/**
		 * Determines whether a player has a controller that can be configured.
		 *
		 * \param _sPlayer The player index (0-3).
		 * \return Returns true if the player has a controller.
		 */
		inline bool												ConfigureEnabled( size_t _sPlayer ) const { return m_ioTmp.ui8Player[_sPlayer&3] != LSN_CT_NONE; }

		/**
		 * Determines whether the expansion port has a device that can be configured.
		 *
		 * \return Returns true if an expansion-port device is selected.
		 */
		inline bool												ExpansionConfigureEnabled() const { return m_ioTmp.ui8Expansion != LSN_CT_NONE; }

		/**
		 * Sets the console type and makes the other selections valid for it.
		 *
		 * \param _ui8Type The console type (an LSN_CONSOLE_TYPE value).
		 */
		void													SetConsole( uint8_t _ui8Type );

		/**
		 * Sets the controller of a player and makes the other selections valid.
		 *
		 * \param _sPlayer The player index (0-3).
		 * \param _ui8Type The controller type (an LSN_CONTROLLER_TYPE value).
		 */
		void													SetPlayer( size_t _sPlayer, uint8_t _ui8Type );

		/**
		 * Sets the expansion-port device and makes the other selections valid.
		 *
		 * \param _ui8Type The device type (an LSN_CONTROLLER_TYPE value).
		 */
		void													SetExpansion( uint8_t _ui8Type );

		/**
		 * Sets whether the NES uses a Four Score.
		 *
		 * \param _bUse True to use a Four Score.
		 */
		void													SetFourScore( bool _bUse );

		/**
		 * Replaces any selection that is not valid for the console type with the first valid choice.
		 */
		void													Normalize();

		/**
		 * Finds the choice with a given value.
		 *
		 * \param _vChoices The choices to search.
		 * \param _i64Value The value to find.
		 * \return Returns the index of the choice, or -1 if no choice has the value.
		 */
		static int												IndexOf( const std::vector<LSN_UI_CHOICE> &_vChoices, int64_t _i64Value );

	protected :
		LSN_INPUT_OPTIONS										m_ioTmp;				/**< The copy of the input options being edited. */
		LSN_INPUT_OPTIONS *										m_pioTarget = nullptr;	/**< The input options that receive the changes. */
	};

	/**
	 * Class CStdControllerModel
	 * \brief The platform-independent logic of one configuration page of a standard controller (its buttons, turbo buttons, and dead zones), including listening for keys and USB input.
	 *
	 * Description: The platform-independent logic of one configuration page of a standard controller (its buttons, turbo buttons, and dead
	 *	zones), including listening for keys and USB input.
	 */
	class CStdControllerModel : public CControllerListener {
	public :
		/** The input presets. */
		enum LSN_PRESETS : int32_t {
			LSN_P_WASD_OP_L_,				/**< W/A/S/D, O/P, and L. */
			LSN_P_WASD_UI_JK,				/**< W/A/S/D, U/I, and J/K. */
			LSN_P_ARROW_KEYS_QW_AS,			/**< The arrow keys, Q/W, and A/S. */
			LSN_P_HORI_SWITCH_Y_B_LAYOUT,	/**< HORI Switch controller, Y/B layout. */
			LSN_P_HORI_SWITCH_B_A_LAYOUT,	/**< HORI Switch controller, B/A layout. */
			LSN_P_TOTAL,					/**< The number of presets. */
		};

		/**
		 * Loads the button and turbo mappings of one configuration of a player.
		 *
		 * \param _pioOptions The input options from which to load the mappings.  Can be nullptr.
		 * \param _sPlayer The player index (0-3).
		 * \param _sConfig The configuration (alternative button set) index (0-7).
		 * \param _fControllers A function that returns the connected USB controllers, used when listening for input.
		 */
		void													Init( LSN_INPUT_OPTIONS * _pioOptions, size_t _sPlayer, size_t _sConfig, std::function<std::vector<CUsbControllerBase *> ()> _fControllers );

		/**
		 * Writes the button and turbo mappings and turbo patterns into input options.
		 *
		 * \param _ioOptions The options into which to write the mappings.
		 */
		void													Save( LSN_INPUT_OPTIONS &_ioOptions ) const;

		/**
		 * Gets the text shown on a button-mapping button.
		 *
		 * \param _sIdx The button index:  0-7 for the normal buttons, 8-15 for the turbo buttons.
		 * \return Returns the name of the mapped key or controller input, or the "listening" prompt while the button is waiting for input.
		 */
		std::string												ButtonText( size_t _sIdx ) const;

		/**
		 * Determines whether a button is waiting for a key or controller input.
		 *
		 * \return Returns true if listening for input.
		 */
		inline bool												IsListening() const { return m_bListening; }

		/**
		 * Gets the button that is (or was last) listening for input.
		 *
		 * \return Returns the button index (0-15).
		 */
		inline size_t											ListeningIndex() const { return m_sListeningIdx; }

		/**
		 * Starts listening for the input of a button, cancelling any button that was listening.
		 *
		 * \param _sIdx The button index:  0-7 for the normal buttons, 8-15 for the turbo buttons.
		 */
		void													ButtonClicked( size_t _sIdx );

		/**
		 * Assigns a key to the listening button and moves on to the next button during a quick set.
		 *
		 * \param _ui32NativeKey The native key code of the pressed key.
		 */
		void													KeyPressed( uint32_t _ui32NativeKey );

		/**
		 * Stops listening.  Outside a quick set, the listening button is cleared.
		 */
		void													Cancel();

		/**
		 * Checks whether a USB controller input was captured while listening, and if so assigns it to the listening button and moves on to
		 *	the next button during a quick set.
		 *
		 * \return Returns true if an input was assigned.
		 */
		bool													PollCapture();

		/**
		 * Clears every button and turbo mapping.
		 */
		void													ClearAll();

		/**
		 * Starts a quick set:  each button listens in turn, starting after the button last set.
		 *
		 * \param _bTurbo True to set the turbo buttons, false for the normal buttons.
		 */
		void													QuickSet( bool _bTurbo );

		/**
		 * Finds the preset that matches the current mappings.
		 *
		 * \return Returns the matching LSN_PRESETS value, or -1 if the mappings match no preset.
		 */
		int32_t													MatchingPreset() const;

		/**
		 * Replaces the mappings with a preset.
		 *
		 * \param _i32Preset The preset (an LSN_PRESETS value).  Invalid values are ignored.
		 */
		void													ApplyPreset( int32_t _i32Preset );

		/**
		 * Determines whether a turbo button is mapped (and so can have a turbo pattern).
		 *
		 * \param _sButton The button index (0-7).
		 * \return Returns true if the turbo button is mapped.
		 */
		inline bool												TurboEnabled( size_t _sButton ) const {
			return (m_ieTurbo[_sButton&7].dtType == LSN_INPUT_EVENT::LSN_DT_KEYBOARD && m_ieTurbo[_sButton&7].HasKey()) || m_ieTurbo[_sButton&7].dtType == LSN_INPUT_EVENT::LSN_DT_USB_CONTROLLER;
		}

		/**
		 * Gets the turbo patterns that can be selected for a turbo button.  A pattern that no longer exists is cleared.
		 *
		 * \param _sButton The button index (0-7).
		 * \param _tpPatterns The turbo patterns.
		 * \param _iSelected Receives the index of the selected choice.
		 * \return Returns the choices:  the standard turbo followed by every pattern.
		 */
		std::vector<LSN_UI_CHOICE>								TurboChoices( size_t _sButton, const CTurboPatterns &_tpPatterns, int &_iSelected );

		/**
		 * Sets the turbo pattern of a turbo button.
		 *
		 * \param _sButton The button index (0-7).
		 * \param _i64Value The index of the pattern, or -1 for the standard turbo.
		 * \param _tpPatterns The turbo patterns.
		 */
		void													SetTurboChoice( size_t _sButton, int64_t _i64Value, const CTurboPatterns &_tpPatterns );

		/**
		 * Stops the threads of the USB controllers that are listening for input.
		 */
		void													StopControllers();

		/**
		 * Gets the first turbo pattern assigned to any button.
		 *
		 * \return Returns the name of the first assigned turbo pattern, or an empty string if none is assigned.
		 */
		std::u16string											FirstTurboPattern() const {
			for ( const auto & u16This : m_u16TurboPatterns ) {
				if ( u16This.size() ) { return u16This; }
			}
			return std::u16string();
		}

		/**
		 * Receives an input from a listening USB controller (on its thread).  The first input is kept for PollCapture() and every
		 *	controller is told to stop.
		 *
		 * \param _pucbController The controller that sent the input.
		 * \param _ieEvent The input.
		 */
		virtual void											OnInput( CUsbControllerBase * _pucbController, const CUsbControllerBase::LSN_INPUT_EVENT &_ieEvent ) override;

		/**
		 * Gets the name of a key, using m_fKeyName if it is set.
		 *
		 * \param _ui16Key The key (an LSN_KEY value).
		 * \return Returns the name of the key, or an empty string for no key.
		 */
		static std::string										KeyName( uint16_t _ui16Key );

		/**
		 * Gets the text that describes a mapped input.
		 *
		 * \param _ieEvent The input.
		 * \return Returns the name of the key or controller input, or an empty string if nothing is mapped.
		 */
		static std::string										EventText( const LSN_INPUT_EVENT &_ieEvent );

		/**
		 * Gets the presets that can be selected, followed by "Custom".
		 *
		 * \return Returns the preset choices.
		 */
		static std::vector<LSN_UI_CHOICE>						PresetChoices();

		static std::function<std::string ( uint32_t )>			m_fKeyName;														/**< Gets the name of a native key code (set by the front end). */

	protected :
		LSN_INPUT_EVENT											m_ieMain[IPeripheralBase::LSN_B_TOTAL];							/**< The inputs of the buttons. */
		LSN_INPUT_EVENT											m_ieTurbo[IPeripheralBase::LSN_B_TOTAL];						/**< The inputs of the turbo buttons. */
		std::u16string											m_u16TurboPatterns[IPeripheralBase::LSN_B_TOTAL];				/**< The names of the turbo patterns of the turbo buttons. */
		std::function<std::vector<CUsbControllerBase *> ()>		m_fControllers;													/**< Gets the connected USB controllers. */
		std::vector<CUsbControllerBase *>						m_vListening;													/**< The USB controllers being listened to. */
		std::mutex												m_mCapture;														/**< Guards m_pucbCaptured and m_ieCaptured (written by the controller threads). */
		CUsbControllerBase *									m_pucbCaptured = nullptr;										/**< The controller whose input was captured, or nullptr. */
		CUsbControllerBase::LSN_INPUT_EVENT						m_ieCaptured = {};												/**< The input that was captured. */
		size_t													m_sPlayer = 0;													/**< The player index (0-3). */
		size_t													m_sConfig = 0;													/**< The configuration index (0-7). */
		size_t													m_sListeningIdx = 0;											/**< The index of the button being listened for (turbo buttons follow the normal buttons). */
		size_t													m_sAutoStart = 0;												/**< During a quick set, the button being set. */
		size_t													m_sAutoEnd = 0;													/**< During a quick set, the button at which it ends. */
		bool													m_bListening = false;											/**< Whether input is being listened for. */
		bool													m_bAutoSet = false;												/**< Whether a quick set (setting every button in turn) is in progress. */
		bool													m_bManualListen = false;										/**< Whether the listening was started by clicking a button (rather than by a quick set). */
		static LSN_INPUT_EVENT									m_ieNormalPresets[LSN_P_TOTAL][IPeripheralBase::LSN_B_TOTAL];	/**< The inputs of the normal buttons of the presets. */
		static LSN_INPUT_EVENT									m_ieTurboPresets[LSN_P_TOTAL][IPeripheralBase::LSN_B_TOTAL];	/**< The inputs of the turbo buttons of the presets. */

		/**
		 * Starts listening for the input of a button on the keyboard and on every connected USB controller.
		 *
		 * \param _sIdx The button index:  0-7 for the normal buttons, 8-15 for the turbo buttons.
		 */
		void													BeginListening( size_t _sIdx );

		/**
		 * Stops listening for input.
		 */
		void													StopListening();

		/**
		 * During a quick set, moves on to the next button, or ends the quick set after the last one.
		 */
		void													NextAutoSet();

		/**
		 * Gets the mapping of a button.
		 *
		 * \param _sIdx The button index:  0-7 for the normal buttons, 8-15 for the turbo buttons.
		 * \return Returns the mapping of the button.
		 */
		LSN_INPUT_EVENT &										Event( size_t _sIdx ) { return _sIdx < 8 ? m_ieMain[_sIdx] : m_ieTurbo[_sIdx&7]; }

		/**
		 * Gets the mapping of a button.
		 *
		 * \param _sIdx The button index:  0-7 for the normal buttons, 8-15 for the turbo buttons.
		 * \return Returns the mapping of the button.
		 */
		const LSN_INPUT_EVENT &									Event( size_t _sIdx ) const { return _sIdx < 8 ? m_ieMain[_sIdx] : m_ieTurbo[_sIdx&7]; }

		/**
		 * Fills in the preset mappings (once).
		 */
		static void												CreatePresets();

		/**
		 * Determines whether two mappings refer to the same key or controller input (ignoring the controller instance and dead zone).
		 *
		 * \param _ieLeft The first mapping.
		 * \param _ieRight The second mapping.
		 * \return Returns true if the mappings are the same input.
		 */
		static bool												SameEvent( const LSN_INPUT_EVENT &_ieLeft, const LSN_INPUT_EVENT &_ieRight );
	};

	/**
	 * Class CControllerSetupModel
	 * \brief The platform-independent logic of the controller-setup dialog:
	 *
	 * Description: The platform-independent logic of the controller-setup dialog: the configuration pages of one player.
	 */
	class CControllerSetupModel {
	public :
		/**
		 * Loads every configuration (alternative button set) of a player.
		 *
		 * \param _pioOptions The input options to edit.  Can be nullptr.
		 * \param _sPlayer The player index (0-3).
		 * \param _fControllers A function that returns the connected USB controllers, used when listening for input.
		 */
		void													Init( LSN_INPUT_OPTIONS * _pioOptions, size_t _sPlayer, std::function<std::vector<CUsbControllerBase *> ()> _fControllers );

		/**
		 * Writes every configuration and the turbo speed (if it is valid) into the input options passed to Init().
		 */
		void													Save();

		/**
		 * Stops every configuration page from listening for input.
		 */
		void													StopControllers();

		/**
		 * Gets the model of a configuration page.
		 *
		 * \param _sIdx The configuration index (0-7).
		 * \return Returns the model of the page.
		 */
		inline CStdControllerModel &							Page( size_t _sIdx ) { return m_scmPages[_sIdx&7]; }

		std::string												sSpeed;												/**< The text of the turbo-speed field. */

	protected :
		CStdControllerModel										m_scmPages[IPeripheralBase::LSN_IS_INPUT_SETS];		/**< The models of the configuration pages. */
		LSN_INPUT_OPTIONS *										m_pioOptions = nullptr;								/**< The input options being edited. */
	};

	/**
	 * Class CTurboConfigModel
	 * \brief The platform-independent logic of the Turbo Configuration window.
	 *
	 * Description: The platform-independent logic of the Turbo Configuration window.
	 */
	class CTurboConfigModel {
	public :
		/** The answers to a Yes/No/Cancel question. */
		enum LSN_ANSWER {
			LSN_A_YES,		/**< Yes. */
			LSN_A_NO,		/**< No. */
			LSN_A_CANCEL,	/**< Cancel. */
		};

		/**
		 * Starts editing turbo patterns, showing a given pattern or the first one.
		 *
		 * \param _ptpPatterns The turbo patterns.
		 * \param _u16Select The name of the pattern to show first.
		 */
		void													Init( CTurboPatterns * _ptpPatterns, const std::u16string &_u16Select );

		/**
		 * Gets the names of the turbo patterns for the list.
		 *
		 * \return Returns the names of the patterns.
		 */
		std::vector<std::string>								ListItems() const;

		/**
		 * Gets the index of the selected pattern in the list.
		 *
		 * \return Returns the index of the selected pattern, or -1 if none is selected.
		 */
		int														ListSelection() const;

		/**
		 * Gets the state of one step of the pattern being edited.
		 *
		 * \param _sIdx The step index.
		 * \return Returns true if the button is pressed during the step.
		 */
		inline bool												CheckState( size_t _sIdx ) const { return m_tpCurrent.State( uint32_t( _sIdx ) ); }

		/**
		 * Determines whether a step is within the length of the pattern being edited.
		 *
		 * \param _sIdx The step index.
		 * \return Returns true if the step is used by the pattern.
		 */
		inline bool												CheckEnabled( size_t _sIdx ) const { return _sIdx < m_tpCurrent.Length(); }

		/**
		 * Determines whether the "restart on press" option applies (only to looping patterns).
		 *
		 * \return Returns true if the pattern loops.
		 */
		inline bool												RestartEnabled() const { return bLoop; }

		/**
		 * Determines whether the "hold after the end" option applies (only to patterns that do not loop).
		 *
		 * \return Returns true if the pattern does not loop.
		 */
		inline bool												HoldEnabled() const { return !bLoop; }

		/**
		 * Determines whether the pattern being edited has been saved (and so can be deleted).
		 *
		 * \return Returns true if the pattern can be deleted.
		 */
		bool													DeleteEnabled() const;

		/**
		 * Gets the text that describes the timing of the pattern being edited.
		 *
		 * \return Returns the description, or an empty string if the frames per state are not valid.
		 */
		std::string												InfoText() const;

		/**
		 * Sets the state of one step and updates the text of the states.
		 *
		 * \param _sIdx The step index.
		 * \param _bChecked True if the button is pressed during the step.
		 */
		void													CheckClicked( size_t _sIdx, bool _bChecked );

		/**
		 * Reads the steps and length from the edited text of the states, if it is valid.
		 */
		void													StatesEdited();

		/**
		 * Reads the length from its edited text, if it is valid, and updates the text of the states.
		 */
		void													LengthEdited();

		/**
		 * Sets every step at once and updates the text of the states.
		 *
		 * \param _ui64Bits The states, one bit per step.
		 */
		void													SetAll( uint64_t _ui64Bits );

		/**
		 * Validates and saves the pattern being edited, showing an error if it is not valid or its name is taken.
		 *
		 * \return Returns true if the pattern was saved.
		 */
		bool													Save();

		/**
		 * Starts a new pattern with a unique name, after resolving unsaved changes.
		 */
		void													New();

		/**
		 * Starts a copy of the pattern being edited with a unique name, after resolving unsaved changes.
		 */
		void													Duplicate();

		/**
		 * Deletes the pattern being edited after confirmation, then shows the first remaining pattern.  An unsaved pattern is just
		 *	discarded.
		 */
		void													Delete();

		/**
		 * Shows another pattern from the list, after resolving unsaved changes.
		 *
		 * \param _iIdx The index of the pattern in the list.
		 */
		void													SelectPreset( int _iIdx );

		/**
		 * If the pattern being edited has unsaved changes, asks whether to save them.
		 *
		 * \return Returns true if editing can move on (saved, discarded, or nothing to save), false if cancelled or saving failed.
		 */
		bool													ResolveUnsaved();

		std::u16string											sName;				/**< The name of the pattern being edited. */
		std::u16string											sStates;			/**< The text of the number of states. */
		std::u16string											sLength;			/**< The text of the pattern length. */
		std::u16string											sFps;				/**< The text of the FPS field. */
		bool													bLoop = true;		/**< The Loop playback mode. */
		bool													bRestart = false;	/**< The Restart playback mode. */
		bool													bHold = false;		/**< The Hold playback mode. */
		bool													bGlobal = true;		/**< Whether the pattern is global (rather than per-game). */
		int														iFocus = -1;		/**< The field to focus after an error (an LSN_FIELDS value). */
		std::function<LSN_ANSWER ( const std::string & )>		fAskYesNoCancel;	/**< Asks a Yes/No/Cancel question (set by the front end). */
		std::function<bool ( const std::string & )>				fAskYesNo;			/**< Asks a Yes/No question (set by the front end). */
		std::function<void ( const std::string & )>				fError;				/**< Shows an error (set by the front end). */

		/** The fields of the Turbo Configuration window. */
		enum LSN_FIELDS {
			LSN_F_NONE = -1,														/**< No field. */
			LSN_F_NAME,																/**< The name. */
			LSN_F_STATES,															/**< The number of states. */
			LSN_F_LENGTH,															/**< The pattern length. */
			LSN_F_FPS,																/**< The FPS. */
		};

	protected :
		CTurboPatterns *										m_ptpPatterns = nullptr;	/**< The turbo patterns. */
		LSN_TURBO_PLAYBACK										m_tpCurrent;				/**< The pattern being edited. */
		LSN_TURBO_PLAYBACK										m_tpBaseline;				/**< The pattern as it was loaded or last saved (to detect unsaved changes). */
		std::u16string											m_u16Editing;				/**< The name of the pattern being edited. */
		std::u16string											m_u16BaselineName;			/**< The name of the pattern as it was loaded or last saved. */
		std::u16string											m_u16ListSelect;			/**< The name of the pattern to select in the list. */

		/**
		 * Shows a pattern in the editor and records it as the unchanged state.
		 *
		 * \param _u16Editing The name of the saved pattern being edited, or an empty string for a new pattern.
		 * \param _u16Name The name to show.
		 * \param _tpPlayback The pattern to show.
		 */
		void													ShowPattern( const std::u16string &_u16Editing, const std::u16string &_u16Name, const LSN_TURBO_PLAYBACK &_tpPlayback );

		/**
		 * Reads the pattern from the edited fields.
		 *
		 * \param _tpPattern Receives the pattern.
		 * \param _bShowErrors True to show an error for the first field that is not valid.
		 * \return Returns true if every field is valid.
		 */
		bool													ReadPattern( LSN_TURBO_PATTERN &_tpPattern, bool _bShowErrors );

		/**
		 * Determines whether the pattern being edited differs from its saved state.
		 *
		 * \return Returns true if there are unsaved changes.
		 */
		bool													IsDirty();

		/**
		 * Updates the text of the states and/or of the length from the pattern being edited.
		 *
		 * \param _bStatesEdit True to update the text of the states.
		 * \param _bLengthEdit True to update the text of the length.
		 */
		void													UpdateStates( bool _bStatesEdit, bool _bLengthEdit );

		/**
		 * Makes a pattern name that is not in use.
		 *
		 * \param _u16Base The name on which to base the new name, or an empty string for the default name.
		 * \param _bCopy True to make the name of a copy of _u16Base.
		 * \return Returns the unique name.
		 */
		std::u16string											UniqueName( const std::u16string &_u16Base, bool _bCopy ) const;

		/**
		 * Reads a decimal number within a range.
		 *
		 * \param _u16Text The text to read.
		 * \param _ui32Min The lowest valid value.
		 * \param _ui32Max The highest valid value.
		 * \param _ui32Ret Receives the number.
		 * \return Returns true if the text is a number within the range.
		 */
		static bool												ReadNumber( const std::u16string &_u16Text, uint32_t _ui32Min, uint32_t _ui32Max, uint32_t &_ui32Ret );

		/**
		 * Shows an error and focuses the field that caused it.
		 *
		 * \param _fField The field that is not valid.
		 * \param _pcError The UTF-8 error message.
		 */
		void													ShowError( LSN_FIELDS _fField, const char * _pcError );
	};

	/**
	 * Converts a UTF-16 string to UTF-8.
	 *
	 * \param _u16Text The string to convert.
	 * \return Returns the UTF-8 string, or an empty string on failure.
	 */
	std::string													PortableUtf8( const std::u16string &_u16Text );

	/**
	 * Converts a UTF-8 string to UTF-16.
	 *
	 * \param _sText The string to convert.
	 * \return Returns the UTF-16 string, or an empty string on failure.
	 */
	std::u16string												PortableU16( const std::string &_sText );

}
