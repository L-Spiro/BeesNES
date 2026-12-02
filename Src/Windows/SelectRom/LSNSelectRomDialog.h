#ifdef LSN_USE_WINDOWS

/**
 * Copyright L. Spiro 2022
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The dialog for selecting a ROM file.
 */

#pragma once

#include <MainWindow/LSWMainWindow.h>

using namespace lsw;

namespace lsn {

	class CSelectRomDialog : public lsw::CMainWindow {
	public :
		CSelectRomDialog( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget = true, HMENU _hMenu = NULL, uint64_t _ui64Data = 0 );


		// == Functions.
		// WM_INITDIALOG.
		/**
		 * Handles WM_INITDIALOG:  fills the list with the ROMs to choose from.
		 *
		 * \return Returns the result of the base class.
		 */
		virtual LSW_HANDLED					InitDialog();

		// WM_COMMAND from control.
		/**
		 * Handles WM_COMMAND:  ends the dialog with the chosen ROM on a double-click or OK, or with no choice on Cancel.
		 *
		 * \param _wCtrlCode The notification code.
		 * \param _wId The ID of the control.
		 * \param _pwSrc The control.
		 * \return Returns LSW_H_HANDLED if the command was handled.
		 */
		virtual LSW_HANDLED					Command( WORD _wCtrlCode, WORD _wId, CWidget * _pwSrc );

		// WM_CLOSE.
		/**
		 * Handles WM_CLOSE:  ends the dialog with no choice.
		 *
		 * \return Returns LSW_H_HANDLED.
		 */
		virtual LSW_HANDLED					Close();

		// WM_GETMINMAXINFO.
		/**
		 * Handles WM_GETMINMAXINFO:  sets the minimum size of the dialog.
		 *
		 * \param _pmmiInfo The size information to fill.
		 * \return Returns LSW_H_HANDLED.
		 */
		virtual LSW_HANDLED					GetMinMaxInfo( MINMAXINFO * _pmmiInfo );


		// == Members.
	protected :
		const std::vector<std::u16string> *	m_pvFiles;
	};

}	// namespace lsn

#endif	// #ifdef LSN_USE_WINDOWS
