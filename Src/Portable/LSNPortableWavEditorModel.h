#pragma once

#include "../Options/LSNWavEditorWindowOptions.h"
#include "../Wav/LSNWavEditor.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace lsn {

	/**
	 * Class CWavEditorModel
	 * \brief The platform-independent logic of the WAV Editor window.
	 *
	 * Description: The platform-independent logic of the WAV Editor window (a port of the Windows window and its Files, Sequencing,
	 *	File Settings, and Output pages).  Each loaded WAV-file set (track) has its own Sequencing and File Settings values.  The values
	 *	shown are those of the selected track, or (when 0 or several tracks are selected) the values the tracks being edited have in
	 *	common, and changes go to each of the tracks being edited:  the selected tracks, or every track when none is selected.  The front
	 *	ends show the values of Shown() and pass the user's changes to the setters.
	 */
	class CWavEditorModel {
	public :
		// == Enumerations.
		/** The text fields of the Sequencing page. */
		enum LSN_SEQ_TEXTS {
			LSN_SQT_START,														/**< The Start Time. */
			LSN_SQT_STOP,														/**< The Stop Time. */
			LSN_SQT_PRE_FADE,													/**< The pre-fade duration (looping tracks). */
			LSN_SQT_FADE,														/**< The fade duration (looping tracks). */
			LSN_SQT_OPEN_SILENCE,												/**< The opening silence. */
			LSN_SQT_TRAIL_SILENCE,												/**< The trailing silence. */
			LSN_SQT_TOTAL,														/**< The number of Sequencing text fields. */
		};

		/** The metadata combo boxes of the Sequencing page. */
		enum LSN_SEQ_COMBOS {
			LSN_SQC_START,														/**< The metadata event of the Start Time. */
			LSN_SQC_STOP,														/**< The metadata event of the Stop Time. */
			LSN_SQC_TOTAL,														/**< The number of metadata combo boxes. */
		};

		/** The text fields of the File Settings page. */
		enum LSN_SET_TEXTS {
			LSN_STT_TITLE,														/**< The track title. */
			LSN_STT_PREFIX,														/**< The file-name prefix. */
			LSN_STT_POSTFIX,													/**< The file-name postfix. */
			LSN_STT_HZ,															/**< The custom actual Hz. */
			LSN_STT_VOLUME,														/**< The characteristics volume. */
			LSN_STT_LPF,														/**< The LPF Hz (or {pole, zero}). */
			LSN_STT_LPF_FALLOFF,												/**< The LPF fall-off. */
			LSN_STT_HPF0,														/**< The HPF 1 Hz. */
			LSN_STT_HPF0_FALLOFF,												/**< The HPF 1 fall-off. */
			LSN_STT_HPF1,														/**< The HPF 2 Hz. */
			LSN_STT_HPF1_FALLOFF,												/**< The HPF 2 fall-off. */
			LSN_STT_HPF2,														/**< The HPF 3 Hz. */
			LSN_STT_HPF2_FALLOFF,												/**< The HPF 3 fall-off. */
			LSN_STT_ARTIST,														/**< The artist. */
			LSN_STT_ALBUM,														/**< The album. */
			LSN_STT_YEAR,														/**< The year. */
			LSN_STT_COMMENT,													/**< The comment. */
			LSN_STT_TOTAL,														/**< The number of File Settings text fields. */
		};

		/** The combo boxes of the File Settings page. */
		enum LSN_SET_COMBOS {
			LSN_STC_HZ,															/**< The actual Hz. */
			LSN_STC_PRESET,														/**< The characteristics preset. */
			LSN_STC_LPF_TYPE,													/**< The LPF type. */
			LSN_STC_HPF0_TYPE,													/**< The HPF 1 type. */
			LSN_STC_HPF1_TYPE,													/**< The HPF 2 type. */
			LSN_STC_HPF2_TYPE,													/**< The HPF 3 type. */
			LSN_STC_TOTAL,														/**< The number of File Settings combo boxes. */
		};

		/** The check boxes of the File Settings page. */
		enum LSN_SET_CHECKS {
			LSN_STK_LOCK,														/**< Lock Volume. */
			LSN_STK_INVERT,														/**< Invert. */
			LSN_STK_LPF,														/**< The LPF is enabled. */
			LSN_STK_HPF0,														/**< HPF 1 is enabled. */
			LSN_STK_HPF1,														/**< HPF 2 is enabled. */
			LSN_STK_HPF2,														/**< HPF 3 is enabled. */
			LSN_STK_RF1,														/**< RF Cables 1. */
			LSN_STK_RF2,														/**< RF Cables 2. */
			LSN_STK_SUNSOFT_5B,													/**< The Sunsoft 5B volume curve. */
			LSN_STK_TOTAL,														/**< The number of File Settings check boxes. */
		};

		/** The states of a check box. */
		enum LSN_CHECK_STATE : int8_t {
			LSN_CS_OFF															= 0,				/**< Unchecked. */
			LSN_CS_ON															= 1,				/**< Checked. */
			LSN_CS_MIXED														= 2,				/**< The tracks being edited differ. */
		};

		/** The text fields of the Output page. */
		enum LSN_OUT_TEXTS {
			LSN_OT_MAINS_VOL,													/**< The mains-hum volume. */
			LSN_OT_NOISE_VOL,													/**< The white-noise volume. */
			LSN_OT_ABSOLUTE,													/**< The absolute volume. */
			LSN_OT_NORMALIZE,													/**< The normalize-to level. */
			LSN_OT_LOUDNESS,													/**< The loudness level. */
			LSN_OT_HZ,															/**< The output Hz. */
			LSN_OT_FOLDER,														/**< The output folder. */
			LSN_OT_TOTAL,														/**< The number of Output text fields. */
		};

		/** The combo boxes of the Output page. */
		enum LSN_OUT_COMBOS {
			LSN_OC_MAINS,														/**< The mains-hum color. */
			LSN_OC_NOISE,														/**< The white-noise type. */
			LSN_OC_FORMAT,														/**< The output format. */
			LSN_OC_BITS,														/**< The PCM bits. */
			LSN_OC_CHANNELS,													/**< The channels (mono/stereo/surround). */
			LSN_OC_TOTAL,														/**< The number of Output combo boxes. */
		};

		/** The check boxes of the Output page. */
		enum LSN_OUT_CHECKS {
			LSN_OK_MAINS,														/**< Mains hum. */
			LSN_OK_NOISE,														/**< White noise. */
			LSN_OK_DITHER,														/**< Dither. */
			LSN_OK_NUMBERED,													/**< Numbered. */
			LSN_OK_TOTAL,														/**< The number of Output check boxes. */
		};

		/** The master-volume modes of the Output page. */
		enum LSN_VOLUME_MODES {
			LSN_VM_ABSOLUTE,													/**< Absolute volume. */
			LSN_VM_NORMALIZE,													/**< Normalize. */
			LSN_VM_LOUDNESS,													/**< Loudness. */
		};

		/** The pages of the window (to say where an error was found). */
		enum LSN_PAGES {
			LSN_P_NONE,															/**< No page. */
			LSN_P_SEQUENCING,													/**< The Sequencing page. */
			LSN_P_SETTINGS,														/**< The File Settings page. */
			LSN_P_OUTPUT,														/**< The Output page. */
		};


		// == Types.
		/**
		 * Struct LSN_TRACK
		 * \brief The Sequencing and File Settings values of a track (or of the values being shown).
		 *
		 * Description: The Sequencing and File Settings values of a track (or of the values being shown, in which -1, LSN_CS_MIXED,
		 *	and empty texts mean that the tracks being edited differ).
		 */
		struct LSN_TRACK {
			std::wstring										wsSeqText[LSN_SQT_TOTAL];			/**< The Sequencing texts. */
			int32_t												i32SeqCombo[LSN_SQC_TOTAL] = { -1, -1 };	/**< The metadata selections (indices into the metadata), or -1. */
			int32_t												i32StartMod = LSN_SST_EXACT;		/**< The start modifier (an LSN_START_STOP_TIME value), or -1. */
			int32_t												i32StopMod = LSN_SST_EXACT;			/**< The stop modifier (an LSN_START_STOP_TIME value), or -1. */
			int32_t												i32Loop = 0;						/**< 1 for a looping track, 0 for one-shot, or -1. */
			std::wstring										wsSetText[LSN_STT_TOTAL];			/**< The File Settings texts. */
			int32_t												i32SetCombo[LSN_STC_TOTAL] = { 0, -1, 0, 0, 0, 0 };	/**< The File Settings combo-box selections (item indices), or -1. */
			int8_t												i8SetCheck[LSN_STK_TOTAL] = { 0, 1, 1, 1, 1, 1, 0, 0, 0 };	/**< The File Settings check states (LSN_CHECK_STATE values). */
		};

		/**
		 * Struct LSN_FILE_ROW
		 * \brief A row of the Files list:  a track and the files appended to it.
		 *
		 * Description: A row of the Files list:  a track and the files appended to it.
		 */
		struct LSN_FILE_ROW {
			uint32_t											ui32Id = 0;							/**< The ID of the track. */
			std::string											sName;								/**< The UTF-8 file name. */
			std::string											sDetails;							/**< The UTF-8 details (channels, duration, Hz). */
			std::vector<std::pair<std::string, std::string>>	vExtensions;						/**< The names and details of the appended files. */
		};

		/**
		 * Struct LSN_SEQ_STATE
		 * \brief The derived state of the Sequencing page.
		 *
		 * Description: The derived state of the Sequencing page:  what is enabled and shown.
		 */
		struct LSN_SEQ_STATE {
			std::string											sDescription;						/**< The UTF-8 description of the track. */
			bool												bHasMetadata = false;				/**< Whether the shown track has metadata (the metadata combo boxes and Find Loop Points are enabled). */
			bool												bLooping = false;					/**< Whether the shown values are those of a looping track (the delay and fade fields are shown, the stop modifiers are hidden). */
			bool												bWarning = false;					/**< Whether the track is longer than its source. */
		};

		/**
		 * Struct LSN_ERROR
		 * \brief An error found by Verify().
		 *
		 * Description: An error found by Verify():  its message and where it is.
		 */
		struct LSN_ERROR {
			std::string											sMessage;							/**< The UTF-8 message. */
			LSN_PAGES											pPage = LSN_P_NONE;					/**< The page with the bad field. */
			int32_t												i32Field = -1;						/**< The bad field (an LSN_SEQ_TEXTS, LSN_SET_TEXTS, or LSN_OUT_TEXTS value). */
			uint32_t											ui32Track = 0;						/**< The track with the bad field (selected by Verify()), or 0. */
		};

		/**
		 * Struct LSN_FIND_LOOPS
		 * \brief The state of the Find Loop Points dialog.
		 *
		 * Description: The state of the Find Loop Points dialog:  its texts (remembered between uses) and its results.
		 */
		struct LSN_FIND_LOOPS {
			std::string											sStart;								/**< The UTF-8 approximate loop start. */
			std::string											sLoop;								/**< The UTF-8 approximate first loop point. */
			std::string											sLoops = "2";						/**< The UTF-8 number of loops. */
			std::string											sRange = "1";						/**< The UTF-8 search range. */
			std::string											sMismatch = "1";					/**< The UTF-8 allowed mismatches (%). */
			std::vector<CWavEditor::LSN_LOOP_RANGE>				vResults;							/**< The loop ranges found. */
		};


		// == Functions.
		/**
		 * Prepares the model with the saved window options.
		 *
		 * \param _wewoOptions The saved WAV Editor window options.
		 * \param _pCharacteristicsFolder The folder of the saved characteristics (.bwc files).
		 */
		void													Init( const LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoOptions, const std::filesystem::path &_pCharacteristicsFolder );

		/**
		 * Gets the window options (for saving):  the values of the shown track, the output settings, and the folders.
		 *
		 * \return Returns the window options.
		 */
		LSN_WAV_EDITOR_WINDOW_OPTIONS							WindowOptions();

		/**
		 * Gets the folder of the saved characteristics (.bwc files).
		 *
		 * \return Returns the folder.
		 */
		inline const std::filesystem::path &					CharacteristicsFolder() const { return m_pCharacteristicsFolder; }

		/**
		 * Gets the folder in which to start browsing for a characteristics file:  the folder from which one was last saved or loaded, or else the
		 *	folder of the saved characteristics.
		 *
		 * \return Returns the UTF-8 folder.
		 */
		std::string												CharacteristicsStartFolder() const;

		/**
		 * Gets the folder in which to start browsing for a metadata file:  the folder from which one was last loaded, or else the folder of the
		 *	WAV file.
		 *
		 * \param _sWav The UTF-8 path of the WAV file to which the metadata belongs.
		 * \return Returns the UTF-8 folder.
		 */
		std::string												MetadataFolder( const std::string &_sWav ) const;

		/**
		 * Gets the folder from which WAV files were last added.
		 *
		 * \return Returns the UTF-8 folder.
		 */
		std::string												LastWavFolder() const { return ToUtf8( m_wewoOptions.wsLastWavFolder ); }

		/**
		 * Gets the folder of the last project.
		 *
		 * \return Returns the UTF-8 folder.
		 */
		std::string												LastProjectsFolder() const { return ToUtf8( m_wewoOptions.wsLastProjectsFolder ); }

		/**
		 * Sets the folder of the last project.
		 *
		 * \param _sFolder The UTF-8 folder.
		 */
		void													SetLastProjectsFolder( const std::string &_sFolder ) { m_wewoOptions.wsLastProjectsFolder = ToWide( _sFolder ); }

		/**
		 * Gets the file name (without its extension) of the last project saved or loaded.
		 *
		 * \return Returns the UTF-8 name, or an empty string.
		 */
		std::string												LastProjectName() const { return ToUtf8( m_wewoOptions.wsLastProjectName ); }

		/**
		 * Remembers the file name of the last project from its path (the default name the next time a project is saved).
		 *
		 * \param _sPath The UTF-8 path of the project.
		 */
		void													SetLastProjectPath( const std::string &_sPath ) {
			try {
				m_wewoOptions.wsLastProjectName = std::filesystem::path( reinterpret_cast<const char8_t *>(_sPath.c_str()) ).stem().wstring();
			}
			catch ( ... ) {}
		}

		/**
		 * Adds WAV files (with their appended files and metadata, found automatically).
		 *
		 * \param _vPaths The UTF-8 paths of the files.
		 * \return Returns the UTF-8 names of the files that could not be loaded (one per line), or an empty string.
		 */
		std::string												AddWavFiles( const std::vector<std::string> &_vPaths );

		/**
		 * Loads a metadata file for the first selected track, replacing any metadata it has.
		 *
		 * \param _sPath The UTF-8 path of the metadata file.
		 * \return Returns true if the metadata was loaded.
		 */
		bool													SetMetadata( const std::string &_sPath );

		/**
		 * Gets the path of the WAV file of the first selected track (the folder in which to look for its metadata).
		 *
		 * \return Returns the UTF-8 path, or an empty string if no track is selected.
		 */
		std::string												FirstSelectedPath() const;

		/**
		 * Removes the selected tracks.
		 */
		void													RemoveSelected();

		/**
		 * Moves the selected tracks up or down by one.
		 *
		 * \param _bUp If true, the tracks move up, otherwise down.
		 */
		void													MoveSelected( bool _bUp );

		/**
		 * Gets the rows of the Files list, in order.
		 *
		 * \return Returns the rows.
		 */
		std::vector<LSN_FILE_ROW>								FileRows() const;

		/**
		 * Gets the IDs of the selected tracks.
		 *
		 * \return Returns the IDs of the selected tracks.
		 */
		inline const std::vector<uint32_t> &					Selection() const { return m_vSelected; }

		/**
		 * Sets the selected tracks and shows their values.
		 *
		 * \param _vIds The IDs of the selected tracks.
		 */
		void													SetSelection( const std::vector<uint32_t> &_vIds );

		/**
		 * Gets the number of tracks.
		 *
		 * \return Returns the number of tracks.
		 */
		inline size_t											TrackCount() const { return m_mTracks.size(); }

		/**
		 * Gets the values being shown.
		 *
		 * \return Returns the values being shown.
		 */
		inline const LSN_TRACK &								Shown() const { return m_tShown; }

		/**
		 * Gets the ID of the track being shown, or 0 if the values are those of several tracks (or none).
		 *
		 * \return Returns the ID of the track being shown, or 0.
		 */
		inline uint32_t											ShownId() const { return m_ui32ShownId; }

		/**
		 * Gets the title of the Sequencing group box.
		 *
		 * \return Returns the UTF-8 title.
		 */
		std::string												SequencingTitle() const;

		/**
		 * Gets the title of the File Settings group box.
		 *
		 * \return Returns the UTF-8 title.
		 */
		std::string												SettingsTitle() const;

		/**
		 * Gets the derived state of the Sequencing page.
		 *
		 * \return Returns the state.
		 */
		LSN_SEQ_STATE											SequencingState() const;

		/**
		 * Gets the number of metadata events of the shown track.
		 *
		 * \return Returns the number of metadata events, or 0.
		 */
		size_t													MetadataCount() const;

		/**
		 * Gets the text of a metadata event of the shown track.
		 *
		 * \param _sIdx The index of the event.
		 * \return Returns the UTF-8 text of the event.
		 */
		std::string												MetadataItem( size_t _sIdx ) const;

		/**
		 * Sets a Sequencing text.
		 *
		 * \param _sqtField The field.
		 * \param _sText The UTF-8 text.
		 */
		void													SetSeqText( LSN_SEQ_TEXTS _sqtField, const std::string &_sText );

		/**
		 * Selects a metadata event for the Start Time or Stop Time (the time of the event becomes the text of the field).
		 *
		 * \param _sqcField The combo box.
		 * \param _i32Idx The index of the event.
		 */
		void													SetSeqCombo( LSN_SEQ_COMBOS _sqcField, int32_t _i32Idx );

		/**
		 * Sets the start modifier.
		 *
		 * \param _sstMod The LSN_START_STOP_TIME value.
		 */
		void													SetStartMod( LSN_START_STOP_TIME _sstMod );

		/**
		 * Sets the stop modifier.
		 *
		 * \param _sstMod The LSN_START_STOP_TIME value.
		 */
		void													SetStopMod( LSN_START_STOP_TIME _sstMod );

		/**
		 * Sets whether the tracks loop.
		 *
		 * \param _bLoop True for looping, false for one-shot.
		 */
		void													SetLoop( bool _bLoop );

		/**
		 * Sets a File Settings text.
		 *
		 * \param _sttField The field.
		 * \param _sText The UTF-8 text.
		 */
		void													SetSetText( LSN_SET_TEXTS _sttField, const std::string &_sText );

		/**
		 * Sets a File Settings combo-box selection.  Selecting a preset applies it.
		 *
		 * \param _stcField The combo box.
		 * \param _i32Idx The index of the item.
		 */
		void													SetSetCombo( LSN_SET_COMBOS _stcField, int32_t _i32Idx );

		/**
		 * Sets a File Settings check box.
		 *
		 * \param _stkField The check box.
		 * \param _bChecked Whether it is checked.
		 */
		void													SetSetCheck( LSN_SET_CHECKS _stkField, bool _bChecked );

		/**
		 * Applies the shown characteristics, file-name prefix and postfix, and metadata to every other track.
		 */
		void													ApplyToAll();

		/**
		 * Determines whether a File Settings text field is enabled.
		 *
		 * \param _sttField The field.
		 * \return Returns true if the field is enabled.
		 */
		bool													SetTextEnabled( LSN_SET_TEXTS _sttField ) const;

		/**
		 * Gets the items of a File Settings combo box.
		 *
		 * \param _stcField The combo box.
		 * \return Returns the UTF-8 texts of the items.
		 */
		static std::vector<std::string>							SetComboItems( LSN_SET_COMBOS _stcField );

		/**
		 * Saves the shown characteristics to a file.
		 *
		 * \param _sPath The UTF-8 path of the file.
		 * \return Returns the UTF-8 error, or an empty string.
		 */
		std::string												SaveCharacteristics( const std::string &_sPath );

		/**
		 * Loads characteristics from a file into the tracks being edited.
		 *
		 * \param _sPath The UTF-8 path of the file.
		 * \return Returns the UTF-8 error, or an empty string.
		 */
		std::string												LoadCharacteristics( const std::string &_sPath );

		/**
		 * Gets an Output text.
		 *
		 * \param _otField The field.
		 * \return Returns the UTF-8 text.
		 */
		std::string												OutText( LSN_OUT_TEXTS _otField ) const;

		/**
		 * Sets an Output text.
		 *
		 * \param _otField The field.
		 * \param _sText The UTF-8 text.
		 */
		void													SetOutText( LSN_OUT_TEXTS _otField, const std::string &_sText );

		/**
		 * Gets an Output combo-box selection.
		 *
		 * \param _ocField The combo box.
		 * \return Returns the index of the selected item, or -1.
		 */
		int32_t													OutCombo( LSN_OUT_COMBOS _ocField ) const;

		/**
		 * Sets an Output combo-box selection.
		 *
		 * \param _ocField The combo box.
		 * \param _i32Idx The index of the item.
		 */
		void													SetOutCombo( LSN_OUT_COMBOS _ocField, int32_t _i32Idx );

		/**
		 * Gets an Output check box.
		 *
		 * \param _okField The check box.
		 * \return Returns true if it is checked.
		 */
		bool													OutCheck( LSN_OUT_CHECKS _okField ) const;

		/**
		 * Sets an Output check box.
		 *
		 * \param _okField The check box.
		 * \param _bChecked Whether it is checked.
		 */
		void													SetOutCheck( LSN_OUT_CHECKS _okField, bool _bChecked );

		/**
		 * Gets the master-volume mode.
		 *
		 * \return Returns the LSN_VOLUME_MODES value.
		 */
		LSN_VOLUME_MODES										VolumeMode() const;

		/**
		 * Sets the master-volume mode.
		 *
		 * \param _vmMode The LSN_VOLUME_MODES value.
		 */
		void													SetVolumeMode( LSN_VOLUME_MODES _vmMode );

		/**
		 * Determines whether an Output control is enabled.
		 *
		 * \param _ocField The combo box (LSN_OC_MAINS, LSN_OC_NOISE, and LSN_OC_BITS depend on other controls).
		 * \return Returns true if the combo box is enabled.
		 */
		bool													OutComboEnabled( LSN_OUT_COMBOS _ocField ) const;

		/**
		 * Determines whether Dither is enabled (16-bit PCM).
		 *
		 * \return Returns true if Dither is enabled.
		 */
		bool													DitherEnabled() const;

		/**
		 * Gets the items of an Output combo box.
		 *
		 * \param _ocField The combo box.
		 * \return Returns the UTF-8 texts of the items.
		 */
		static std::vector<std::string>							OutComboItems( LSN_OUT_COMBOS _ocField );

		/**
		 * Verifies every page and track.  On an error the bad track is selected (and shown).
		 *
		 * \param _eError Receives the error.
		 * \return Returns true if everything is valid.
		 */
		bool													Verify( LSN_ERROR &_eError );

		/**
		 * Verifies everything and creates the output files.
		 *
		 * \param _eError Receives the error (Verify() errors, or an error from creating the files in sMessage).
		 * \return Returns true if the files were created.
		 */
		bool													Export( LSN_ERROR &_eError );

		/**
		 * Saves the project to a .bwav file.
		 *
		 * \param _sPath The UTF-8 path of the file.
		 * \return Returns the UTF-8 error, or an empty string.
		 */
		std::string												SaveProject( const std::string &_sPath );

		/**
		 * Reads a project file (without changing the tracks).
		 *
		 * \param _sPath The UTF-8 path of the file.
		 * \param _wewoProject Receives the project.
		 * \return Returns the UTF-8 error, or an empty string.
		 */
		static std::string										ReadProject( const std::string &_sPath, LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoProject );

		/**
		 * Replaces the tracks and output settings with those of a project read by ReadProject().
		 *
		 * \param _wewoProject The project.
		 * \return Returns the UTF-8 error, or an empty string.
		 */
		std::string												LoadProject( const LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoProject );

		/**
		 * Gets the state of the Find Loop Points dialog.
		 *
		 * \return Returns the state.
		 */
		inline LSN_FIND_LOOPS &									FindLoops() { return m_flFindLoops; }

		/**
		 * Searches for loops in the metadata of the shown track, using the texts of FindLoops().
		 *
		 * \param _sError Receives the UTF-8 error.
		 * \param _i32Field Receives the bad field (0 = start, 1 = loop, 2 = loops, 3 = range, 4 = mismatches), or -1.
		 * \return Returns the UTF-8 summary of the search, or an empty string on error.
		 */
		std::string												FindLoopsSearch( std::string &_sError, int32_t &_i32Field );

		/**
		 * Gets the text of a result of the loop search.
		 *
		 * \param _sIdx The index of the result.
		 * \return Returns the UTF-8 text.
		 */
		std::string												FindLoopsResult( size_t _sIdx ) const;

		/**
		 * Gets the details of a result of the loop search.
		 *
		 * \param _sIdx The index of the result.
		 * \return Returns the UTF-8 details.
		 */
		std::string												FindLoopsDetails( size_t _sIdx ) const;

		/**
		 * Gets the text shown beside a Find Loop Points field:  its value in seconds or "(Invalid Expression)".
		 *
		 * \param _sText The UTF-8 text of the field.
		 * \return Returns the UTF-8 text.
		 */
		static std::string										FindLoopsSeconds( const std::string &_sText );

		/**
		 * Applies a result of the loop search:  its end becomes the Stop Time.
		 *
		 * \param _sIdx The index of the result.
		 */
		void													FindLoopsApply( size_t _sIdx );

		/**
		 * Evaluates text as an expression with a numeric result.
		 *
		 * \param _wsText The text to evaluate.
		 * \param _dResult Receives the result.
		 * \return Returns true if the text is a valid expression with a numeric result.
		 */
		static bool												TextAsDouble( const std::wstring &_wsText, double &_dResult );

		/**
		 * Evaluates text as an expression whose result is a number or a vector of numbers.
		 *
		 * \param _wsText The text to evaluate.
		 * \param _vResult Receives the values.
		 * \return Returns true if the text is a valid expression whose result can be converted to floats.
		 */
		static bool												TextAsFloats( const std::wstring &_wsText, std::vector<float> &_vResult );

		/**
		 * Converts a wide string to UTF-8.
		 *
		 * \param _wsText The string to convert.
		 * \return Returns the UTF-8 string.
		 */
		static std::string										ToUtf8( const std::wstring &_wsText );

		/**
		 * Converts a UTF-8 string to a wide string.
		 *
		 * \param _sText The string to convert.
		 * \return Returns the wide string.
		 */
		static std::wstring										ToWide( const std::string &_sText );


	protected :
		// == Members.
		CWavEditor												m_weEditor;							/**< The WAV editor (the files and the conversion). */
		std::map<uint32_t, LSN_TRACK>							m_mTracks;							/**< The values of each track, by ID. */
		LSN_TRACK												m_tShown;							/**< The values being shown. */
		uint32_t												m_ui32ShownId = 0;					/**< The ID of the track being shown, or 0. */
		std::vector<uint32_t>									m_vSelected;						/**< The IDs of the selected tracks. */
		uint32_t												m_ui32DefaultTrackId = 0;			/**< The last track that was selected on its own (new tracks copy its values). */
		LSN_TRACK												m_tDefaultTrack;					/**< The values of the default track after it was removed. */
		bool													m_bHaveDefaultTrack = false;		/**< Whether m_tDefaultTrack is valid. */
		LSN_WAV_EDITOR_WINDOW_OPTIONS							m_wewoOptions;						/**< The window options (the output settings and the remembered values). */
		std::filesystem::path									m_pCharacteristicsFolder;			/**< The folder of the saved characteristics. */
		LSN_FIND_LOOPS											m_flFindLoops;						/**< The state of the Find Loop Points dialog. */


		// == Functions.
		/**
		 * Gets the IDs of the tracks being edited:  the shown track, or the selected tracks, or every track if none is selected.
		 *
		 * \return Returns the IDs.
		 */
		std::vector<uint32_t>									EditedTracks() const;

		/**
		 * Gets a track by ID.
		 *
		 * \param _ui32Id The ID of the track.
		 * \return Returns the track, or nullptr.
		 */
		LSN_TRACK *												TrackById( uint32_t _ui32Id );

		/**
		 * Gets a track by ID.
		 *
		 * \param _ui32Id The ID of the track.
		 * \return Returns the track, or nullptr.
		 */
		const LSN_TRACK *										TrackById( uint32_t _ui32Id ) const { return const_cast<CWavEditorModel *>(this)->TrackById( _ui32Id ); }

		/**
		 * Updates the shown values after the selection or the tracks change.
		 */
		void													Refresh();

		/**
		 * Selects the preset that matches the shown characteristics (or Custom).
		 */
		void													UpdatePreset();

		/**
		 * Applies a preset to the shown values and the tracks being edited.
		 *
		 * \param _sPreset The index of the preset.
		 */
		void													ApplyPreset( size_t _sPreset );

		/**
		 * Copies the window options of a track into track values.
		 *
		 * \param _pfOptions The window options of the track.
		 * \param _tTrack Receives the values.
		 */
		static void												LoadTrack( const LSN_WAV_EDITOR_WINDOW_OPTIONS::LSN_PER_FILE &_pfOptions, LSN_TRACK &_tTrack );

		/**
		 * Sets the values of a new track that depend on its file (the start from its metadata, the title, and the actual Hz).
		 *
		 * \param _ui32Id The ID of the track.
		 * \param _tTrack The values to modify.
		 */
		void													InitTrack( uint32_t _ui32Id, LSN_TRACK &_tTrack ) const;

		/**
		 * Copies track values into window options and, optionally, into the values used to create the file.
		 *
		 * \param _ui32Id The ID of the track (for the actual Hz set by the file), or 0.
		 * \param _tTrack The values.
		 * \param _pfOptions Receives the window options.
		 * \param _ppfOutput Optionally receives the values used to create the file.
		 */
		void													SaveTrack( uint32_t _ui32Id, const LSN_TRACK &_tTrack, LSN_WAV_EDITOR_WINDOW_OPTIONS::LSN_PER_FILE &_pfOptions,
			CWavEditor::LSN_PER_FILE * _ppfOutput ) const;

		/**
		 * Fills the values used to create the files from the Output settings.
		 *
		 * \param _oOutput Receives the values.
		 */
		void													SaveOutput( CWavEditor::LSN_OUTPUT &_oOutput ) const;

		/**
		 * Verifies the Sequencing values of a track.
		 *
		 * \param _ui32Id The ID of the track.
		 * \param _tTrack The values.
		 * \param _eError Receives the error.
		 * \return Returns true if the values are valid.
		 */
		bool													VerifySequencing( uint32_t _ui32Id, const LSN_TRACK &_tTrack, LSN_ERROR &_eError ) const;

		/**
		 * Verifies the File Settings values of a track.
		 *
		 * \param _tTrack The values.
		 * \param _eError Receives the error.
		 * \return Returns true if the values are valid.
		 */
		bool													VerifySettings( const LSN_TRACK &_tTrack, LSN_ERROR &_eError ) const;

		/**
		 * Verifies the Output values.
		 *
		 * \param _eError Receives the error.
		 * \return Returns true if the values are valid.
		 */
		bool													VerifyOutput( LSN_ERROR &_eError ) const;

		/**
		 * Gets the pole and zero of the LPF text ("Hz" or "{pole, zero}").
		 *
		 * \param _wsText The text.
		 * \param _fPole Receives the pole.
		 * \param _fZero Receives the zero.
		 * \return Returns true if the text is valid.
		 */
		static bool												LpfAndZero( const std::wstring &_wsText, float &_fPole, float &_fZero );

		/**
		 * Gets the value of a File Settings combo-box item.
		 *
		 * \param _stcField The combo box.
		 * \param _i32Idx The index of the item.
		 * \param _i32Bad The value to return for an invalid index.
		 * \return Returns the value of the item.
		 */
		static int32_t											SetComboValue( LSN_SET_COMBOS _stcField, int32_t _i32Idx, int32_t _i32Bad );

		/**
		 * Gets the index of a File Settings combo-box item by value.
		 *
		 * \param _stcField The combo box.
		 * \param _i32Value The value of the item.
		 * \return Returns the index of the item, or -1.
		 */
		static int32_t											SetComboIndex( LSN_SET_COMBOS _stcField, int32_t _i32Value );

		/**
		 * Gets the value of an Output combo-box item.
		 *
		 * \param _ocField The combo box.
		 * \param _i32Idx The index of the item.
		 * \return Returns the value of the item, or UINT32_MAX for an invalid index.
		 */
		static uint32_t											OutComboValue( LSN_OUT_COMBOS _ocField, int32_t _i32Idx );

		/**
		 * Gets a pointer to an Output text.
		 *
		 * \param _otField The field.
		 * \return Returns the pointer to the text.
		 */
		std::wstring *											OutTextPtr( LSN_OUT_TEXTS _otField );

		/**
		 * Gets a pointer to an Output combo-box value.
		 *
		 * \param _ocField The combo box.
		 * \return Returns the pointer to the value.
		 */
		uint32_t *												OutComboPtr( LSN_OUT_COMBOS _ocField );

		/**
		 * Gets a pointer to an Output check box.
		 *
		 * \param _okField The check box.
		 * \return Returns the pointer to the state.
		 */
		bool *													OutCheckPtr( LSN_OUT_CHECKS _okField );

		/**
		 * Gets the text of a metadata event of the shown track (MetadataText() of the Windows Sequencing page).
		 *
		 * \param _vMetadata The metadata.
		 * \param _sIdx The index of the event.
		 * \return Returns the text.
		 */
		static std::string										MetadataText( const std::vector<CWavEditor::LSN_METADATA> &_vMetadata, size_t _sIdx );

		/**
		 * Gets the file names of the tracks for the title of a group box.
		 *
		 * \param _pcAll The title to use when no track is selected.
		 * \return Returns the UTF-8 title.
		 */
		std::string												GroupTitle( const char * _pcAll ) const;
	};

}
