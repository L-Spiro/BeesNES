/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Minimal Xlib widgets for the Linux front end (no toolkit is required):  a UTF-8 font, a menu bar with cascading pop-up
 *	menus, and modal-loop helpers.
 */


#pragma once

#ifdef __linux__

#include <X11/Xlib.h>
#include <X11/Xutil.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace lsn {

	/**
	 * Class CLinuxFont
	 * \brief A UTF-8 X core font (a font set), with a plain-font fallback.
	 *
	 * Description: A UTF-8 X core font (a font set), with a plain-font fallback.
	 */
	class CLinuxFont {
	public :
		CLinuxFont() {}
		~CLinuxFont() { Destroy(); }


		// == Functions.
		/**
		 * Loads the font.
		 *
		 * \param _pdDisplay The display.
		 * \return Returns true if a font was loaded.
		 */
		bool												Create( Display * _pdDisplay );

		/**
		 * Frees the font.
		 */
		void												Destroy();

		/**
		 * Gets the width of UTF-8 text.
		 *
		 * \param _sText The text.
		 * \return Returns the width of the text in pixels.
		 */
		int													TextWidth( const std::string &_sText ) const;

		/**
		 * Draws UTF-8 text.
		 *
		 * \param _dDrawable The drawable.
		 * \param _gcGc The graphics context (its foreground is the text color).
		 * \param _iX The left of the text.
		 * \param _iBaseline The baseline of the text.
		 * \param _sText The text.
		 */
		void												Draw( Drawable _dDrawable, GC _gcGc, int _iX, int _iBaseline, const std::string &_sText ) const;

		/**
		 * Gets the ascent.
		 *
		 * \return Returns the ascent in pixels.
		 */
		inline int											Ascent() const { return m_iAscent; }

		/**
		 * Gets the height (ascent + descent).
		 *
		 * \return Returns the height in pixels.
		 */
		inline int											Height() const { return m_iAscent + m_iDescent; }


	protected :
		// == Members.
		/** The display. */
		Display *											m_pdDisplay = nullptr;
		/** The font set (UTF-8). */
		XFontSet											m_fsFontSet = nullptr;
		/** The fallback font (Latin-1). */
		XFontStruct *										m_pfsFont = nullptr;
		/** The ascent. */
		int													m_iAscent = 10;
		/** The descent. */
		int													m_iDescent = 3;


		// == Functions.
		/**
		 * Replaces characters that X core fonts often lack (the ellipsis becomes "...").
		 *
		 * \param _sText The UTF-8 text.
		 * \return Returns the UTF-8 text to draw.
		 */
		static std::string									Expand( const std::string &_sText );

		/**
		 * Converts UTF-8 to Latin-1 for the fallback font (other characters become '?').
		 *
		 * \param _sText The UTF-8 text.
		 * \return Returns the Latin-1 text.
		 */
		static std::string									ToLatin1( const std::string &_sText );
	};


	/**
	 * Class CLinuxGui
	 * \brief Colors and drawing helpers shared by the Linux widgets.
	 *
	 * Description: Colors and drawing helpers shared by the Linux widgets.
	 */
	class CLinuxGui {
	public :
		// == Enumerations.
		/** The colors (0xRRGGBB). */
		enum LSN_COLORS : uint32_t {
			LSN_C_FACE										= 0xF0F0F0,							/**< Window and menu backgrounds. */
			LSN_C_TEXT										= 0x000000,							/**< Text. */
			LSN_C_DISABLED									= 0x6D6D6D,							/**< Disabled text. */
			LSN_C_HIGHLIGHT									= 0x0078D7,							/**< The selected menu item. */
			LSN_C_HIGHLIGHT_TEXT							= 0xFFFFFF,							/**< Text on the selected menu item. */
			LSN_C_BORDER									= 0x979797,							/**< Borders and separators. */
			LSN_C_LIGHT										= 0xFFFFFF,							/**< Light edges and text boxes. */
			LSN_C_LINK										= 0x0066CC,							/**< Links. */
		};


		// == Functions.
		/**
		 * Converts a 0xRRGGBB color to a pixel value (TrueColor visuals).
		 *
		 * \param _pvVisual The visual.
		 * \param _ui32Rgb The color.
		 * \return Returns the pixel value.
		 */
		static unsigned long								Pixel( const Visual * _pvVisual, uint32_t _ui32Rgb );

		/**
		 * Sets the foreground of a graphics context to a 0xRRGGBB color.
		 *
		 * \param _pdDisplay The display.
		 * \param _gcGc The graphics context.
		 * \param _ui32Rgb The color.
		 */
		static void											SetColor( Display * _pdDisplay, GC _gcGc, uint32_t _ui32Rgb );

		/**
		 * Waits up to a number of milliseconds for X events.
		 *
		 * \param _pdDisplay The display.
		 * \param _iMs The maximum time to wait.
		 */
		static void											WaitForEvents( Display * _pdDisplay, int _iMs );

		/**
		 * Gets a window's position on the root window.
		 *
		 * \param _pdDisplay The display.
		 * \param _wWindow The window.
		 * \param _iX Receives the left.
		 * \param _iY Receives the top.
		 */
		static void											RootPos( Display * _pdDisplay, Window _wWindow, int &_iX, int &_iY );
	};


	/**
	 * Struct LSN_MENU_ITEM
	 * \brief A menu item.
	 *
	 * Description: A menu item, which can hold a sub-menu.
	 */
	struct LSN_MENU_ITEM {
		/** The text (UTF-8). */
		std::string											sText;
		/** The command ID (0 for separators and sub-menus). */
		uint32_t											ui32Id = 0;
		/** If true, the item is a separator. */
		bool												bSeparator = false;
		/** If true, the item has a check mark. */
		bool												bChecked = false;
		/** If true, the item can be selected. */
		bool												bEnabled = true;
		/** The sub-menu items. */
		std::vector<LSN_MENU_ITEM>							vSub;
	};


	/**
	 * Class CLinuxMenus
	 * \brief Shows cascading pop-up menus (and runs the menu bar's menus) in a modal loop.
	 *
	 * Description: Shows cascading pop-up menus (and runs the menu bar's menus) in a modal loop, calling back so that the main window can
	 *	keep drawing frames.
	 */
	class CLinuxMenus {
	public :
		// == Types.
		/** The menu bar, if the pop-up menu belongs to one. */
		struct LSN_BAR {
			/** The left of the bar on the root window. */
			int												iRootX = 0;
			/** The top of the bar on the root window. */
			int												iRootY = 0;
			/** The width of the bar. */
			int												iW = 0;
			/** The height of the bar. */
			int												iH = 0;
			/** Gets the title at a bar-relative X, or -1. */
			std::function<int ( int )>						fTitleAt;
			/** The index of the open title. */
			int												iOpen = -1;
		};


		// == Functions.
		/**
		 * Shows a pop-up menu and waits for a selection.
		 *
		 * \param _pdDisplay The display.
		 * \param _fFont The font.
		 * \param _vItems The menu items.
		 * \param _iRootX The left of the menu on the root window.
		 * \param _iRootY The top of the menu on the root window.
		 * \param _fIdle Called while waiting (draws frames).
		 * \param _fOther Receives events for other windows.
		 * \param _pbBar The menu bar, or nullptr.
		 * \param _iSwitchTo Receives the index of the bar title to open next, or -1.
		 * \return Returns the selected command ID or 0.
		 */
		static uint32_t										Track( Display * _pdDisplay, const CLinuxFont &_fFont, const std::vector<LSN_MENU_ITEM> &_vItems,
			int _iRootX, int _iRootY, const std::function<void ()> &_fIdle, const std::function<void ( XEvent & )> &_fOther,
			const LSN_BAR * _pbBar, int &_iSwitchTo );
	};


	/**
	 * Class CLinuxMenuBar
	 * \brief A menu bar drawn at the top of a window.
	 *
	 * Description: A menu bar drawn at the top of a window.
	 */
	class CLinuxMenuBar {
	public :
		CLinuxMenuBar() {}
		~CLinuxMenuBar() { Destroy(); }


		// == Functions.
		/**
		 * Creates the bar.
		 *
		 * \param _pdDisplay The display.
		 * \param _wParent The window that holds the bar.
		 * \param _pfFont The font (must outlive the bar).
		 * \param _vTitles The menu titles.
		 * \return Returns true if the bar was created.
		 */
		bool												Create( Display * _pdDisplay, Window _wParent, const CLinuxFont * _pfFont, const std::vector<std::string> &_vTitles );

		/**
		 * Destroys the bar.
		 */
		void												Destroy();

		/**
		 * Gets the height of the bar.
		 *
		 * \return Returns the height of the bar in pixels.
		 */
		int													Height() const;

		/**
		 * Gets the bar window.
		 *
		 * \return Returns the bar window.
		 */
		inline Window										Wnd() const { return m_wWindow; }

		/**
		 * Resizes the bar to the width of its parent.
		 *
		 * \param _iW The new width.
		 */
		void												SetWidth( int _iW );

		/**
		 * Shows or hides the bar.
		 *
		 * \param _bShow If true, the bar is shown.
		 */
		void												Show( bool _bShow );

		/**
		 * Draws the bar.
		 */
		void												Draw();

		/**
		 * Gets the title at a bar-relative X.
		 *
		 * \param _iX The X position.
		 * \return Returns the index of the title or -1.
		 */
		int													TitleAt( int _iX ) const;

		/**
		 * Runs the bar's menus, starting with a title, until a command is selected or the menus close.
		 *
		 * \param _iTitle The title to open first.
		 * \param _fItems Gets the items of a title.
		 * \param _fIdle Called while waiting (draws frames).
		 * \param _fOther Receives events for other windows.
		 * \return Returns the selected command ID or 0.
		 */
		uint32_t											Run( int _iTitle, const std::function<std::vector<LSN_MENU_ITEM> ( int )> &_fItems,
			const std::function<void ()> &_fIdle, const std::function<void ( XEvent & )> &_fOther );


	protected :
		// == Members.
		/** The display. */
		Display *											m_pdDisplay = nullptr;
		/** The bar window. */
		Window												m_wWindow = 0;
		/** The graphics context. */
		GC													m_gcGc = nullptr;
		/** The font. */
		const CLinuxFont *									m_pfFont = nullptr;
		/** The titles. */
		std::vector<std::string>							m_vTitles;
		/** The left of each title. */
		std::vector<int>									m_vTitleX;
		/** The width of each title. */
		std::vector<int>									m_vTitleW;
		/** The width of the bar. */
		int													m_iW = 1;
		/** The highlighted title or -1. */
		int													m_iHot = -1;
		/** Set while the bar is shown. */
		bool												m_bShown = true;
	};


	/**
	 * Class CLinuxAboutWindow
	 * \brief The About dialog (the Windows CAboutWindow, drawn with Xlib).
	 *
	 * Description: The About dialog:  the creator, the copyright, the link to the GitHub repository, and the credits and licenses of the
	 *	third-party code, data, and icons.
	 */
	class CLinuxAboutWindow {
	public :
		// == Functions.
		/**
		 * Shows the dialog and waits until it closes.
		 *
		 * \param _pdDisplay The display.
		 * \param _wParent The parent window.
		 * \param _fFont The font.
		 * \param _fIdle Called while waiting (draws frames).
		 * \param _fOther Receives events for other windows.
		 */
		static void											Show( Display * _pdDisplay, Window _wParent, const CLinuxFont &_fFont,
			const std::function<void ()> &_fIdle, const std::function<void ( XEvent & )> &_fOther );

		/**
		 * Opens a URL in the default browser (xdg-open).
		 *
		 * \param _pcUrl The URL.
		 */
		static void											OpenUrl( const char * _pcUrl );
	};

}	// namespace lsn

#endif	// #ifdef __linux__
