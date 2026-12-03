#pragma once

#ifdef __linux__

#include "../Input/LSNControllerManager.h"
#include "../Options/LSNOptions.h"
#include "../Portable/LSNPortableAudioLayouts.h"
#include "../Portable/LSNPortableInputLayouts.h"
#include "../Portable/LSNPortableInputModels.h"
#include "../Portable/LSNPortableEmulator.h"
#include "LSNLinuxGui.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace lsn {

	/**
	 * Class CLinuxDialog
	 * \brief A simple dialog drawn with Xlib:
	 *
	 * Description: A simple dialog drawn with Xlib:  labels, buttons, check boxes, radio buttons, combo boxes, edits, lists, group boxes,
	 *	tabs, track bars, and swatches, with keyboard focus and modal loops.
	 */
	class CLinuxDialog {
	public :
		CLinuxDialog( Display * _pdDisplay, const CLinuxFont &_fFont );
		~CLinuxDialog();

		/** The types of controls. */
		enum LSN_TYPE {
			LSN_T_LABEL,		/**< A label. */
			LSN_T_BUTTON,		/**< A push button. */
			LSN_T_CHECK,		/**< A check box. */
			LSN_T_RADIO,		/**< A radio button. */
			LSN_T_COMBO,		/**< A combo box. */
			LSN_T_EDIT,			/**< A single-line edit. */
			LSN_T_LIST,			/**< A list (optionally with columns, tree toggles, and multiple selection). */
			LSN_T_GROUP,		/**< A group box. */
			LSN_T_TABS,			/**< Tabs. */
			LSN_T_TRACK,		/**< A track bar. */
			LSN_T_SWATCHES,		/**< Palette swatches. */
		};

		/** The events sent to fCommand. */
		enum LSN_EVENT {
			LSN_E_CLICK,	/**< A button was clicked. */
			LSN_E_CHANGE,	/**< The value or text changed. */
			LSN_E_CHECK,	/**< A check box or radio button was checked or unchecked. */
		};

		/**
		 * Struct LSN_CONTROL
		 * \brief A control.
		 *
		 * Description: A control.
		 */
		struct LSN_CONTROL {
			LSN_TYPE											tType = LSN_T_LABEL;	/**< The type of the control. */
			int													iId = 0;				/**< The ID of the control. */
			int													iX = 0;					/**< The left of the control. */
			int													iY = 0;					/**< The top of the control. */
			int													iW = 0;					/**< The width of the control. */
			int													iH = 0;					/**< The height of the control. */
			std::string											sText;					/**< The UTF-8 text of the control. */
			std::vector<std::string>							vItems;					/**< The UTF-8 items of a combo box or list (columns separated by tabs). */
			std::vector<int>									vColumns;				/**< The widths of the columns of a list. */
			int													iSel = -1;				/**< The selected item, the selected tab, or the position of a track bar. */
			int													iMax = 100;				/**< The maximum position of a track bar. */
			int													iClickX = 0;			/**< The horizontal position of the last click, relative to the control. */
			int													iAnchor = -1;			/**< The anchor row of a Shift+click range in a multi-selection list. */
			std::vector<uint8_t>								vMarked;				/**< The selected rows of a multi-selection list. */
			std::vector<uint32_t>								vRowColors;				/**< The colors of the rows of a list (0xRRGGBBAA; an alpha of 0 means no color), or of the swatches (0xRRGGBB). */
			bool												bMulti = false;			/**< Whether a list allows multiple selection. */
			int													iScroll = 0;			/**< The first visible row of a list. */
			size_t												sCaret = 0;				/**< The position of the caret in an edit. */
			size_t												sMaxLen = 256;			/**< The maximum length of the text of an edit. */
			int													iGroup = 0;				/**< The group of a radio button (radio buttons of the same group uncheck each other). */
			int													iPage = -1;				/**< The tab page on which the control is shown, or -1 for all pages. */
			int													iTabs = 0;				/**< The ID of the tabs that own the control's page. */
			int													iCheckTab = -1;			/**< The tab that has a check box, or -1. */
			bool												bTabChecked = false;	/**< Whether the check box of the tab is checked. */
			bool												bChecked = false;		/**< Whether a check box or radio button is checked. */
			bool												bEnabled = true;		/**< Whether the control is enabled. */
			bool												bVisible = true;		/**< Whether the control is visible. */
			bool												bSelectAll = false;		/**< Whether all the text of an edit is selected (it is replaced by typing). */
			bool												bHot = false;			/**< Whether a button is drawn highlighted (while it listens for input). */
			bool												bCenter = false;		/**< Whether a label is centered. */
			bool												bWrap = false;			/**< Whether a label wraps. */
			std::string											sCue;					/**< The UTF-8 cue an empty edit shows (an example of what to enter). */
		};

		/**
		 * Adds a control to the dialog.
		 *
		 * \param _tType The type of control.
		 * \param _iId The ID of the control (0 for controls that send no commands).
		 * \param _rRect The rectangle of the control.
		 * \param _sText The text of the control.
		 * \param _iPage The tab page on which the control is shown, or -1 for every page.
		 * \param _iTabs The ID of the tab control that owns _iPage.
		 * \return Returns the control, so that its other members can be set.
		 */
		LSN_CONTROL &											Add( LSN_TYPE _tType, int _iId, const LSN_UI_RECT &_rRect, const std::string &_sText = std::string(), int _iPage = -1, int _iTabs = 0 );

		/**
		 * Finds a control by ID.
		 *
		 * \param _iId The ID of the control.
		 * \return Returns the control, or nullptr if no control has the ID.
		 */
		LSN_CONTROL *											Find( int _iId );

		/**
		 * Creates the window of the dialog, centered over its parent.
		 *
		 * \param _wParent The parent window.
		 * \param _sTitle The UTF-8 title.
		 * \param _iW The width of the client area.
		 * \param _iH The height of the client area.
		 */
		void													Create( Window _wParent, const std::string &_sTitle, int _iW, int _iH );

		/**
		 * Runs the modal loop of the dialog until End() is called, keeping the application updated through fAppIdle and fOther.
		 *
		 * \return Returns the value passed to End().
		 */
		int														Run();

		/**
		 * Ends the modal loop.
		 *
		 * \param _iResult The value for Run() to return.
		 */
		void													End( int _iResult ) {
			m_iResult = _iResult;
			m_bDone = true;
		}

		/**
		 * Marks the dialog for redrawing.
		 */
		inline void												Dirty() { m_bDirty = true; }

		/**
		 * Gets the control with the keyboard focus.
		 *
		 * \return Returns the ID of the focused control.
		 */
		inline int												Focus() const { return m_iFocus; }

		/**
		 * Gives the keyboard focus to a control.
		 *
		 * \param _iId The ID of the control.
		 * \param _bSelectAll True to select all of the text of an edit control.
		 */
		void													SetFocus( int _iId, bool _bSelectAll = false );

		/**
		 * Sets the text of a control.
		 *
		 * \param _iId The ID of the control.
		 * \param _sText The UTF-8 text.
		 */
		void													SetText( int _iId, const std::string &_sText );

		/**
		 * Enables or disables a control.
		 *
		 * \param _iId The ID of the control.
		 * \param _bEnabled True to enable the control.
		 */
		void													SetEnabled( int _iId, bool _bEnabled );

		/**
		 * Shows or hides a control.
		 *
		 * \param _iId The ID of the control.
		 * \param _bVisible True to show the control.
		 */
		void													SetVisible( int _iId, bool _bVisible );

		/**
		 * Checks or unchecks a check box, radio button, or checkable tab.
		 *
		 * \param _iId The ID of the control.
		 * \param _bChecked True to check the control.
		 */
		void													SetChecked( int _iId, bool _bChecked );

		/**
		 * Sets the items of a combo box, list, or tab control.
		 *
		 * \param _iId The ID of the control.
		 * \param _vItems The UTF-8 items.
		 * \param _iSel The index of the selected item, or -1.
		 */
		void													SetItems( int _iId, const std::vector<std::string> &_vItems, int _iSel );

		/**
		 * Shows a pop-up menu and waits for a choice.
		 *
		 * \param _vItems The items of the menu.
		 * \param _iX The X position of the menu, relative to the dialog.
		 * \param _iY The Y position of the menu, relative to the dialog.
		 * \return Returns the ID of the chosen item, or 0 if the menu was dismissed.
		 */
		uint32_t												Popup( const std::vector<LSN_MENU_ITEM> &_vItems, int _iX, int _iY );

		/**
		 * Gets the window of the dialog.
		 *
		 * \return Returns the window.
		 */
		inline Window											Wnd() const { return m_wWindow; }

		/**
		 * Shows a modal message box.
		 *
		 * \param _pdDisplay The display.
		 * \param _wParent The parent window.
		 * \param _fFont The font.
		 * \param _sTitle The UTF-8 title.
		 * \param _sText The UTF-8 message.
		 * \param _vButtons The UTF-8 texts of the buttons.
		 * \param _fAppIdle Called while waiting, to keep the application updated.
		 * \param _fOther Called with events for other windows.
		 * \return Returns the index of the button pressed, or the last button if the box was closed.
		 */
		static int												MessageBox( Display * _pdDisplay, Window _wParent, const CLinuxFont &_fFont, const std::string &_sTitle,
			const std::string &_sText, const std::vector<std::string> &_vButtons, const std::function<void ()> &_fAppIdle, const std::function<void ( XEvent & )> &_fOther );

		std::function<void ( int, LSN_EVENT )>					fCommand;			/**< Receives the commands of the controls. */
		std::function<bool ( XKeyEvent & )>						fKey;				/**< Receives key presses before the dialog handles them (returns true if the key was handled). */
		std::function<void ( int )>								fMouseDown;			/**< Receives mouse presses on controls. */
		std::function<void ( int, int, int )>					fContext;			/**< Receives context-menu requests (the control ID and the position). */
		std::function<void ()>									fIdle;				/**< Called on each pass of the modal loop. */
		std::function<void ()>									fAppIdle;			/**< Called while waiting, to keep the application updated. */
		std::function<void ( XEvent & )>						fOther;				/**< Receives events for other windows. */
		std::function<void ()>									fClose;				/**< Called when the dialog is closed. */
		int														iDefault = 0;		/**< The ID of the default button (Return). */
		int														iCancel = 0;		/**< The ID of the cancel button (Escape). */

	protected :
		Display *												m_pdDisplay;		/**< The display. */
		const CLinuxFont &										m_fFont;			/**< The font. */
		Window													m_wWindow = 0;		/**< The window of the dialog. */
		Window													m_wParent = 0;		/**< The parent window. */
		Pixmap													m_pBack = 0;		/**< The back buffer. */
		GC														m_gcGc = nullptr;	/**< The graphics context. */
		Atom													m_aDelete = 0;		/**< The WM_DELETE_WINDOW atom. */
		int														m_iW = 1;			/**< The width of the dialog. */
		int														m_iH = 1;			/**< The height of the dialog. */
		std::vector<std::unique_ptr<LSN_CONTROL>>				m_vControls;		/**< The controls. */
		int														m_iFocus = 0;		/**< The ID of the control with the keyboard focus. */
		int														m_iPressed = 0;		/**< The ID of the button being pressed. */
		int														m_iDragTrack = 0;	/**< The ID of the track bar being dragged. */
		int														m_iResult = 0;		/**< The result of the modal loop. */
		bool													m_bDirty = true;	/**< Set when the dialog must be redrawn. */
		bool													m_bDone = false;	/**< Set when the modal loop must end. */
		static std::vector<CLinuxDialog *>						s_vOpen;			/**< The dialogs that are open. */

		/**
		 * Determines whether a control is visible:  it is not hidden and its tab page is selected.
		 *
		 * \param _cControl The control.
		 * \return Returns true if the control is visible.
		 */
		bool													Visible( const LSN_CONTROL &_cControl );

		/**
		 * Finds the visible control under a point.
		 *
		 * \param _iX The X coordinate of the point.
		 * \param _iY The Y coordinate of the point.
		 * \return Returns the control, or nullptr if there is none.
		 */
		LSN_CONTROL *											Hit( int _iX, int _iY );

		/**
		 * Draws the dialog into its back buffer and copies it to the window.
		 */
		void													Draw();

		/**
		 * Draws one control.
		 *
		 * \param _cControl The control.
		 */
		void													DrawControl( const LSN_CONTROL &_cControl );

		/**
		 * Draws text in a rectangle, clipped to it.
		 *
		 * \param _iX The left of the rectangle.
		 * \param _iY The top of the rectangle.
		 * \param _iW The width of the rectangle.
		 * \param _iH The height of the rectangle.
		 * \param _sText The UTF-8 text.
		 * \param _ui32Color The color of the text (0xRRGGBB).
		 * \param _bCenter True to center the text horizontally.
		 */
		void													DrawText( int _iX, int _iY, int _iW, int _iH, const std::string &_sText, uint32_t _ui32Color, bool _bCenter );

		/**
		 * Draws a filled rectangle with a border.
		 *
		 * \param _iX The left of the rectangle.
		 * \param _iY The top of the rectangle.
		 * \param _iW The width of the rectangle.
		 * \param _iH The height of the rectangle.
		 * \param _ui32Fill The fill color (0xRRGGBB).
		 * \param _ui32Border The border color (0xRRGGBB).
		 */
		void													Frame( int _iX, int _iY, int _iW, int _iH, uint32_t _ui32Fill, uint32_t _ui32Border );

		/**
		 * Gets the rectangles of the tabs of a tab control (wrapping to more rows if needed).
		 *
		 * \param _cControl The tab control.
		 * \return Returns the rectangles of the tabs.
		 */
		std::vector<XRectangle>									TabRects( const LSN_CONTROL &_cControl );

		/**
		 * Gets the bottom of the tabs of a tab control (the top of its pages).
		 *
		 * \param _cControl The tab control.
		 * \return Returns the Y coordinate of the bottom of the tabs.
		 */
		int														TabsBottom( const LSN_CONTROL &_cControl );

		/**
		 * Handles an X event for the dialog window.
		 *
		 * \param _eEvent The event.
		 */
		void													HandleEvent( XEvent &_eEvent );

		/**
		 * Handles a mouse-button press.
		 *
		 * \param _beEvent The event.
		 */
		void													Press( const XButtonEvent &_beEvent );

		/**
		 * Handles a mouse-button release, clicking the pressed control if the pointer is still over it.
		 *
		 * \param _beEvent The event.
		 */
		void													Release( const XButtonEvent &_beEvent );

		/**
		 * Moves the thumb of a slider to a point and notifies the change.
		 *
		 * \param _cControl The slider.
		 * \param _iX The X coordinate of the point.
		 */
		void													TrackTo( LSN_CONTROL &_cControl, int _iX );

		/**
		 * Handles a key press:  focus navigation, the default and cancel buttons, and keys for the focused control.
		 *
		 * \param _keEvent The event.
		 */
		void													OnKeyPress( XKeyEvent &_keEvent );

		/**
		 * Handles a key press in an edit control.
		 *
		 * \param _cControl The edit control.
		 * \param _keEvent The event.
		 */
		void													EditKey( LSN_CONTROL &_cControl, XKeyEvent &_keEvent );

		/**
		 * Opens the drop-down list of a combo box and selects the chosen item.
		 *
		 * \param _cControl The combo box.
		 */
		void													OpenCombo( LSN_CONTROL &_cControl );

		/**
		 * Sends a command for a control to fCommand and marks the dialog for redrawing.
		 *
		 * \param _iId The ID of the control.
		 * \param _eEvent The kind of command.
		 */
		void													Notify( int _iId, LSN_EVENT _eEvent );

		/**
		 * Sends an event to the open dialog that owns its window, or to fOther.
		 *
		 * \param _eEvent The event.
		 */
		void													Route( XEvent &_eEvent );

		/**
		 * Gets the height of a row of a list.
		 *
		 * \return Returns the height, in pixels.
		 */
		int														ListRowH() const { return m_fFont.Height() + 4; }
	};

	/**
	 * Class CLinuxInputDialogs
	 * \brief The Input, Audio, Video, and Patch dialogs of the Linux front end.
	 *
	 * Description: The Input, Audio, Video, and Patch dialogs of the Linux front end.
	 */
	class CLinuxInputDialogs {
	public :
		/**
		 * Struct LSN_CONTEXT
		 * \brief What the dialogs need from the main window.
		 *
		 * Description: What the dialogs need from the main window.
		 */
		struct LSN_CONTEXT {
			Display *											pdDisplay = nullptr;	/**< The display. */
			Window												wParent = 0;			/**< The parent window. */
			const CLinuxFont *									pfFont = nullptr;		/**< The font. */
			CControllerManager *								pcmManager = nullptr;	/**< The controller manager. */
			CTurboPatterns *									ptpPatterns = nullptr;	/**< The turbo patterns. */
			std::function<void ()>								fAppIdle;				/**< Called while waiting, to keep the application updated. */
			std::function<void ( XEvent & )>					fOther;					/**< Receives events for other windows. */
			std::function<std::string ( const std::string & )>	fSaveWav;				/**< Asks for the path of a WAV file to save. */
			std::function<std::string ( const std::string &, const std::string &, const std::string &, const std::string & )>
																fOpenFile;				/**< Asks for a file to open (title, folder, filter name, extension). */
			std::function<std::string ( const std::string &, const std::string &, const std::string &, const std::string &, const std::string & )>
																fSaveFile;				/**< Asks for a file to save (title, folder, default name, filter name, extension). */
			std::function<std::string ( const std::string &, const std::string & )>
																fPickFolder;			/**< Asks for a folder (title, starting folder). */
		};

		/**
		 * Shows the Input dialog.
		 *
		 * \param _cContext The application context.
		 * \param _ioGlobal The global input options.
		 * \param _ioGame The input options of the loaded ROM.
		 * \return Returns true if OK was pressed.
		 */
		static bool												ShowInput( const LSN_CONTEXT &_cContext, LSN_INPUT_OPTIONS &_ioGlobal, LSN_INPUT_OPTIONS &_ioGame );

		/**
		 * Shows the controller setup dialog of a player.
		 *
		 * \param _cContext The application context.
		 * \param _wParent The parent window.
		 * \param _ioOptions The input options to edit.
		 * \param _sPlayer The player index (0-3).
		 * \return Returns true if OK was pressed.
		 */
		static bool												ShowControllerSetup( const LSN_CONTEXT &_cContext, Window _wParent, LSN_INPUT_OPTIONS &_ioOptions, size_t _sPlayer );

		/**
		 * Shows the Turbo Patterns dialog.
		 *
		 * \param _cContext The application context.
		 * \param _wParent The parent window.
		 * \param _u16Select The name of the pattern to show first.
		 */
		static void												ShowTurboConfig( const LSN_CONTEXT &_cContext, Window _wParent, const std::u16string &_u16Select );

		/**
		 * Shows the Audio dialog.
		 *
		 * \param _cContext The application context.
		 * \param _oOptions The options to edit.
		 * \param _dApuHz The APU clock rate, the sample rate of the raw stream.
		 * \return Returns true if OK was pressed.
		 */
		static bool												ShowAudio( const LSN_CONTEXT &_cContext, LSN_OPTIONS &_oOptions, double _dApuHz );

		/**
		 * Shows the Patch dialog.
		 *
		 * \param _cContext The application context.
		 * \param _oOptions The options holding the folders used by the dialog.
		 */
		static void												ShowPatch( const LSN_CONTEXT &_cContext, LSN_OPTIONS &_oOptions );

		/**
		 * Shows the Video dialog.
		 *
		 * \param _cContext The application context.
		 * \param _peEmu The emulator whose video options are edited.
		 * \return Returns true if OK was pressed.
		 */
		static bool												ShowVideo( const LSN_CONTEXT &_cContext, CPortableEmulator &_peEmu );

		/**
		 * Shows the Video Recording Settings dialog.
		 *
		 * \param _cContext The application context.
		 * \param _veoOptions The video-recording options to edit.
		 * \param _rConsoleRate The frame rate of the current console.
		 * \param _sDefaultFolder The UTF-8 default movie folder.
		 * \return Returns true if OK was pressed (and _veoOptions was updated).
		 */
		static bool												ShowVideoRecording( const LSN_CONTEXT &_cContext, LSN_VIDEO_EXPORT_OPTIONS &_veoOptions, CVideoExporter::LSN_RATE _rConsoleRate,
			const std::string &_sDefaultFolder );
	};

}

#endif
