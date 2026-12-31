#ifdef LSN_USE_WINDOWS

/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The Play Input Movie dialog.
 */

#pragma once

#include "../../LSNLSpiroNes.h"
#include "LSNInputMovieWindowLayout.h"

#include <MainWindow/LSWMainWindow.h>

#include <string>


namespace lsn {

	/**
	 * Class CInputMovieWindow
	 * \brief The Play Input Movie dialog.
	 *
	 * Description: The Play Input Movie dialog:  chooses an input-playback file (FCEUX .fm2, FCE Ultra .fcm, BizHawk .bk2, or Mesen .mmo), shows what it
	 *	is, and sets how it is played (from power-on with a RAM pattern or from the current frame, an input offset, and whether to record
	 *	a video of it).
	 */
	class CInputMovieWindow : public lsw::CMainWindow {
	public :
		CInputMovieWindow( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Functions.
		/**
		 * The WM_INITDIALOG handler.
		 *
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED									InitDialog();

		/**
		 * The WM_CLOSE handler.
		 *
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED									Close();

		/**
		 * Handles the WM_COMMAND message.
		 *
		 * \param _wCtrlCode 0 = from menu, 1 = from accelerator, otherwise it is a Control-defined notification code.
		 * \param _wId The ID of the control if _wCtrlCode is not 0 or 1.
		 * \param _pwSrc The source control if _wCtrlCode is not 0 or 1.
		 * \return Returns an LSW_HANDLED code.
		 */
		virtual LSW_HANDLED									Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc );

		/**
		 * Handles WM_COMMAND from a menu.
		 *
		 * \param _wId The menu command identifier.
		 * \return Returns a LSW_HANDLED code.
		 */
		virtual LSW_HANDLED									MenuCommand( WORD _wId );

		/**
		 * Gets the message for a movie that failed to load.
		 *
		 * \param _eError The error.
		 * \return Returns the message.
		 */
		static const wchar_t *								ErrorText( CInputMovie::LSN_ERRORS _eError );


	protected :
		// == Types.
		/** The layout. */
		typedef CWinUtilities								Layout;
		/** The base class. */
		typedef lsw::CMainWindow							Parent;


		// == Members.
		/** The data passed to the dialog. */
		CInputMovieWindowLayout::LSN_INPUT_MOVIE_DATA *		m_pimdData;
		/** The loaded movie. */
		CInputMovie											m_imMovie;
		/** The path of the loaded movie. */
		std::wstring										m_wsLoaded;
		/** The result of loading m_wsLoaded. */
		CInputMovie::LSN_ERRORS								m_eLoadError = CInputMovie::LSN_E_NO_FRAMES;
		/** Set while controls are being changed by the dialog itself. */
		bool												m_bUpdating = false;


		// == Functions.
		/**
		 * Loads a movie and shows what it is (or why it could not be loaded).
		 *
		 * \param _wsPath The path of the movie.
		 * \param _bApplyDefaults If true, the RAM pattern of the emulator that made the movie is selected.
		 */
		void												LoadMovie( const std::wstring &_wsPath, bool _bApplyDefaults );

		/**
		 * Asks for a movie file.
		 */
		void												Browse();

		/**
		 * Enables and disables controls according to the choices.
		 */
		void												Update();

		/**
		 * Verifies the choices, copies them to the options, and closes the dialog.  If a choice is invalid, the error is shown instead.
		 */
		void												SaveAndClose();

		/**
		 * Gets the parameter of the selected item of a combo box.
		 *
		 * \param _wId The ID of the combo box.
		 * \param _lpDefault The value to return if nothing is selected.
		 * \return Returns the parameter of the selected item.
		 */
		LPARAM												ComboValue( WORD _wId, LPARAM _lpDefault ) const;

		/**
		 * Gets the text of a control.
		 *
		 * \param _wId The ID of the control.
		 * \return Returns the text of the control.
		 */
		std::wstring										Text( WORD _wId ) const;

		/**
		 * Sets the text of a control without reacting to its change notification.
		 *
		 * \param _wId The ID of the control.
		 * \param _wsText The text to set.
		 */
		void												SetText( WORD _wId, const std::wstring &_wsText );

		/**
		 * Shows an error and moves the focus to the control at fault.
		 *
		 * \param _pwcText The error.
		 * \param _wId The ID of the control at fault, or 0.
		 */
		void												Error( const wchar_t * _pwcText, WORD _wId );

		/**
		 * Converts a RAM pattern to text (hexadecimal bytes separated by spaces).
		 *
		 * \param _vPattern The pattern.
		 * \return Returns the text.
		 */
		static std::wstring									PatternText( const std::vector<uint8_t> &_vPattern );
	};

}	// namespace lsn

#endif	// #ifdef LSN_USE_WINDOWS
