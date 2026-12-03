#pragma once

#include "../LSNLSpiroNes.h"
#include "../Options/LSNOptions.h"
#include "../Roms/LSNRom.h"

#include <string>
#include <utility>
#include <vector>

namespace lsn {

	/**
	 * Class CPatchModel
	 * \brief The platform-independent logic of the Patch window:
	 *
	 * Description: The platform-independent logic of the Patch window: the ROM to patch, the tree of patches, their compatibility, and
	 *	patching.
	 */
	class CPatchModel {
	public :
		/**
		 * Struct LSN_NODE
		 * \brief A node of the tree of patches (a folder or a patch).
		 *
		 * Description: A node of the tree of patches (a folder or a patch).
		 */
		struct LSN_NODE {
			std::string											sName;					/**< The UTF-8 name of the node. */
			std::string											sDetails;				/**< The UTF-8 details of the node (its CRC requirements, etc.). */
			size_t												sIdx = ~size_t( 0 );	/**< The index of the patch in m_vPatchInfo, or ~0 for a folder. */
			int													iParent = -1;			/**< The index of the parent node, or -1 for a top-level node. */
			int													iDepth = 0;				/**< The depth of the node in the tree. */
			std::vector<int>									vChildren;				/**< The indices of the child nodes. */
			bool												bExpanded = false;		/**< Whether the node is expanded. */
			bool												bSelected = false;		/**< Whether the node is selected. */
		};

		/** The colors of the nodes (how well a patch matches the ROM). */
		enum LSN_COLORS {
			LSN_PC_NONE,		/**< No color (a folder). */
			LSN_PC_MATCH,		/**< The patch matches the ROM. */
			LSN_PC_NO_MATCH,	/**< The patch does not match the ROM. */
			LSN_PC_NO_ROM,		/**< No ROM is loaded. */
			LSN_PC_LIKELY,		/**< A text file next to the patch names the CRC of the ROM. */
			LSN_PC_UNKNOWN,		/**< Unknown. */
			LSN_PC_TEXT,		/**< A text file. */
		};

		/**
		 * Sets the options that hold the folders used by the Patch window.
		 *
		 * \param _poOptions The options.
		 */
		void													Init( LSN_OPTIONS * _poOptions );

		/**
		 * Gets the ROM path to use for a chosen file and remembers its folder.  A ZIP file with exactly one ROM becomes
		 *	"archive.zip{rom.nes}".
		 *
		 * \param _sFile The UTF-8 path of the chosen file.
		 * \return Returns the ROM path, or an empty string if a ZIP file does not hold exactly one ROM.
		 */
		std::string												RomPathForFile( const std::string &_sFile );

		/**
		 * Loads the ROM to patch (from a file or from inside a ZIP file) and computes its checksums.
		 *
		 * \param _sPath The UTF-8 ROM path.
		 */
		void													SetRomPath( const std::string &_sPath );

		/**
		 * Loads the patches in a patch file or ZIP file and builds the tree of patches.
		 *
		 * \param _sFile The UTF-8 path of the patch file.
		 * \return Returns true if at least one patch was loaded.
		 */
		bool													LoadPatches( const std::string &_sFile );

		/**
		 * Determines whether a ROM to patch is loaded.
		 *
		 * \return Returns true if a ROM is loaded.
		 */
		inline bool												RomLoaded() const { return m_vPatchRomFile.size() != 0; }

		/**
		 * Gets the checksums and other information about the loaded ROM.
		 *
		 * \return Returns label/value pairs, or nothing if no ROM is loaded.
		 */
		std::vector<std::pair<std::string, std::string>>		InfoLines() const;

		/**
		 * Gets the nodes of the tree of patches.
		 *
		 * \return Returns the nodes.
		 */
		inline const std::vector<LSN_NODE> &					Nodes() const { return m_vNodes; }

		/**
		 * Gets the nodes that are visible (whose parents are all expanded), in order.
		 *
		 * \return Returns the indices of the visible nodes.
		 */
		std::vector<int>										VisibleRows() const;

		/**
		 * Gets the color that shows how well a patch matches the loaded ROM.
		 *
		 * \param _iNode The node index.
		 * \return Returns the color of the node.
		 */
		LSN_COLORS												Color( int _iNode ) const;

		/**
		 * Converts a patch color to RGBA.
		 *
		 * \param _cColor The color.
		 * \return Returns the color as 0xRRGGBBAA.
		 */
		static uint32_t											ColorRgba( LSN_COLORS _cColor );

		/**
		 * Expands or collapses a node.
		 *
		 * \param _iNode The node index.
		 * \param _bExpanded True to expand the node.
		 */
		void													SetExpanded( int _iNode, bool _bExpanded );

		/**
		 * Selects or deselects a node.
		 *
		 * \param _iNode The node index.
		 * \param _bSelected True to select the node.
		 */
		void													SetSelected( int _iNode, bool _bSelected );

		/**
		 * Deselects every node.
		 */
		void													ClearSelection();

		/**
		 * Gets the selected nodes.
		 *
		 * \return Returns the indices of the selected nodes.
		 */
		std::vector<int>										Selected() const;

		/**
		 * Expands the folders that contain patches compatible with the loaded ROM and collapses the others.
		 *
		 * \param _bSelect True to also select the compatible patches.
		 */
		void													RevealCompatible( bool _bSelect );

		/**
		 * Expands the folders that contain patches with checksums and collapses the others.
		 */
		void													RevealCrc();

		/**
		 * Expands the selected nodes.
		 */
		void													ExpandSelected();

		/**
		 * Expands every node.
		 */
		void													ExpandAll();

		/**
		 * Collapses the selected nodes.
		 */
		void													CollapseSelected();

		/**
		 * Collapses every node.
		 */
		void													CollapseAll();

		/**
		 * Determines whether any patch is loaded.
		 *
		 * \return Returns true if the tree has nodes.
		 */
		inline bool												HasItems() const { return m_vNodes.size() != 0; }

		/**
		 * Determines whether a selected node can be expanded.
		 *
		 * \return Returns true if a selected node has children and is collapsed.
		 */
		bool													AnySelectedHasUnexpandedChildren() const;

		/**
		 * Determines whether any node can be expanded.
		 *
		 * \return Returns true if a node has children and is collapsed.
		 */
		bool													AnyHasUnexpandedChildren() const;

		/**
		 * Determines whether a selected node can be collapsed.
		 *
		 * \return Returns true if a selected node has children and is expanded.
		 */
		bool													AnySelectedHasExpandedChildren() const;

		/**
		 * Determines whether any node can be collapsed.
		 *
		 * \return Returns true if a node has children and is expanded.
		 */
		bool													AnyHasExpandedChildren() const;

		/**
		 * Gets the details of the selected patches (names, checksums, and text files).
		 *
		 * \return Returns the details.
		 */
		std::string												DetailsText() const;

		/**
		 * Gets the selected binary patches that Quick Patch would apply.
		 *
		 * \param _bWarn Receives true if a target is not known to match the loaded ROM.
		 * \return Returns the indices of the target nodes.
		 */
		std::vector<int>										QuickTargets( bool &_bWarn ) const;

		/**
		 * Determines whether Quick Patch can be used:  a ROM is loaded and a binary patch is selected.
		 *
		 * \return Returns true if Quick Patch can be used.
		 */
		inline bool												QuickEnabled() const {
			bool bWarn;
			return RomLoaded() && QuickTargets( bWarn ).size() != 0;
		}

		/**
		 * Gets the default file name of a patched ROM:  the ROM name followed by the name of the patch.
		 *
		 * \param _iNode The node index of the patch.
		 * \return Returns the file name, or an empty string if the node is not a patch.
		 */
		std::string												DefaultOutputName( int _iNode ) const;

		/**
		 * Gets the folder in which patched ROMs are saved.
		 *
		 * \return Returns the UTF-8 folder.
		 */
		std::string												OutputFolder() const;

		/**
		 * Sets the folder in which patched ROMs are saved.
		 *
		 * \param _sFolder The UTF-8 folder.
		 */
		void													SetOutputFolder( const std::string &_sFolder );

		/**
		 * Gets the folder in which to start browsing for a ROM.
		 *
		 * \return Returns the UTF-8 folder.
		 */
		std::string												RomFolder() const;

		/**
		 * Gets the folder in which to start browsing for a patch.
		 *
		 * \return Returns the UTF-8 folder.
		 */
		std::string												PatchFolder() const;

		/**
		 * Makes a path for a patched ROM in a folder that does not overwrite an existing file.
		 *
		 * \param _sFolder The UTF-8 folder.
		 * \param _iNode The node index of the patch.
		 * \return Returns the UTF-8 path, or an empty string on failure.
		 */
		std::string												NewFilePath( const std::string &_sFolder, int _iNode ) const;

		/**
		 * Applies a patch to the loaded ROM and writes the result.
		 *
		 * \param _iNode The node index of the patch.
		 * \param _sOutPath The UTF-8 path of the file to write.
		 * \return Returns an empty string on success, otherwise the error message.
		 */
		std::string												Patch( int _iNode, const std::string &_sOutPath ) const;

		/**
		 * Converts a UTF-16 string to UTF-8.
		 *
		 * \param _u16Text The string to convert.
		 * \return Returns the UTF-8 string, or an empty string on failure.
		 */
		static std::string										ToUtf8( const std::u16string &_u16Text );

		/**
		 * Converts a UTF-8 string to UTF-16.
		 *
		 * \param _sText The string to convert.
		 * \return Returns the UTF-16 string, or an empty string on failure.
		 */
		static std::u16string									ToUtf16( const std::string &_sText );

	protected :
		/**
		 * Struct LSN_PATCH_INFO
		 * \brief A loaded patch file (or text file).
		 *
		 * Description: A loaded patch file (or text file).
		 */
		struct LSN_PATCH_INFO {
			std::u16string										u16FullPath;				/**< The full path of the file. */
			std::vector<uint8_t>								vLoadedPatchFile;			/**< The contents of the file. */
			std::vector<std::string>							vTokenizedFolders;			/**< The folders of the file's path inside its ZIP file, tokenized. */
			std::string											sText;						/**< The text of a text file. */
			uint32_t											ui32Crc = 0;				/**< The CRC of the ROM the patch requires (BPS). */
			uint32_t											ui32PatchCrc = 0;			/**< The CRC of the patch file. */
			uint32_t											ui32PatchCrcMinus4 = 0;		/**< The CRC of the patch file without its last 4 bytes (its own CRC). */
			bool												bIsText = false;			/**< Whether the file is a text file. */
		};

		/**
		 * Struct LSN_TREE_ITEM
		 * \brief An item used while building the tree of patches.
		 *
		 * Description: An item used while building the tree of patches.
		 */
		struct LSN_TREE_ITEM {
			std::vector<LSN_TREE_ITEM>							vChildren;				/**< The children of the item. */
			std::string											sName;					/**< The name of the item. */
			size_t												sIdx = ~size_t( 0 );	/**< The index of the patch in m_vPatchInfo, or ~0 for a folder. */
		};

		LSN_OPTIONS *											m_poOptions = nullptr;	/**< The options holding the folders. */
		std::vector<uint8_t>									m_vPatchRomFile;		/**< The contents of the ROM to patch. */
		std::u16string											m_u16RomPath;			/**< The path of the ROM to patch. */
		std::vector<LSN_PATCH_INFO>								m_vPatchInfo;			/**< The loaded patches. */
		std::vector<LSN_NODE>									m_vNodes;				/**< The nodes of the tree. */
		LSN_ROM													m_rRomInfo;				/**< The information of the ROM to patch. */
		uint32_t												m_ui32FullCrc = 0;		/**< The CRC of the whole ROM file. */

		/**
		 * Determines whether a checksum matches the loaded ROM (with or without its header).
		 *
		 * \param _ui32Crc The checksum.
		 * \return Returns true if the checksum matches.
		 */
		inline bool												CrcMatch( uint32_t _ui32Crc ) const {
			return (_ui32Crc == m_ui32FullCrc || _ui32Crc == m_rRomInfo.riInfo.ui32Crc || _ui32Crc == m_rRomInfo.riInfo.ui32HeaderlessCrc);
		}

		/**
		 * Determines whether a node is, or contains, a patch that is known or likely to match the loaded ROM.
		 *
		 * \param _iNode The node index.
		 * \return Returns true if the node is compatible.
		 */
		bool													IsCompatible( int _iNode ) const;

		/**
		 * Determines whether a text file beside a patch mentions a checksum of the loaded ROM.
		 *
		 * \param _iNode The node index of the patch.
		 * \return Returns true if a sibling text file mentions a checksum of the ROM.
		 */
		bool													SiblingHasTextReferenceToCrc( int _iNode ) const;

		/**
		 * Determines whether a node is, or contains, a patch with a checksum.
		 *
		 * \param _iNode The node index.
		 * \return Returns true if the node has a patch with a checksum.
		 */
		bool													HasCheckSumPatch( int _iNode ) const;

		/**
		 * Adds the items of a tree level as nodes, recursively.
		 *
		 * \param _vItems The items to add.
		 * \param _iParent The index of the parent node, or -1 for the root.
		 * \param _iDepth The depth of the items.
		 */
		void													AddNodes( const std::vector<LSN_TREE_ITEM> &_vItems, int _iParent, int _iDepth );

		/**
		 * Finds an item by name in a tree level.
		 *
		 * \param _vItems The items to search.
		 * \param _sName The name to find.
		 * \return Returns the item, or nullptr if it is not found.
		 */
		static LSN_TREE_ITEM *									FindItem( std::vector<LSN_TREE_ITEM> &_vItems, const std::string &_sName );

		/**
		 * Merges each folder that has only one child with that child, recursively.
		 *
		 * \param _vTree The tree to simplify.
		 */
		static void												Simplify( std::vector<LSN_TREE_ITEM> &_vTree );
	};

}
