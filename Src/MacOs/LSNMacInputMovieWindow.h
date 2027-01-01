#pragma once

#ifdef __APPLE__

#include "../Movie/LSNInputMovie.h"
#include "../Movie/LSNInputMoviePlayer.h"

#include <string>

namespace lsn {

	/**
	 * Class CMacInputMovieDialog
	 * \brief The Play Input Movie dialog on macOS.
	 *
	 * Description: The Play Input Movie dialog on macOS:  chooses an input-playback file (FCEUX .fm2, FCE Ultra .fcm, BizHawk .bk2, or
	 *	Mesen .mmo), shows what it is, and sets how it is played.
	 */
	class CMacInputMovieDialog {
	public :
		/**
		 * Shows the Play Input Movie dialog (modal).
		 *
		 * \param _imoOptions The playback options to edit.  They are changed only if Play is pressed.
		 * \param _sPath The UTF-8 path of the movie.  It is changed only if Play is pressed.
		 * \param _sFolder The UTF-8 folder in which Browse starts.  It is changed whenever a movie is chosen.
		 * \param _imMovie Receives the loaded movie if Play is pressed.
		 * \return Returns true if Play was pressed.
		 */
		static bool												Show( LSN_INPUT_MOVIE_OPTIONS &_imoOptions, std::string &_sPath, std::string &_sFolder, CInputMovie &_imMovie );
	};

}

#endif
