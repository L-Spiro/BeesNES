/**
 * Copyright L. Spiro 2023
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Emulator options.
 */


#pragma once

#include "../LSNLSpiroNes.h"
#include "../Audio/LSNAudioOptions.h"
#include "../Filters/LSNFilterBase.h"
#include "../OS/LSNOs.h"
#include "../Wav/LSNWavFile.h"
#include "LSNInputOptions.h"
#include "LSNPaletteOptions.h"
#include "LSNVideoExportOptions.h"
#include "LSNVideoFilterOptions.h"
#include "LSNWavEditorWindowOptions.h"



namespace lsn {

	/**
	 * Struct LSN_OPTIONS
	 * \brief Emulator options.
	 *
	 * Description: Emulator options.
	 */
	struct LSN_OPTIONS {
		// == Settings.
		LSN_INPUT_OPTIONS									ioGlobalInputOptions;										/**< Global input options. */
		LSN_INPUT_OPTIONS									ioThisGameInputOptions;										/**< This game's input options. */

		LSN_AUDIO_OPTIONS									aoGlobalAudioOptions;										/**< Global audio options. */
		LSN_AUDIO_OPTIONS									aoThisGameAudioOptions;										/**< This game's audio options. */
		CWavFile::LSN_STREAM_TO_FILE_OPTIONS				stfStreamOptionsRaw;										/**< Raw capture. */
		CWavFile::LSN_STREAM_TO_FILE_OPTIONS				stfStreamOptionsOutCapture;									/**< Output capture. */

		LSN_PALETTE_OPTIONS									poGlobalPalettes[LSN_PM_CONSOLE_TOTAL];						/**< Global palette options. */
		LSN_PALETTE_OPTIONS									poThisGamePalette[LSN_PM_CONSOLE_TOTAL];					/**< This game's palette options. */

		LSN_VIDEO_FILTER_OPTIONS							vfoGlobalFilters;											/**< Global filter settings (for every region). */
		LSN_VIDEO_FILTER_OPTIONS							vfoThisGameFilters;											/**< This game's filter settings (for every region; each region's bUseGlobal selects the global settings instead). */
		LSN_HOST_DISPLAY_OPTIONS							hdoHostDisplay;												/**< The settings of the host machine's display (global only). */

		LSN_WAV_EDITOR_WINDOW_OPTIONS						wewoWavEditorWindow;										/**< Settings related to the WAV Editor window/UI. */

		LSN_VIDEO_EXPORT_OPTIONS							veoVideoExport;												/**< Video-export settings. */

#ifdef _WIN32
		WINDOWPLACEMENT										wpMainWindowPlacement = { 0 };								/**< The main window's placement. */
#endif	// #ifdef LSN_WINDOWS

		std::wstring										wsInRomInitPath;											/**< The initial directory for the input ROM. */
		std::wstring										wsOutRomInitPath;											/**< The initial directory for the output ROM. */
		std::wstring										wsPatchInitPath;											/**< The initial directory for the patch file. */
		std::wstring										wsDefaultRomPath;											/**< The normal path to ROM files. */
		std::wstring										wsRawAudioPath;												/**< The directory where the last raw audio file was made. */
		std::wstring										wsOutAudioPath;												/**< The directory where the last output-capture audio file was made. */
		std::wstring										wsPatchOutFolder;											/**< The Patcher output folder. */
		std::wstring										wsInputMovieFolder;											/**< The folder from which the last input-playback file was chosen. */
		std::wstring										wsPaletteFolder;											/**< The folder from which the last palette file was chosen. */
		std::vector<std::wstring>							vRawStartHistory;											/**< The history of raw start-condition parameters. */
		std::vector<std::wstring>							vRawEndHistory;												/**< The history of raw end-condition parameters. */
		std::vector<std::wstring>							vOutStartHistory;											/**< The history of output-capture start-condition parameters. */
		std::vector<std::wstring>							vOutEndHistory;												/**< The history of output-capture end-condition parameters. */

		LSN_PPU_METRICS										pmRegion = LSN_PPU_METRICS::LSN_PM_UNKNOWN;					/**< The region to use. */
		CFilterBase::LSN_FILTERS							fFilter =													/**< The current filter ID. */
#if defined( LSN_DX12 )
																CFilterBase::LSN_F_LSPIRO_AUTO_DX12;
#elif defined( LSN_DX9 )
																CFilterBase::LSN_F_LSPIRO_AUTO_DX9;
#elif defined( LSN_VULKAN1 )
																CFilterBase::LSN_F_LSPIRO_AUTO_VULKAN1;
#else
																CFilterBase::LSN_F_AUTO_CRT_FULL;
#endif	// #ifdef LSN_DX9


		// == Inputs to Dialogs.
		double												dApuHz;
		uint32_t											ui16AudioOptionsTab = 0;									/**< Which tab was active when the audio options dialog closed? */
		
	};

}	// namespace lsn
