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

	class CVideoOptionsModel {
	public :
		enum LSN_COMBO_RESULT {
			LSN_CR_NONE,
			LSN_CR_CHANGED,
			LSN_CR_FROM_FILE,
		};

		struct LSN_GROUP {
			std::string											sLabel;
			std::vector<CVideoOptionsFields::LSN_VIDEO_FIELD>	vFields;
			bool												bDefaults = false;
		};

		struct LSN_PAGE {
			CVideoOptionsFields::LSN_VIDEO_PAGE_KIND			vpkKind = CVideoOptionsFields::LSN_VPK_HOST;
			bool												bGlobal = true;
			std::string											sName;
			std::vector<LSN_GROUP>								vLeft;
			std::vector<LSN_GROUP>								vRight;
			std::vector<LSN_PPU_METRICS>						vPresets;
			LSN_PPU_METRICS										pmRegion = LSN_PM_NTSC_M;
		};

		void													Init( CPortableEmulator * _ppeEmu );

		inline size_t											PageCount() const { return m_vPages.size(); }

		inline const LSN_PAGE &									Page( size_t _sPage ) const { return m_vPages[_sPage]; }

		static size_t											KindCount();

		static size_t											SettingsPage( bool _bGlobal, size_t _sKind );

		size_t													StartKind() const;

		inline bool												PerGameAvailable() const { return m_bPerGameAvailable; }

		bool													PerGameInUse() const;

		void													SetPerGame( bool _bPerGame );

		bool													CanEdit( size_t _sPage ) const;

		bool													Editable( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const;

		std::vector<std::string>								RegionNames( size_t _sPage ) const;

		int														RegionIndex( size_t _sPage ) const;

		void													SetRegion( size_t _sPage, int _iIdx );

		std::string												Label( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const;

		static std::string										ToolTip( CVideoOptionsFields::LSN_VIDEO_FIELD _vfField );

		std::vector<std::string>								Choices( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const;

		int														ChoiceIndex( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const;

		LSN_COMBO_RESULT										SetChoice( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField, int _iIdx );

		bool													Checked( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const;

		void													SetChecked( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField, bool _bChecked );

		std::string												Text( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField ) const;

		bool													SetText( size_t _sPage, CVideoOptionsFields::LSN_VIDEO_FIELD _vfField, const std::string &_sText );

		void													RestoreDefaults( size_t _sPage );

		void													RestoreConvolutionDefaults( size_t _sPage );

		std::string												PaletteFolder( size_t _sPage ) const;

		void													SetPaletteFile( size_t _sPage, const std::string &_sPath );

		std::vector<uint32_t>									PaletteColors( size_t _sPage );

		bool													ShowIndices( size_t _sPage ) const;

		void													Cancel();

		static std::string										ToUtf8( const wchar_t * _pwcText );

		static bool												IsRow( CVideoOptionsFields::LSN_VIDEO_FIELD _vfField );

	protected :
		CPortableEmulator *										m_ppeEmu = nullptr;
		std::vector<LSN_PAGE>									m_vPages;
		std::unique_ptr<LSN_VIDEO_FILTER_OPTIONS>				m_pvfoGlobalBackup;
		std::unique_ptr<LSN_VIDEO_FILTER_OPTIONS>				m_pvfoPerGameBackup;
		LSN_HOST_DISPLAY_OPTIONS								m_hdoHostBackup;
		std::vector<LSN_PALETTE_OPTIONS>						m_vGlobalPaletteBackup;
		std::vector<LSN_PALETTE_OPTIONS>						m_vPerGamePaletteBackup;
		CNesPalette												m_npPreview;
		std::wstring											m_wsPreviewKey;
		bool													m_bPreviewLoaded = false;
		bool													m_bPerGameAvailable = false;

		CVideoOptionsFields::LSN_FIELD_TARGET					Target( size_t _sPage ) const;

		LSN_OPTIONS &											Options() const;

		void													Apply();

		static std::vector<LSN_GROUP>							Groups( const CVideoOptionsFields::LSN_FIELD_GROUP * _pfgGroups, size_t _sTotal );
	};

}
