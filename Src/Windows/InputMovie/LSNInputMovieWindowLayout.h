#ifdef LSN_USE_WINDOWS

/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The layout for the Play Input Movie dialog.
 */

#pragma once

#include "../../LSNLSpiroNes.h"
#include "../../Movie/LSNInputMoviePlayer.h"
#include "../WinUtilities/LSNWinUtilities.h"

#include <Layout/LSWMenuLayout.h>
#include <Layout/LSWWidgetLayout.h>
#include <Widget/LSWWidget.h>

#include <string>

using namespace lsw;

namespace lsn {

	/**
	 * Class CInputMovieWindowLayout
	 * \brief The layout for the Play Input Movie dialog.
	 *
	 * Description: The layout for the Play Input Movie dialog.
	 */
	class CInputMovieWindowLayout {
	public :
		// == Types.
		/**
		 * Struct LSN_INPUT_MOVIE_DATA
		 * \brief The data passed to the Play Input Movie dialog.
		 *
		 * Description: The data passed to the Play Input Movie dialog.
		 */
		struct LSN_INPUT_MOVIE_DATA {
			LSN_INPUT_MOVIE_OPTIONS *						pimoOptions = nullptr;						/**< The playback options to edit.  They are changed only if the dialog is closed with Play. */
			std::wstring *									pwsPath = nullptr;							/**< The path of the movie.  It is changed only if the dialog is closed with Play. */
			std::wstring *									pwsFolder = nullptr;						/**< The folder in which Browse starts.  It is changed whenever a movie is chosen. */
			CInputMovie *									pimMovie = nullptr;							/**< Receives the loaded movie if the dialog is closed with Play. */
		};


		// == Functions.
		/**
		 * Creates the Play Input Movie dialog.
		 *
		 * \param _pwParent The parent of the dialog.
		 * \param _imoOptions The playback options to edit.  They are changed only if the dialog is closed with Play.
		 * \param _wsPath The path of the movie file.  It is changed only if the dialog is closed with Play.
		 * \param _wsFolder The folder in which Browse starts.  It is changed whenever a movie is chosen.
		 * \param _imMovie Receives the loaded movie if the dialog is closed with Play.
		 * \return Returns TRUE if the dialog was closed with Play.
		 */
		static BOOL											CreateInputMovieDialog( CWidget * _pwParent, LSN_INPUT_MOVIE_OPTIONS &_imoOptions, std::wstring &_wsPath, std::wstring &_wsFolder, CInputMovie &_imMovie );

		/**
		 * Gets the address of TASVideos' list of NES movies, each of which comes with its input file.
		 *
		 * \return Returns the address of TASVideos' list of NES movies.
		 */
		static const wchar_t *								TasVideosUrl() { return L"https://tasvideos.org/Movies-NES"; }


	protected :
		// == Members.
		/** The layout for the Play Input Movie window. */
		static LSW_WIDGET_LAYOUT							m_wlWindow[];
	};

}	// namespace lsn

#endif	// #ifdef LSN_USE_WINDOWS
