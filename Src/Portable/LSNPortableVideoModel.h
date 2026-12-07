#pragma once

#include "../LSNLSpiroNes.h"
#include "../Filters/LSNNesPalette.h"
#include "../Options/LSNOptions.h"
#include "../Options/LSNVideoOptionsFields.h"

#include <memory>
#include <string>
#include <vector>

namespace lsn {

	class CPortableEmulator;

	/**
	 * Class CVideoOptionsModel
	 * \brief The platform-independent logic of the Video Options dialog:
	 *
	 * Description: The platform-independent logic of the Video Options dialog: its pages (host, filters, and palettes), their fields, and
	 *	the backups used by Cancel.
	 */
	class CVideoOptionsModel {
	public :
		/** The results of choosing an entry of a combo box. */
		enum LSN_COMBO_RESULT {
			LSN_CR_NONE,		/**< Nothing changed. */
			LSN_CR_CHANGED,		/**< The value changed. */
			LSN_CR_FROM_FILE,	/**< The entry asks for a palette file (the front end shows a file dialog). */
		};

		/**
		 * Struct LSN_GROUP
		 * \brief A group box of a page.
		 *
		 * Description: A group box of a page.
		 */
		struct LSN_GROUP {
			std::string											sLabel;				/**< The UTF-8 title of the group box. */
			std::vector<CVideoOptionsFields::LSN_VIDEO_FIELD>	vFields;			/**< The fields in the group box. */
			bool												bDefaults = false;	/**< Whether the group box has a Defaults button. */
		};

		/**
		 * Struct LSN_PAGE
		 * \brief A page of the dialog.
		 *
		 * Description: A page of the dialog.
		 */
		struct LSN_PAGE {
			CVideoOptionsFields::LSN_VIDEO_PAGE_KIND			vpkKind = CVideoOptionsFields::LSN_VPK_HOST;	/**< The kind of page. */
			bool												bGlobal = true;									/**< Whether the page edits the global (rather than per-game) settings. */
			std::string											sName;											/**< The UTF-8 name of the page. */
			std::vector<LSN_GROUP>								vLeft;											/**< The group boxes of the left column. */
			std::vector<LSN_GROUP>								vRight;											/**< The group boxes of the right column. */
			std::vector<LSN_PPU_METRICS>						vPresets;										/**< The regions the preset combo box offers. */
			LSN_PPU_METRICS										pmRegion = LSN_PM_NTSC_M;						/**< The region of the page (palette pages). */
		};

		/**
		 * Builds the pages of the Video window (Host Machine, then global and per-game pages of each kind) and backs up the options so that
		 *	Cancel() can restore them.
		 *
		 * \param _ppeEmu The emulator whose options are edited.
		 */
		void													Init( CPortableEmulator * _ppeEmu );

		/**
		 * Gets the number of pages.
		 *
		 * \return Returns the number of pages.
		 */
		inline size_t											PageCount() const { return m_vPages.size(); }

		/**
		 * Gets a page.
		 *
		 * \param _sPage The page index.
		 * \return Returns the page.
		 */
		inline const LSN_PAGE &									Page( size_t _sPage ) const { return m_vPages[_sPage]; }

		/**
		 * Gets the number of kinds of settings pages (palette and each filter).
		 *
		 * \return Returns the number of kinds.
		 */
		static size_t											KindCount();

		/**
		 * Gets the index of a settings page.
		 *
		 * \param _bGlobal True for the global page, false for the per-game page.
		 * \param _sKind The kind of page (0 to KindCount() - 1).
		 * \return Returns the page index.
		 */
		static size_t											SettingsPage( bool _bGlobal, size_t _sKind );

		/**
		 * Gets the kind of page that matches the current filter and region, to show first.
		 *
		 * \return Returns the kind of page.
		 */
		size_t													StartKind() const;

		/**
		 * Determines whether a ROM is loaded (so that per-game settings can be used).
		 *
		 * \return Returns true if per-game settings are available.
		 */
		inline bool												PerGameAvailable() const { return m_bPerGameAvailable; }

		/**
		 * Determines whether the loaded ROM uses per-game video settings.
		 *
		 * \return Returns true if any region uses per-game settings.
		 */
		bool													PerGameInUse() const;

		/**
		 * Sets whether the loaded ROM uses per-game video settings (for every region and palette).
		 *
		 * \param _bPerGame True to use per-game settings.
		 */
		void													SetPerGame( bool _bPerGame );

		/**
		 * Determines whether a page can be edited:  global pages and the Host Machine page always, per-game pages only while per-game
		 *	settings are in use.
		 *
		 * \param _sPage The page index.
		 * \return Returns true if the page can be edited.
		 */
		bool													CanEdit( size_t _sPage ) const;

		/**
		 * Determines whether a field of a page can be edited.
		 *
		 * \param _sPage The page index.
		 * \param _vfField The field.
		 * \return Returns true if the field can be edited.
		 */
		bool													Editable( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const;

		/**
		 * Gets the names of the regions a page can show.
		 *
		 * \param _sPage The page index.
		 * \return Returns the UTF-8 names of the regions.
		 */
		std::vector<std::string>								RegionNames( size_t _sPage ) const;

		/**
		 * Gets the index of the region a page shows.
		 *
		 * \param _sPage The page index.
		 * \return Returns the index in RegionNames(), or -1.
		 */
		int														RegionIndex( size_t _sPage ) const;

		/**
		 * Sets the region a page shows.
		 *
		 * \param _sPage The page index.
		 * \param _iIdx The index in RegionNames().
		 */
		void													SetRegion( size_t _sPage, int _iIdx );

		/**
		 * Gets the label of a field.
		 *
		 * \param _sPage The page index.
		 * \param _vfField The field.
		 * \return Returns the UTF-8 label.
		 */
		std::string												Label( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const;

		/**
		 * Gets the tool tip (or Host Machine description) of a field.
		 *
		 * \param _vfField The field.
		 * \return Returns the UTF-8 tool tip, or an empty string.
		 */
		static std::string										ToolTip( CVideoOptionsFields::LSN_VIDEO_FIELD _vfField );

		/**
		 * Gets the entries of a combo-box field.
		 *
		 * \param _sPage The page index.
		 * \param _vfField The field.
		 * \return Returns the UTF-8 entries.
		 */
		std::vector<std::string>								Choices( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const;

		/**
		 * Gets the selected entry of a combo-box field.
		 *
		 * \param _sPage The page index.
		 * \param _vfField The field.
		 * \return Returns the index of the selected entry, or -1.
		 */
		int														ChoiceIndex( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const;

		/**
		 * Selects an entry of a combo-box field and applies the options.
		 *
		 * \param _sPage The page index.
		 * \param _vfField The field.
		 * \param _iIdx The index of the entry.
		 * \return Returns LSN_CR_FROM_FILE if the entry asks for a palette file, LSN_CR_CHANGED if the value changed, otherwise
		 *	LSN_CR_NONE.
		 */
		LSN_COMBO_RESULT										SetChoice( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField, int _iIdx );

		/**
		 * Gets the state of a check-box field.
		 *
		 * \param _sPage The page index.
		 * \param _vfField The field.
		 * \return Returns true if the check box is checked.
		 */
		bool													Checked( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const;

		/**
		 * Sets the state of a check-box field and applies the options.
		 *
		 * \param _sPage The page index.
		 * \param _vfField The field.
		 * \param _bChecked True to check the check box.
		 */
		void													SetChecked( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField, bool _bChecked );

		/**
		 * Gets the text of an edit field.
		 *
		 * \param _sPage The page index.
		 * \param _vfField The field.
		 * \return Returns the UTF-8 text.
		 */
		std::string												Text( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const;

		/**
		 * Sets the value of an edit field from text and applies the options if the text is valid.  A text field
		 *	(CVideoOptionsFields::LSN_VFT_TEXT) keeps its text even when it is not valid.
		 *
		 * \param _sPage The page index.
		 * \param _vfField The field.
		 * \param _sText The UTF-8 text.
		 * \return Returns true if the text was valid.
		 */
		bool													SetText( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField, const std::string &_sText );

		/**
		 * Gets the text of the label beside a text field (CVideoOptionsFields::LSN_VFT_TEXT):  the result of its expression.
		 *
		 * \param _sPage The page index.
		 * \param _vfField The field.
		 * \return Returns the UTF-8 text (with a "\n" between lines).
		 */
		std::string												ResultText( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const;

		/**
		 * Restores the default values of a page and applies the options.
		 *
		 * \param _sPage The page index.
		 */
		void													RestoreDefaults( size_t _sPage );

		/**
		 * Restores the default values of the convolution group of a page and applies the options.
		 *
		 * \param _sPage The page index.
		 */
		void													RestoreConvolutionDefaults( size_t _sPage );

		/**
		 * Gets the folder in which to start browsing for a palette file.
		 *
		 * \param _sPage The page index.
		 * \return Returns the UTF-8 folder.
		 */
		std::string												PaletteFolder( size_t _sPage ) const;

		/**
		 * Sets the palette file of a page and applies the options.
		 *
		 * \param _sPage The page index.
		 * \param _sPath The UTF-8 path of the palette file.
		 */
		void													SetPaletteFile( size_t _sPage, const std::string &_sPath );

		/**
		 * Gets the colors of the palette of a page for the preview, as the selected filter would show them.
		 *
		 * \param _sPage The page index.
		 * \return Returns the colors as 0xAARRGGBB, or nothing if there is no palette.
		 */
		std::vector<uint32_t>									PaletteColors( size_t _sPage );

		/**
		 * Determines whether the palette preview shows the index of each color.
		 *
		 * \param _sPage The page index.
		 * \return Returns true if the indices are shown.
		 */
		bool													ShowIndices( size_t _sPage ) const;

		/**
		 * Restores the options backed up by Init() and applies them.
		 */
		void													Cancel();

		/**
		 * Converts a wide string to UTF-8.
		 *
		 * \param _pwcText The string to convert.
		 * \return Returns the UTF-8 string, or an empty string on failure.
		 */
		static std::string										ToUtf8( const wchar_t * _pwcText );

		/**
		 * Determines whether a field is laid out as a row (anything but the palette display).
		 *
		 * \param _vfField The field.
		 * \return Returns true if the field is a row.
		 */
		static bool												IsRow( CVideoOptionsFields::LSN_VIDEO_FIELD _vfField );

	protected :
		CPortableEmulator *										m_ppeEmu = nullptr;				/**< The emulator. */
		std::vector<LSN_PAGE>									m_vPages;						/**< The pages. */
		std::unique_ptr<LSN_VIDEO_FILTER_OPTIONS>				m_pvfoGlobalBackup;				/**< The global filter options as they were when the dialog opened (restored by Cancel). */
		std::unique_ptr<LSN_VIDEO_FILTER_OPTIONS>				m_pvfoPerGameBackup;			/**< The per-game filter options as they were when the dialog opened (restored by Cancel). */
		LSN_HOST_DISPLAY_OPTIONS								m_hdoHostBackup;				/**< The host display options as they were when the dialog opened (restored by Cancel). */
		std::vector<LSN_PALETTE_OPTIONS>						m_vGlobalPaletteBackup;			/**< The global palettes as they were when the dialog opened (restored by Cancel). */
		std::vector<LSN_PALETTE_OPTIONS>						m_vPerGamePaletteBackup;		/**< The per-game palettes as they were when the dialog opened (restored by Cancel). */
		CNesPalette												m_npPreview;					/**< The palette shown in the preview. */
		std::wstring											m_wsPreviewKey;					/**< The key of the palette loaded into m_npPreview. */
		bool													m_bPreviewLoaded = false;		/**< Whether m_npPreview is loaded. */
		bool													m_bPerGameAvailable = false;	/**< Whether the loaded ROM has per-game video settings. */

		/**
		 * Gets the options a page edits.
		 *
		 * \param _sPage The page index.
		 * \return Returns the options targeted by the page.
		 */
		CVideoOptionsFields::LSN_FIELD_TARGET					Target( size_t _sPage ) const;

		/**
		 * Gets the options of the emulator.
		 *
		 * \return Returns the options.
		 */
		LSN_OPTIONS &											Options() const;

		/**
		 * Applies the video options to the emulator.
		 */
		void													Apply();

		/**
		 * Converts groups of fields to the groups of a page.
		 *
		 * \param _pfgGroups The groups.
		 * \param _sTotal The number of groups.
		 * \return Returns the groups of the page.
		 */
		static std::vector<LSN_GROUP>							Groups( const CVideoOptionsFields::LSN_FIELD_GROUP * _pfgGroups, size_t _sTotal );
	};

}
