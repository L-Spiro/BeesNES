#pragma once

#include "../LSNLSpiroNes.h"
#include "../Options/LSNOptions.h"
#include "../Roms/LSNRom.h"

#include <string>
#include <utility>
#include <vector>

namespace lsn {

	class CPatchModel {
	public :
		struct LSN_NODE {
			std::string											sName;
			std::string											sDetails;
			size_t												sIdx = ~size_t( 0 );
			int													iParent = -1;
			int													iDepth = 0;
			std::vector<int>									vChildren;
			bool												bExpanded = false;
			bool												bSelected = false;
		};

		enum LSN_COLORS {
			LSN_PC_NONE,
			LSN_PC_MATCH,
			LSN_PC_NO_MATCH,
			LSN_PC_NO_ROM,
			LSN_PC_LIKELY,
			LSN_PC_UNKNOWN,
			LSN_PC_TEXT,
		};

		void													Init( LSN_OPTIONS * _poOptions );

		std::string												RomPathForFile( const std::string &_sFile );

		void													SetRomPath( const std::string &_sPath );

		bool													LoadPatches( const std::string &_sFile );

		inline bool												RomLoaded() const { return m_vPatchRomFile.size() != 0; }

		std::vector<std::pair<std::string, std::string>>		InfoLines() const;

		inline const std::vector<LSN_NODE> &					Nodes() const { return m_vNodes; }

		std::vector<int>										VisibleRows() const;

		LSN_COLORS												Color( int _iNode ) const;

		static uint32_t											ColorRgba( LSN_COLORS _cColor );

		void													SetExpanded( int _iNode, bool _bExpanded );

		void													SetSelected( int _iNode, bool _bSelected );

		void													ClearSelection();

		std::vector<int>										Selected() const;

		void													RevealCompatible( bool _bSelect );

		void													RevealCrc();

		void													ExpandSelected();

		void													ExpandAll();

		void													CollapseSelected();

		void													CollapseAll();

		inline bool												HasItems() const { return m_vNodes.size() != 0; }

		bool													AnySelectedHasUnexpandedChildren() const;

		bool													AnyHasUnexpandedChildren() const;

		bool													AnySelectedHasExpandedChildren() const;

		bool													AnyHasExpandedChildren() const;

		std::string												DetailsText() const;

		std::vector<int>										QuickTargets( bool &_bWarn ) const;

		inline bool												QuickEnabled() const {
			bool bWarn;
			return RomLoaded() && QuickTargets( bWarn ).size() != 0;
		}

		std::string												DefaultOutputName( int _iNode ) const;

		std::string												OutputFolder() const;

		void													SetOutputFolder( const std::string &_sFolder );

		std::string												RomFolder() const;

		std::string												PatchFolder() const;

		std::string												NewFilePath( const std::string &_sFolder, int _iNode ) const;

		std::string												Patch( int _iNode, const std::string &_sOutPath ) const;

		static std::string										ToUtf8( const std::u16string &_u16Text );

		static std::u16string									ToUtf16( const std::string &_sText );

	protected :
		struct LSN_PATCH_INFO {
			std::u16string										u16FullPath;
			std::vector<uint8_t>								vLoadedPatchFile;
			std::vector<std::string>							vTokenizedFolders;
			std::string											sText;
			uint32_t											ui32Crc = 0;
			uint32_t											ui32PatchCrc = 0;
			uint32_t											ui32PatchCrcMinus4 = 0;
			bool												bIsText = false;
		};

		struct LSN_TREE_ITEM {
			std::vector<LSN_TREE_ITEM>							vChildren;
			std::string											sName;
			size_t												sIdx = ~size_t( 0 );
		};

		LSN_OPTIONS *											m_poOptions = nullptr;
		std::vector<uint8_t>									m_vPatchRomFile;
		std::u16string											m_u16RomPath;
		std::vector<LSN_PATCH_INFO>								m_vPatchInfo;
		std::vector<LSN_NODE>									m_vNodes;
		LSN_ROM													m_rRomInfo;
		uint32_t												m_ui32FullCrc = 0;

		inline bool												CrcMatch( uint32_t _ui32Crc ) const {
			return (_ui32Crc == m_ui32FullCrc || _ui32Crc == m_rRomInfo.riInfo.ui32Crc || _ui32Crc == m_rRomInfo.riInfo.ui32HeaderlessCrc);
		}

		bool													IsCompatible( int _iNode ) const;

		bool													SiblingHasTextReferenceToCrc( int _iNode ) const;

		bool													HasCheckSumPatch( int _iNode ) const;

		void													AddNodes( const std::vector<LSN_TREE_ITEM> &_vItems, int _iParent, int _iDepth );

		static LSN_TREE_ITEM *									FindItem( std::vector<LSN_TREE_ITEM> &_vItems, const std::string &_sName );

		static void												Simplify( std::vector<LSN_TREE_ITEM> &_vTree );
	};

}
