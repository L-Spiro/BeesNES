#pragma once

#ifdef __linux__

#include "../Input/LSNControllerManager.h"
#include "../Options/LSNOptions.h"
#include "../Portable/LSNPortableAudioLayouts.h"
#include "../Portable/LSNPortableInputLayouts.h"
#include "../Portable/LSNPortableInputModels.h"
#include "../Portable/LSNPortableEmulator.h"
#include "../Cheats/LSNCheatManager.h"
#include "LSNLinuxGui.h"

#include <chrono>
#include <filesystem>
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
			LSN_E_CLICK,	/**< A button was clicked, or a row of a list was double-clicked. */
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
			bool												bMultiLine = false;		/**< Whether an edit has more than one line (Return starts a new line). */
			bool												bReadOnly = false;		/**< Whether the text of an edit can only be read, selected, and copied. */
			bool												bDoubleClick = false;	/**< Whether double-clicking a row of a list sends LSN_E_CLICK. */
			float												fMoveL = 0.0f;			/**< How much of the growth of a resizable dialog's width moves the left edge (0 to 1). */
			float												fMoveR = 0.0f;			/**< How much of the growth of a resizable dialog's width moves the right edge (0 to 1). */
			float												fMoveT = 0.0f;			/**< How much of the growth of a resizable dialog's height moves the top edge (0 to 1). */
			float												fMoveB = 0.0f;			/**< How much of the growth of a resizable dialog's height moves the bottom edge (0 to 1). */
			LSN_UI_RECT											rBase;					/**< The rectangle of the control at the dialog's original size. */
			std::vector<int>									vBaseColumns;			/**< The widths of the columns of a list at the dialog's original size. */
			bool												bMixed = false;			/**< Whether a check box shows the mixed state (clicking it clears the mixed state and checks it). */
			int32_t												i32Color = -1;			/**< The color of the text of a label (0xRRGGBB), or -1 for the normal color. */
			std::string											sTip;					/**< The UTF-8 tooltip shown while the pointer rests over the control. */

			/**
			 * Sets how the edges of the control follow a resizable dialog:  0 keeps an edge where it is, 1 moves it by as much as the dialog
			 *	grows, and 0.5 by half as much (for 2 controls that share the extra space).
			 *
			 * \param _fLeft How much the left edge moves with the width.
			 * \param _fTop How much the top edge moves with the height.
			 * \param _fRight How much the right edge moves with the width.
			 * \param _fBottom How much the bottom edge moves with the height.
			 * \return Returns this control.
			 */
			LSN_CONTROL &										Anchor( float _fLeft, float _fTop, float _fRight, float _fBottom ) {
				fMoveL = _fLeft;
				fMoveT = _fTop;
				fMoveR = _fRight;
				fMoveB = _fBottom;
				return (*this);
			}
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
		 * \param _bResizable If true, the dialog can be made larger (never smaller), and its controls follow their Anchor() settings.
		 */
		void													Create( Window _wParent, const std::string &_sTitle, int _iW, int _iH, bool _bResizable = false );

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

		/**
		 * Handles the X events that serve the clipboard (requests for the text copied from an edit).  Every event loop of the application
		 *	passes its events here first.
		 *
		 * \param _eEvent The event.
		 * \return Returns true if the event was a clipboard event (and was handled).
		 */
		static bool												HandleClipboardEvent( XEvent &_eEvent );

		/**
		 * Redraws an open dialog whose window the event belongs to (for event loops other than the dialog's own, such as menus opened while
		 *	a modeless dialog is open).
		 *
		 * \param _eEvent The event.
		 * \return Returns true if the event belongs to an open dialog.
		 */
		static bool												HandleOpenDialogEvent( XEvent &_eEvent );

		/**
		 * Wraps text to a width at spaces and line breaks.
		 *
		 * \param _fFont The font with which the text is measured.
		 * \param _sText The UTF-8 text.
		 * \param _iWidth The width, in pixels.
		 * \return Returns the lines.
		 */
		static std::vector<std::string>							WrapText( const CLinuxFont &_fFont, const std::string &_sText, int _iWidth );

		std::function<void ( int, LSN_EVENT )>					fCommand;			/**< Receives the commands of the controls. */
		std::function<bool ( XKeyEvent & )>						fKey;				/**< Receives key presses before the dialog handles them (returns true if the key was handled). */
		std::function<void ( int )>								fMouseDown;			/**< Receives mouse presses on controls. */
		std::function<void ( int, int, int )>					fContext;			/**< Receives context-menu requests (the control ID and the position). */
		std::function<void ()>									fIdle;				/**< Called on each pass of the modal loop. */
		std::function<void ()>									fAppIdle;			/**< Called while waiting, to keep the application updated. */
		std::function<void ( XEvent & )>						fOther;				/**< Receives events for other windows. */
		std::function<bool ()>									fShouldEnd;			/**< If set and it returns true, the loop ends (as with End( -1 )); used when the application quits. */
		bool													bPassInput = false;	/**< If true, keyboard and mouse events of windows that belong to no open dialog also go to fOther, so the main window stays usable (a modeless dialog). */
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
		int														m_iBaseW = 1;		/**< The original width of the dialog. */
		int														m_iBaseH = 1;		/**< The original height of the dialog. */
		bool													m_bResizable = false;	/**< Whether the dialog can be resized. */
		Time													m_tLastClick = 0;	/**< The time of the last click on a row of a list. */
		int														m_iLastClickId = 0;	/**< The list of the last click on a row. */
		int														m_iLastClickRow = -1;	/**< The row of the last click on a list. */
		std::vector<std::unique_ptr<LSN_CONTROL>>				m_vControls;		/**< The controls. */
		int														m_iFocus = 0;		/**< The ID of the control with the keyboard focus. */
		int														m_iPressed = 0;		/**< The ID of the button being pressed. */
		int														m_iDragTrack = 0;	/**< The ID of the track bar being dragged. */
		int														m_iResult = 0;		/**< The result of the modal loop. */
		bool													m_bDirty = true;	/**< Set when the dialog must be redrawn. */
		bool													m_bDone = false;	/**< Set when the modal loop must end. */
		static std::vector<CLinuxDialog *>						s_vOpen;			/**< The dialogs that are open. */
		Window													m_wTip = 0;			/**< The tooltip window, or 0. */
		int														m_iTipCtrl = -1;	/**< The index of the control under the pointer that has a tooltip, or -1. */
		bool													m_bTipBlocked = false;	/**< Set after a click or key press until the pointer moves to another control. */
		int														m_iTipRootX = 0;	/**< The horizontal position of the pointer on the root window. */
		int														m_iTipRootY = 0;	/**< The vertical position of the pointer on the root window. */
		std::chrono::steady_clock::time_point					m_tpHover;			/**< When the pointer came to rest over m_iTipCtrl. */
		std::vector<std::string>								m_vTipLines;		/**< The lines of the shown tooltip. */
		static std::string										s_sClipboard;		/**< The UTF-8 text on the clipboard while this application owns it. */
		static Window											s_wClipboard;		/**< The hidden window that owns the clipboard. */
		static Display *										s_pdClipboard;		/**< The display of s_wClipboard. */

		/**
		 * Puts text on the clipboard (CLIPBOARD).
		 *
		 * \param _sText The UTF-8 text.
		 */
		void													CopyText( const std::string &_sText );

		/**
		 * Gets the text on the clipboard (CLIPBOARD), waiting briefly for its owner to send it.
		 *
		 * \return Returns the UTF-8 text, or an empty string if there is none.
		 */
		std::string												PasteText();

		/**
		 * Tracks the pointer for tooltips.
		 *
		 * \param _iX The horizontal position of the pointer in the dialog.
		 * \param _iY The vertical position of the pointer in the dialog.
		 * \param _iRootX The horizontal position of the pointer on the root window.
		 * \param _iRootY The vertical position of the pointer on the root window.
		 */
		void													TipMotion( int _iX, int _iY, int _iRootX, int _iRootY );

		/**
		 * Shows the tooltip of m_iTipCtrl once the pointer has rested over it long enough.
		 */
		void													TipIdle();

		/**
		 * Hides the tooltip.
		 *
		 * \param _bBlock If true, the tooltip is not shown again until the pointer moves to another control.
		 */
		void													HideTip( bool _bBlock );

		/**
		 * Draws the tooltip window.
		 */
		void													DrawTip();

		/**
		 * Shows a scrolling drop-down list for a combo box with many items and waits for a choice.
		 *
		 * \param _cControl The combo box.
		 * \return Returns the index of the chosen item, or -1 if the list was dismissed.
		 */
		int														ListPopup( const LSN_CONTROL &_cControl );

		/**
		 * Moves and sizes the controls of a resizable dialog for a new size of the dialog.
		 *
		 * \param _iW The new width.
		 * \param _iH The new height.
		 */
		void													Resize( int _iW, int _iH );

		/**
		 * Scrolls a multi-line edit so that its caret is visible.
		 *
		 * \param _cControl The edit control.
		 */
		void													ShowCaret( LSN_CONTROL &_cControl );

		/**
		 * Gets the number of lines that fit in a multi-line edit.
		 *
		 * \param _cControl The edit control.
		 * \return Returns the number of visible lines (at least 1).
		 */
		int														EditLines( const LSN_CONTROL &_cControl ) const { return std::max( (_cControl.iH - 4) / m_fFont.Height(), 1 ); }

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
			std::function<bool ()>								fShouldEnd;				/**< For modeless dialogs:  returns true when the dialog must close (the application is quitting). */
			bool												bModeless = false;		/**< For dialogs that support it:  the main window keeps receiving input (fOther gets all of its events). */
			std::function<std::string ( const std::string & )>	fSaveWav;				/**< Asks for the path of a WAV file to save. */
			std::function<std::string ( const std::string &, const std::string &, const std::string &, const std::string & )>
																fOpenFile;				/**< Asks for a file to open (title, folder, filter name, extension). */
			std::function<std::string ( const std::string &, const std::string &, const std::string &, const std::string &, const std::string & )>
																fSaveFile;				/**< Asks for a file to save (title, folder, default name, filter name, extension). */
			std::function<std::string ( const std::string &, const std::string & )>
																fPickFolder;			/**< Asks for a folder (title, starting folder). */
			std::function<std::vector<std::string> ( const std::string &, const std::string &, const std::string &, const std::string & )>
																fOpenFiles;				/**< Asks for any number of files to open (title, filter name, patterns, folder). */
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

		/**
		 * Shows the Play Input Movie dialog:  chooses an input-playback file (FCEUX .fm2, FCE Ultra .fcm, BizHawk .bk2, or Mesen .mmo), shows what it is, and
		 *	sets how it is played.
		 *
		 * \param _cContext The application context.
		 * \param _imoOptions The playback options to edit.  They are changed only if Play is pressed.
		 * \param _sPath The UTF-8 path of the movie.  It is changed only if Play is pressed.
		 * \param _sFolder The UTF-8 folder in which Browse starts.  It is changed whenever a movie is chosen.
		 * \param _imMovie Receives the loaded movie if Play is pressed.
		 * \return Returns true if Play was pressed.
		 */
		static bool												ShowPlayInputMovie( const LSN_CONTEXT &_cContext, LSN_INPUT_MOVIE_OPTIONS &_imoOptions, std::string &_sPath, std::string &_sFolder, CInputMovie &_imMovie );

		/**
		 * Gets the message for a movie that failed to load.
		 *
		 * \param _eError The error.
		 * \return Returns the UTF-8 message.
		 */
		static const char *										InputMovieError( CInputMovie::LSN_ERRORS _eError );

		/**
		 * Shows the Cheats dialog.
		 *
		 * \param _cContext The application context.
		 * \param _cmManager The cheat manager.
		 */
		static void												ShowCheats( const LSN_CONTEXT &_cContext, CCheatManager &_cmManager );

		/**
		 * After a ROM is loaded, asks whether to keep the cheats that are still enabled for the previous ROM (as on Windows).
		 *
		 * \param _cContext The application context.
		 * \param _cmManager The cheat manager.
		 */
		static void												ResolveCheatsFromOtherRom( const LSN_CONTEXT &_cContext, CCheatManager &_cmManager );

		/**
		 * Converts the modifier state of an X key event to the modifiers of a cheat hotkey.
		 *
		 * \param _uiState The state of the event.
		 * \return Returns the CCheatManager::LSN_KEY_MODIFIERS held.
		 */
		static uint8_t											CheatModifiers( unsigned int _uiState );

		/**
		 * Shows the WAV Editor dialog.  With _cContext.bModeless, the main window stays usable while it is open (fOther receives all of the
		 *	main window's events) and _cContext.fShouldEnd closes it.
		 *
		 * \param _cContext The application context.
		 * \param _pPresetsFolder The folder of the user-defined presets (the WAV Editor keeps its characteristics in WAVEditor/ in it).
		 * \param _wewoOptions The WAV Editor window options (LSN_OPTIONS::wewoWavEditorWindow), updated when the dialog closes.
		 */
		static void												ShowWavEditor( const LSN_CONTEXT &_cContext, const std::filesystem::path &_pPresetsFolder, LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoOptions );
	};

}

#endif
