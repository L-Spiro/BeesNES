/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The UTF-8 user-interface text and menu layouts shared by the macOS and Linux front ends (English, from
 *	LSNLocalization_en_us.h, which GCC cannot compile).
 */


#pragma once

#include "../Filters/LSNFilterBase.h"

namespace lsn {

	/**
	 * Class CPortableStrings
	 * \brief The UTF-8 user-interface text and menu layouts shared by the macOS and Linux front ends.
	 *
	 * Description: The UTF-8 user-interface text and menu layouts shared by the macOS and Linux front ends (English, from
	 *	LSNLocalization_en_us.h, which GCC cannot compile).
	 */
	class CPortableStrings {
	public :
		// == Types.
		/** A Video Size menu item. */
		struct LSN_SIZE_ITEM {
			double											dScale;								/**< The scale. */
			const char *									pcText;								/**< The menu text. */
		};

		/** A Video Filter menu item. */
		struct LSN_FILTER_ITEM {
			CFilterBase::LSN_FILTERS						fFilter;							/**< The filter. */
			const char *									pcText;								/**< The menu text. */
			bool											bSeparatorBefore;					/**< If true, a separator comes before the item. */
		};


		// == Members.
		/** The Video Size menu (LSN_SET_SCALE() on Windows). */
		static constexpr LSN_SIZE_ITEM						m_siSizes[] = {
			{ 1.0, "1×" },
			{ 1.75, "1.75×" },
			{ 2.0, "2×" },
			{ 3.0, "3×" },
			{ 3.5, "3.5×" },
			{ 4.0, "4×" },
			{ 5.0, "5×" },
			{ 5.25, "5.25×" },
			{ 6.0, "6×" },
			{ 7.0, "7×" },
			{ 8.0, "8×" },
			{ 8.75, "8.75×" },
			{ 9.0, "9×" },
			{ 10.0, "10×" },
			{ 10.5, "10.5×" },
		};

		/** The Video Filter menu (the software part of m_miVideoFilterMenu on Windows). */
		static constexpr LSN_FILTER_ITEM					m_fiFilters[] = {
			{ CFilterBase::LSN_F_INDEXED,					"Palette (Software)",												false },
			{ CFilterBase::LSN_F_NTSC_BLARGG,				"NTSC-M (Nintendo Entertainment System®) (Blargg)",			true },
			{ CFilterBase::LSN_F_NTSC_LSPIRO,				"NTSC-M (Nintendo Entertainment System®) (L. Spiro)",			true },
			{ CFilterBase::LSN_F_PAL_LSPIRO,				"PAL-I (PAL-A Nintendo Entertainment System®) (L. Spiro)",		false },
			{ CFilterBase::LSN_F_DENDY_LSPIRO,				"PAL-D/K (Dendy Famiclone) (L. Spiro)",								false },
			{ CFilterBase::LSN_F_PALM_LSPIRO,				"PAL-M (Brazil Famiclone) (L. Spiro)",								false },
			{ CFilterBase::LSN_F_PALN_LSPIRO,				"PAL-N (Argentina Famiclone) (L. Spiro)",							false },
			{ CFilterBase::LSN_F_NTSC_CRT_FULL,				"NTSC-M (Nintendo Entertainment System®) (LMP88959)",			true },
			{ CFilterBase::LSN_F_PAL_CRT_FULL,				"PAL-I (PAL-A Nintendo Entertainment System®) (LMP88959)",		false },
			{ CFilterBase::LSN_F_DENDY_CRT_FULL,			"PAL-D/K (Dendy Famiclone) (LMP88959)",								false },
			{ CFilterBase::LSN_F_AUTO_CRT_FULL,				"NTSC/PAL Auto (LMP88959)",											true },
			{ CFilterBase::LSN_F_AUTO_LSPIRO,				"NTSC/PAL Auto (L. Spiro)",											false },
		};

#ifdef LSN_VULKAN1
		static constexpr LSN_FILTER_ITEM					m_fiVulkanFilters[] = {
			{ CFilterBase::LSN_F_INDEXED_VULKAN1,			"Palette (Vulkan® 1)",												false },
			{ CFilterBase::LSN_F_NTSC_BLARGG_VULKAN1,		"NTSC-M (Nintendo Entertainment System®) (Blargg) (Vulkan® 1)",	true },
			{ CFilterBase::LSN_F_NTSC_J_BLARGG_VULKAN1,		"NTSC-J (Famicom®) (Blargg) (Vulkan® 1)",							false },
			{ CFilterBase::LSN_F_LSPIRONTSC_VULKAN1,		"NTSC-M (Nintendo Entertainment System®) (L. Spiro) (Vulkan® 1)",	true },
			{ CFilterBase::LSN_F_LSPIRONTSC_J_VULKAN1,		"NTSC-J (Famicom®) (L. Spiro) (Vulkan® 1)",							false },
			{ CFilterBase::LSN_F_LSPIROPAL_VULKAN1,			"PAL-I (PAL-A Nintendo Entertainment System®) (L. Spiro) (Vulkan® 1)",	false },
			{ CFilterBase::LSN_F_LSPIRODENDY_VULKAN1,		"PAL-D/K (Dendy Famiclone) (L. Spiro) (Vulkan® 1)",				false },
			{ CFilterBase::LSN_F_LSPIROPALM_VULKAN1,		"PAL-M (Brazil Famiclone) (L. Spiro) (Vulkan® 1)",					false },
			{ CFilterBase::LSN_F_LSPIROPALN_VULKAN1,		"PAL-N (Argentina Famiclone) (L. Spiro) (Vulkan® 1)",				false },
			{ CFilterBase::LSN_F_NTSC_CRT_FULL_VULKAN1,		"NTSC-M (Nintendo Entertainment System®) (LMP88959) (Vulkan® 1)",	true },
			{ CFilterBase::LSN_F_NTSC_J_CRT_FULL_VULKAN1,	"NTSC-J (Famicom®) (LMP88959) (Vulkan® 1)",							false },
			{ CFilterBase::LSN_F_PAL_CRT_FULL_VULKAN1,		"PAL-I (PAL-A Nintendo Entertainment System®) (LMP88959) (Vulkan® 1)",	false },
			{ CFilterBase::LSN_F_DENDY_CRT_FULL_VULKAN1,	"PAL-D/K (Dendy Famiclone) (LMP88959) (Vulkan® 1)",				false },
			{ CFilterBase::LSN_F_AUTO_CRT_FULL_VULKAN1,		"NTSC/PAL Auto (LMP88959) (Vulkan® 1)",							true },
			{ CFilterBase::LSN_F_LSPIRO_AUTO_VULKAN1,		"NTSC/PAL Auto (L. Spiro) (Vulkan® 1)",							false },
		};
		static constexpr const char *						m_pcVulkan = "Vulkan® 1";
#endif

		static constexpr const char *						m_pcGame = "Game";
		static constexpr const char *						m_pcPause = "Pause";
		static constexpr const char *						m_pcUnpause = "Unpause";
		static constexpr const char *						m_pcReset = "Reset";
		static constexpr const char *						m_pcPowerCycle = "Power Cycle";
		static constexpr const char *						m_pcReloadRom = "Reload ROM";
		static constexpr const char *						m_pcPowerOff = "Power Off";

		// Menus.
		/** LSN__FILE. */
		static constexpr const char *						m_pcFile = "File";
		/** LSN_OPEN__ROM. */
		static constexpr const char *						m_pcOpenRom = "Open ROM…";
		/** LSN_OPEN_REC_ENT. */
		static constexpr const char *						m_pcOpenRecent = "Open Recent";
		/** Clears the recent-files list. */
		static constexpr const char *						m_pcClearRecent = "Clear Menu";
		/** LSN__OPTIONS. */
		static constexpr const char *						m_pcOptions = "Options";
		/** LSN_VIDEO_SIZE. */
		static constexpr const char *						m_pcVideoSize = "Video Size";
		/** LSN_FULL_SCREEN. */
		static constexpr const char *						m_pcFullScreen = "Full Screen";
		/** LSN_VIDEO_FILTER. */
		static constexpr const char *						m_pcVideoFilter = "Video Filter";
		/** LSN__HELP. */
		static constexpr const char *						m_pcHelp = "Help";
		/** LSN_STR__ABOUT. */
		static constexpr const char *						m_pcAboutMenu = "About BeesNES…";
		/** Quits. */
		static constexpr const char *						m_pcQuit = "Quit BeesNES";

		// The About dialog.
		/** LSN_STR_ABOUT_BEESNES. */
		static constexpr const char *						m_pcAboutBeesNes = "About BeesNES";
		/** LSN_STR_ABOUT_TITLE. */
		static constexpr const char *						m_pcAboutTitle = "BeesNES";
		/** LSN_STR_ABOUT_DESC. */
		static constexpr const char *						m_pcAboutDesc = "A sub-cycle–accurate Nintendo Entertainment System emulator.";
		/** LSN_STR_ABOUT_CREATOR. */
		static constexpr const char *						m_pcAboutCreator = "Created by Shawn (L. Spiro) Wilcoxen.";
		/** LSN_STR_ABOUT_COPYRIGHT. */
		static constexpr const char *						m_pcAboutCopyright = "Copyright © 2020–2026 Shawn (L. Spiro) Wilcoxen.  Released under the MIT License.";
		/** LSN_STR_ABOUT_CREDITS. */
		static constexpr const char *						m_pcAboutCredits = "Credits and Licenses";
		/** LSN_STR_ABOUT_ICONS8. */
		static constexpr const char *						m_pcAboutIcons8 = "Icons by Icons8";
		/** LSN_OK. */
		static constexpr const char *						m_pcOk = "OK";
		/** The URL of the BeesNES repository. */
		static constexpr const char *						m_pcGitHubUrl = "https://github.com/L-Spiro/BeesNES";
		/** The URL of Icons8 (its license asks for a visible link in the About section of desktop applications). */
		static constexpr const char *						m_pcIcons8Url = "https://icons8.com";
		/** The notices of the third-party code and data (as CAboutWindow::InitDialog(); names and licenses are not translated). */
		static constexpr const char *						m_pcAboutCreditsText =
			"Icons by Icons8 (https://icons8.com), used under the Icons8 free license.\n"
			"\n"
			"nes_ntsc 0.2.2 (the Blargg NTSC filter), Copyright (C) 2006 Shay Green (blargg).  Used under the GNU Lesser "
				"General Public License, version 2.1.\n"
			"\n"
			"NTSC/CRT and PAL/CRT (the LMP88959 filters) by EMMIR, 2018-2023.\n"
			"\n"
			"palgen-persune, Copyright 2023 Persune.  Used under the MIT No Attribution license.\n"
			"\n"
			"miniz by Rich Geldreich.  Released into the public domain (the Unlicense).\n"
			"\n"
			"OpenAL Soft.  Used under the GNU Lesser General Public License.\n"
			"\n"
			"The ROM database is nes20db, the NES 2.0 XML database by NewRisingSun.\n"
			"\n"
			"CRT and decoder-chip color data:  ChthonVII (gamutthingy), patchy68k, PlainOldPants, Keith Raney, and DariusG.\n";
	};

}	// namespace lsn
