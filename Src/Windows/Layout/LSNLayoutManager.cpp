#ifdef LSN_USE_WINDOWS

/**
 * Copyright L. Spiro 2022
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The layout manager provides the classes for the windows defined in this project.
 */

#include "LSNLayoutManager.h"
#include "../About/LSNAboutWindow.h"
#include "../Audio/LSNAudioOptionsGeneralPage.h"
#include "../Audio/LSNAudioOptionsRecordingPage.h"
#include "../Audio/LSNAudioOptionsWindow.h"
#include "../Cheats/LSNCheatEditWindow.h"
#include "../Cheats/LSNCheatsWindow.h"
#include "../Input/LSNControllerSetupWindow.h"
#include "../InputMovie/LSNInputMovieWindow.h"
#include "../Input/LSNInputConfigurePage.h"
#include "../Input/LSNInputWindow.h"
#include "../Input/LSNStdControllerPage.h"
#include "../Input/LSNTurboConfigWindow.h"
#include "../MainWindow/LSNMainWindow.h"
#include "../Patch/LSNPatchWindowBottomPage.h"
#include "../Patch/LSNPatchWindow.h"
#include "../Patch/LSNPatchWindowTopPage.h"
#include "../SelectRom/LSNSelectRomDialog.h"
#include "../VideoOptions/LSNPaletteDisplay.h"
#include "../VideoOptions/LSNVideoOptionsPage.h"
#include "../VideoOptions/LSNVideoOptionsSettingsPage.h"
#include "../VideoOptions/LSNVideoOptionsWindow.h"
#include "../VideoRecording/LSNVideoRecordingWindow.h"
#include "../WavEditor/LSNWavEditorFileSettingsPage.h"
#include "../WavEditor/LSNWavEditorFilesPage.h"
#include "../WavEditor/LSNWavEditorFindLoopsWindow.h"
#include "../WavEditor/LSNWavEditorOutputPage.h"
#include "../WavEditor/LSNWavEditorSequencingPage.h"
#include "../WavEditor/LSNWavEditorWindow.h"


namespace lsn {

	// == Functions.
	// Creates a class based on its type.
	/**
	 * Creates a widget of the class given by its layout.
	 *
	 * \param _wlLayout The layout of the widget.
	 * \param _pwParent The parent widget.
	 * \param _bCreateWidget True to create the window of the widget.
	 * \param _hMenu The menu of the widget.
	 * \param _ui64Data Data passed to the widget.
	 * \return Returns the widget.
	 */
	CWidget * CLayoutManager::CreateWidget( const LSW_WIDGET_LAYOUT &_wlLayout, CWidget * _pwParent, bool _bCreateWidget, HMENU _hMenu, uint64_t _ui64Data ) {
		switch ( _wlLayout.ltType ) {
			case LSN_LT_MAIN_WINDOW : {
				return new CMainWindow( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_SELECT_ROM_DIALOG : {
				return new CSelectRomDialog( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_ABOUT_DIALOG : {
				return new CAboutWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_INPUT_DIALOG : {
				return new CInputWindow( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_GLOBAL_INPUT_PAGE : {
				return new CInputConfigurePage<true>( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_PER_GAME_INPUT_PAGE : {
				return new CInputConfigurePage<false>( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_CONTROLLER_SETUP_DIALOG : {
				return new CControllerSetupWindow( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_STD_CONTROLLER_PAGE : {
				return new CStdControllerPage( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}

			case LSN_LT_AUDIO_OPTIONS_DIALOG : {
				return new CAudioOptionsWindow( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_AUDIO_OPTIONS_GLOBAL_PAGE : {
				return new CAudioOptionsGeneralPage<true>( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_AUDIO_OPTIONS_PERGAME_PAGE : {
				return new CAudioOptionsGeneralPage<false>( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_AUDIO_OPTIONS_RECORDING_PAGE : {
				return new CAudioOptionsRecordingPage( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}

			case LSN_LT_PATCH_DIALOG : {
				return new CPatchWindow( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_PATCH_PAGE_TOP : {
				return new CPatchWindowTopPage( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_PATCH_PAGE_BOTTOM : {
				return new CPatchWindowBottomPage( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}

			case LSN_LT_WAV_EDITOR_WINDOW : {
				return new CWavEditorWindow( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_WAV_EDITOR_FILES : {
				return new CWavEditorFilesPage( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_WAV_EDITOR_SEQUENCING : {
				return new CWavEditorSequencingPage( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_WAV_EDITOR_FILE_SETTINGS : {
				return new CWavEditorFileSettingsPage( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_WAV_EDITOR_OUTPUT : {
				return new CWavEditorOutputPage( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );;
			}
			case LSN_LT_WAV_EDITOR_FIND_LOOPS_DIALOG : {
				return new CWavEditorFindLoopsWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data );
			}

			case LSN_LT_CHEATS : {
				return new CCheatsWindow( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );;
			}
			case LSN_LT_CHEAT_EDIT : {
				return new CCheatEditWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_TURBO_CONFIG_DIALOG : {
				return new CTurboConfigWindow( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data );
			}

			case LSN_LT_VIDEO_RECORDING_DIALOG : {
				return new CVideoRecordingWindow( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_INPUT_MOVIE_DIALOG : {
				return new CInputMovieWindow( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}

			case LSN_LT_VIDEO_OPTIONS_DIALOG : {
				return new CVideoOptionsWindow( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_VIDEO_OPTIONS_SETTINGS_PAGE : {
				return new CVideoOptionsSettingsPage( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_VIDEO_OPTIONS_FIELD_PAGE : {
				return new CVideoOptionsPage( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
			case LSN_LT_PALETTE_DISPLAY : {
				return new CPaletteDisplay( _wlLayout, _pwParent,  _bCreateWidget, _hMenu, _ui64Data );
			}
		}
		return lsw::CLayoutManager::CreateWidget( _wlLayout, _pwParent, _bCreateWidget, _hMenu, _ui64Data );
	}

}	// namespace lsn

#endif	// #ifdef LSN_USE_WINDOWS
