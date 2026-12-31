#include "LSNPortableWavEditorModel.h"
#include "LSNPortableStrings.h"
#include "LSNPortableCheatsModel.h"
#include "../Utilities/LSNExpression.h"
#include "../Audio/LSNAudioOptions.h"
#include "../File/LSNFileStream.h"
#include "../File/LSNStdFile.h"


#include <algorithm>
#include <cfloat>
#include <climits>
#include <new>
#include <stdexcept>
#include <cmath>
#include <format>
#include <memory>
#include <set>

namespace lsn {

	namespace {

		/** The values of the items of the Actual Hz combo box. */
		const int32_t											g_i32HzValues[] = {
			CWavEditor::LSN_AH_NTSC, CWavEditor::LSN_AH_PAL, CWavEditor::LSN_AH_DENDY, CWavEditor::LSN_AH_PALM, CWavEditor::LSN_AH_PALN,
			CWavEditor::LSN_AH_BY_FILE, CWavEditor::LSN_AH_CUSTOM,
		};

		/** The values of the items of the filter-type combo boxes (Sinc is not offered, as on Windows). */
		const int32_t											g_i32FilterValues[] = { CWavEditor::LSN_F_POLE };

		/** The values of the items of the mains-hum combo box. */
		const uint32_t											g_ui32MainsValues[] = {
			CWavEditor::LSN_MH_XX_BLACK, CWavEditor::LSN_MH_X_BLACK, CWavEditor::LSN_MH_BLACK, CWavEditor::LSN_MH_GREY_00, CWavEditor::LSN_MH_GREY_10,
			CWavEditor::LSN_MH_GREY_20EM, CWavEditor::LSN_MH_WHITE, CWavEditor::LSN_MH_RED, CWavEditor::LSN_MH_GREEN, CWavEditor::LSN_MH_BLUE,
		};

		/** The values of the items of the white-noise combo box. */
		const uint32_t											g_ui32NoiseValues[] = { CWavEditor::LSN_WN_GAUSSIAN, CWavEditor::LSN_WN_UNIFORM };

		/** The values of the items of the format combo box. */
		const uint32_t											g_ui32FormatValues[] = { CWavFile::LSN_F_PCM, CWavFile::LSN_F_IEEE_FLOAT };

		/** The values of the items of the bits combo box. */
		const uint32_t											g_ui32BitsValues[] = { 8, 16, 24, 32 };

		/** The values of the items of the channels combo box. */
		const uint32_t											g_ui32ChannelValues[] = { CWavEditor::LSN_C_MONO, CWavEditor::LSN_C_STEREO, CWavEditor::LSN_C_SURROUND };

		/** The version of the characteristics (.bwc) files. */
		constexpr uint8_t										g_ui8CharacteristicsVersion = 1;

		/** The File Settings texts saved in characteristics files, in file order. */
		const CWavEditorModel::LSN_SET_TEXTS					g_sttCharTexts[] = {
			CWavEditorModel::LSN_STT_VOLUME, CWavEditorModel::LSN_STT_LPF, CWavEditorModel::LSN_STT_LPF_FALLOFF,
			CWavEditorModel::LSN_STT_HPF0, CWavEditorModel::LSN_STT_HPF0_FALLOFF, CWavEditorModel::LSN_STT_HPF1,
			CWavEditorModel::LSN_STT_HPF1_FALLOFF, CWavEditorModel::LSN_STT_HPF2, CWavEditorModel::LSN_STT_HPF2_FALLOFF,
		};

		/** The File Settings combo boxes saved in characteristics files, in file order. */
		const CWavEditorModel::LSN_SET_COMBOS					g_stcCharCombos[] = {
			CWavEditorModel::LSN_STC_LPF_TYPE, CWavEditorModel::LSN_STC_HPF0_TYPE, CWavEditorModel::LSN_STC_HPF1_TYPE, CWavEditorModel::LSN_STC_HPF2_TYPE,
		};

		/** The File Settings check boxes saved in characteristics files, in file order. */
		const CWavEditorModel::LSN_SET_CHECKS					g_stkCharChecks[] = {
			CWavEditorModel::LSN_STK_LOCK, CWavEditorModel::LSN_STK_INVERT, CWavEditorModel::LSN_STK_LPF, CWavEditorModel::LSN_STK_HPF0,
			CWavEditorModel::LSN_STK_HPF1, CWavEditorModel::LSN_STK_HPF2, CWavEditorModel::LSN_STK_RF1, CWavEditorModel::LSN_STK_RF2,
			CWavEditorModel::LSN_STK_SUNSOFT_5B,
		};

		/**
		 * Formats a localized UTF-8 string with arguments.
		 *
		 * \param _pcFormat The std::format string.
		 * \param _aArgs The arguments.
		 * \return Returns the formatted string, or the format string if formatting failed.
		 */
		template <typename ... _tArgs>
		std::string												Format( const char * _pcFormat, const _tArgs &... _aArgs ) {
			try {
				return std::vformat( std::string_view( _pcFormat ), std::make_format_args( _aArgs... ) );
			}
			catch ( ... ) { return std::string( _pcFormat ); }
		}

		/**
		 * Formats a time as the Windows window does ("{:.35g}").
		 *
		 * \param _dTime The time.
		 * \return Returns the text.
		 */
		std::wstring											TimeText( double _dTime ) {
			try {
				return std::format( L"{:.35g}", _dTime );
			}
			catch ( ... ) { return std::wstring(); }
		}

	}

	// == Functions.
	/**
	 * Prepares the model with the saved window options.
	 *
	 * \param _wewoOptions The saved WAV Editor window options.
	 * \param _pCharacteristicsFolder The folder of the saved characteristics (.bwc files).
	 */
	void CWavEditorModel::Init( const LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoOptions, const std::filesystem::path &_pCharacteristicsFolder ) {
		m_wewoOptions = _wewoOptions;
		m_pCharacteristicsFolder = _pCharacteristicsFolder;
		// The shown values are remembered in the first entry.
		if ( m_wewoOptions.vPerFileOptions.empty() ) { m_wewoOptions.vPerFileOptions.resize( 1 ); }
		LoadTrack( m_wewoOptions.vPerFileOptions[0], m_tShown );
		// As on Windows, the track-specific values start empty.
		m_tShown.wsSeqText[LSN_SQT_START] = L"0";
		m_tShown.wsSeqText[LSN_SQT_STOP].clear();
		m_tShown.wsSetText[LSN_STT_TITLE].clear();
		m_tShown.i32SeqCombo[LSN_SQC_START] = m_tShown.i32SeqCombo[LSN_SQC_STOP] = -1;
		m_ui32ShownId = 0;
		UpdatePreset();
	}

	/**
	 * Gets the window options (for saving):  the values of the shown track, the output settings, and the folders.
	 *
	 * \return Returns the window options.
	 */
	LSN_WAV_EDITOR_WINDOW_OPTIONS CWavEditorModel::WindowOptions() {
		try {
			if ( m_wewoOptions.vPerFileOptions.empty() ) { m_wewoOptions.vPerFileOptions.resize( 1 ); }
			// The values of the shown track (or the controls when there are no tracks) are remembered for the next time.
			const LSN_TRACK * ptTrack = m_ui32ShownId ? TrackById( m_ui32ShownId ) : nullptr;
			if ( ptTrack ) { SaveTrack( m_ui32ShownId, (*ptTrack), m_wewoOptions.vPerFileOptions[0], nullptr ); }
			else if ( m_mTracks.empty() ) { SaveTrack( 0, m_tShown, m_wewoOptions.vPerFileOptions[0], nullptr ); }
			LSN_WAV_EDITOR_WINDOW_OPTIONS wewoRet = m_wewoOptions;
			// Only the remembered values are kept, not the files.
			wewoRet.vPerFileOptions.resize( 1 );
			wewoRet.vPerFileOptions[0].vWavPaths.clear();
			wewoRet.vPerFileOptions[0].vWavInputPaths.clear();
			wewoRet.vPerFileOptions[0].wsMetaPath.clear();
			return wewoRet;
		}
		catch ( ... ) { return m_wewoOptions; }
	}

	/**
	 * Adds WAV files (with their appended files and metadata, found automatically).
	 *
	 * \param _vPaths The UTF-8 paths of the files.
	 * \return Returns the UTF-8 names of the files that could not be loaded (one per line), or an empty string.
	 */
	std::string CWavEditorModel::AddWavFiles( const std::vector<std::string> &_vPaths ) {
		std::string sFailed;
		try {
			for ( const auto & sPath : _vPaths ) {
				std::wstring wsPath = ToWide( sPath );
				m_wewoOptions.wsLastWavFolder = std::filesystem::path( wsPath ).parent_path().wstring();
				uint32_t ui32Id = m_weEditor.AddWavFileSet( wsPath );
				if ( !ui32Id ) {
					if ( sFailed.size() ) { sFailed += "\n"; }
					sFailed += sPath;
					continue;
				}
				// New tracks copy the last track that was selected on its own, else the values being shown.
				LSN_TRACK tTrack;
				const LSN_TRACK * ptDefault = (m_ui32DefaultTrackId && m_ui32DefaultTrackId != ui32Id) ? TrackById( m_ui32DefaultTrackId ) : nullptr;
				if ( ptDefault ) { tTrack = (*ptDefault); }
				else if ( m_bHaveDefaultTrack ) { tTrack = m_tDefaultTrack; }
				else if ( m_mTracks.empty() ) {
					tTrack = m_tShown;
					// Mixed values cannot be copied.
					if ( tTrack.i32StartMod < 0 ) { tTrack.i32StartMod = LSN_SST_EXACT; }
					if ( tTrack.i32StopMod < 0 ) { tTrack.i32StopMod = LSN_SST_EXACT; }
					if ( tTrack.i32Loop < 0 ) { tTrack.i32Loop = 0; }
					for ( auto & i8Check : tTrack.i8SetCheck ) {
						if ( i8Check == LSN_CS_MIXED ) { i8Check = LSN_CS_OFF; }
					}
				}
				else { LoadTrack( m_wewoOptions.vPerFileOptions.size() ? m_wewoOptions.vPerFileOptions[0] : LSN_WAV_EDITOR_WINDOW_OPTIONS::LSN_PER_FILE(), tTrack ); }
				InitTrack( ui32Id, tTrack );
				m_mTracks[ui32Id] = std::move( tTrack );
			}
		}
		catch ( ... ) {
			sFailed = CPortableStrings::m_pcOutOfMemory;
		}
		Refresh();
		return sFailed;
	}

	/**
	 * Loads a metadata file for the first selected track, replacing any metadata it has.
	 *
	 * \param _sPath The UTF-8 path of the metadata file.
	 * \return Returns true if the metadata was loaded.
	 */
	bool CWavEditorModel::SetMetadata( const std::string &_sPath ) {
		if ( m_vSelected.empty() ) { return false; }
		uint32_t ui32Id = m_vSelected[0];
		if ( !m_weEditor.SetMetadata( ui32Id, ToWide( _sPath ) ) ) { return false; }
		try {
			m_wewoOptions.wsLastMetaFolder = std::filesystem::path( reinterpret_cast<const char8_t *>(_sPath.c_str()) ).parent_path().wstring();
		}
		catch ( ... ) {}
		// As when the metadata is found automatically, the start is set to the first logged event and the old selections are cleared.
		auto pwfsSet = m_weEditor.WavById( ui32Id );
		LSN_TRACK * ptTrack = TrackById( ui32Id );
		if ( pwfsSet && ptTrack && pwfsSet->vMetadata.size() ) {
			ptTrack->i32SeqCombo[LSN_SQC_START] = 0;
			ptTrack->wsSeqText[LSN_SQT_START] = TimeText( pwfsSet->vMetadata[0].dTime );
			ptTrack->i32SeqCombo[LSN_SQC_STOP] = -1;
		}
		Refresh();
		return true;
	}

	/**
	 * Gets the path of the WAV file of the first selected track (the folder in which to look for its metadata).
	 *
	 * \return Returns the UTF-8 path, or an empty string if no track is selected.
	 */
	std::string CWavEditorModel::FirstSelectedPath() const {
		if ( m_vSelected.empty() ) { return std::string(); }
		auto pwfsSet = const_cast<CWavEditor &>(m_weEditor).WavById( m_vSelected[0] );
		return pwfsSet ? ToUtf8( pwfsSet->wfFile.wsPath ) : std::string();
	}

	/**
	 * Removes the selected tracks.
	 */
	void CWavEditorModel::RemoveSelected() {
		for ( auto ui32Id : m_vSelected ) {
			m_weEditor.RemoveFile( ui32Id );
			if ( ui32Id == m_ui32DefaultTrackId ) {
				// Keep its values so that new tracks can still copy them.
				const LSN_TRACK * ptTrack = TrackById( ui32Id );
				if ( ptTrack ) {
					try {
						m_tDefaultTrack = (*ptTrack);
						m_bHaveDefaultTrack = true;
					}
					catch ( ... ) {}
				}
				m_ui32DefaultTrackId = 0;
			}
			m_mTracks.erase( ui32Id );
		}
		m_vSelected.clear();
		Refresh();
	}

	/**
	 * Moves the selected tracks up or down by one.
	 *
	 * \param _bUp If true, the tracks move up, otherwise down.
	 */
	void CWavEditorModel::MoveSelected( bool _bUp ) {
		try {
			std::vector<uint32_t> vOrder;
			for ( size_t I = 0; I < m_weEditor.Total(); ++I ) {
				auto pwfsSet = m_weEditor.WavByIdx( I );
				if ( pwfsSet ) { vOrder.push_back( pwfsSet->ui32Id ); }
			}
			std::set<uint32_t> sSelected( m_vSelected.begin(), m_vSelected.end() );
			if ( _bUp ) {
				for ( size_t I = 1; I < vOrder.size(); ++I ) {
					if ( sSelected.count( vOrder[I] ) && !sSelected.count( vOrder[I-1] ) ) { std::swap( vOrder[I], vOrder[I-1] ); }
				}
			}
			else {
				for ( size_t I = vOrder.size(); I-- > 1; ) {
					if ( sSelected.count( vOrder[I-1] ) && !sSelected.count( vOrder[I] ) ) { std::swap( vOrder[I], vOrder[I-1] ); }
				}
			}
			m_weEditor.Order( vOrder );
		}
		catch ( ... ) {}
	}

	/**
	 * Gets the rows of the Files list, in order.
	 *
	 * \return Returns the rows.
	 */
	std::vector<CWavEditorModel::LSN_FILE_ROW> CWavEditorModel::FileRows() const {
		std::vector<LSN_FILE_ROW> vRet;
		try {
			auto & weEditor = const_cast<CWavEditor &>(m_weEditor);
			for ( size_t I = 0; I < weEditor.Total(); ++I ) {
				auto pwfsSet = weEditor.WavByIdx( I );
				if ( !pwfsSet ) { continue; }
				LSN_FILE_ROW frRow;
				frRow.ui32Id = pwfsSet->ui32Id;
				frRow.sName = ToUtf8( std::filesystem::path( pwfsSet->wfFile.wsPath ).filename().wstring() );
				const auto & fcFormat = pwfsSet->wfFile.fcFormat;
				const double dHz = fcFormat.uiSampleRate ? double( fcFormat.uiSampleRate ) : 1.0;
				if ( pwfsSet->vExtensions.size() ) {
					frRow.sDetails = Format( CPortableStrings::m_pcWeMultiFilesDesc, fcFormat.uiNumChannels, pwfsSet->wfFile.ui64Samples / dHz,
						fcFormat.uiSampleRate, pwfsSet->ui64FullSampleCnt / dHz );
					for ( const auto & wfExt : pwfsSet->vExtensions ) {
						const double dExtHz = wfExt.fcFormat.uiSampleRate ? double( wfExt.fcFormat.uiSampleRate ) : 1.0;
						frRow.vExtensions.emplace_back( ToUtf8( std::filesystem::path( wfExt.wsPath ).filename().wstring() ),
							Format( CPortableStrings::m_pcWeFilesDesc, wfExt.fcFormat.uiNumChannels, wfExt.ui64Samples / dExtHz, wfExt.fcFormat.uiSampleRate ) );
					}
				}
				else {
					frRow.sDetails = Format( CPortableStrings::m_pcWeFilesDesc, fcFormat.uiNumChannels, pwfsSet->wfFile.ui64Samples / dHz, fcFormat.uiSampleRate );
				}
				vRet.push_back( std::move( frRow ) );
			}
		}
		catch ( ... ) {}
		return vRet;
	}

	/**
	 * Sets the selected tracks and shows their values.
	 *
	 * \param _vIds The IDs of the selected tracks.
	 */
	void CWavEditorModel::SetSelection( const std::vector<uint32_t> &_vIds ) {
		try {
			m_vSelected.clear();
			for ( auto ui32Id : _vIds ) {
				if ( m_mTracks.count( ui32Id ) && std::find( m_vSelected.begin(), m_vSelected.end(), ui32Id ) == m_vSelected.end() ) {
					m_vSelected.push_back( ui32Id );
				}
			}
		}
		catch ( ... ) { m_vSelected.clear(); }
		Refresh();
	}

	/**
	 * Gets the title of the Sequencing group box.
	 *
	 * \return Returns the UTF-8 title.
	 */
	std::string CWavEditorModel::SequencingTitle() const {
		if ( m_ui32ShownId ) { return CPortableStrings::m_pcWeSequencing; }
		return GroupTitle( CPortableStrings::m_pcWeSequencingAll );
	}

	/**
	 * Gets the title of the File Settings group box.
	 *
	 * \return Returns the UTF-8 title.
	 */
	std::string CWavEditorModel::SettingsTitle() const {
		if ( m_ui32ShownId ) { return CPortableStrings::m_pcWeFileSettings; }
		return GroupTitle( CPortableStrings::m_pcWeFileSettingsAll );
	}

	/**
	 * Gets the derived state of the Sequencing page.
	 *
	 * \return Returns the state.
	 */
	CWavEditorModel::LSN_SEQ_STATE CWavEditorModel::SequencingState() const {
		LSN_SEQ_STATE ssRet;
		ssRet.bLooping = m_tShown.i32Loop == 1;
		auto pwfsSet = m_ui32ShownId ? const_cast<CWavEditor &>(m_weEditor).WavById( m_ui32ShownId ) : nullptr;
		ssRet.bHasMetadata = pwfsSet && pwfsSet->wsMetaPath.size() && pwfsSet->vMetadata.size();
		if ( !pwfsSet || !pwfsSet->wfFile.fcFormat.uiSampleRate ) { return ssRet; }
		const double dHz = double( pwfsSet->wfFile.fcFormat.uiSampleRate );
		const double dFullEnd = double( pwfsSet->ui64FullSampleCnt ) / dHz;
		double dStart, dEnd;
		if ( !TextAsDouble( m_tShown.wsSeqText[LSN_SQT_START], dStart ) || !TextAsDouble( m_tShown.wsSeqText[LSN_SQT_STOP], dEnd ) ) { return ssRet; }
		dStart = std::max( dStart, 0.0 );
		if ( ssRet.bLooping ) {
			double dDelay, dFade;
			if ( !TextAsDouble( m_tShown.wsSeqText[LSN_SQT_PRE_FADE], dDelay ) || !TextAsDouble( m_tShown.wsSeqText[LSN_SQT_FADE], dFade ) ) { return ssRet; }
			dEnd = std::max( dStart, dEnd );
			dDelay = std::max( dDelay, 0.0 );
			dFade = std::max( dFade, 0.0 );
			double dTotalLen = (dEnd - dStart) + dDelay + dFade;
			dTotalLen = std::round( dTotalLen * dHz ) / dHz;
			ssRet.sDescription = Format( CPortableStrings::m_pcWeLoopDesc1Track, dStart, dEnd - dStart, dDelay, dFade, dTotalLen );
			ssRet.bWarning = dTotalLen > (dFullEnd - dStart);
		}
		else {
			dEnd = std::round( dEnd * dHz ) / dHz;
			dEnd = std::max( dStart, dEnd );
			ssRet.sDescription = Format( CPortableStrings::m_pcWeOneShotDesc1Track, dStart, dEnd - dStart );
			ssRet.bWarning = dEnd > dFullEnd;
		}
		return ssRet;
	}

	/**
	 * Gets the number of metadata events of the shown track.
	 *
	 * \return Returns the number of metadata events, or 0.
	 */
	size_t CWavEditorModel::MetadataCount() const {
		auto pwfsSet = m_ui32ShownId ? const_cast<CWavEditor &>(m_weEditor).WavById( m_ui32ShownId ) : nullptr;
		return (pwfsSet && pwfsSet->wsMetaPath.size()) ? pwfsSet->vMetadata.size() : 0;
	}

	/**
	 * Gets the text of a metadata event of the shown track.
	 *
	 * \param _sIdx The index of the event.
	 * \return Returns the UTF-8 text of the event.
	 */
	std::string CWavEditorModel::MetadataItem( size_t _sIdx ) const {
		auto pwfsSet = m_ui32ShownId ? const_cast<CWavEditor &>(m_weEditor).WavById( m_ui32ShownId ) : nullptr;
		if ( !pwfsSet || _sIdx >= pwfsSet->vMetadata.size() ) { return std::string(); }
		return MetadataText( pwfsSet->vMetadata, _sIdx );
	}

	/**
	 * Sets a Sequencing text.
	 *
	 * \param _sqtField The field.
	 * \param _sText The UTF-8 text.
	 */
	void CWavEditorModel::SetSeqText( LSN_SEQ_TEXTS _sqtField, const std::string &_sText ) {
		if ( size_t( _sqtField ) >= LSN_SQT_TOTAL ) { return; }
		try {
			std::wstring wsText = ToWide( _sText );
			m_tShown.wsSeqText[_sqtField] = wsText;
			for ( auto ui32Id : EditedTracks() ) {
				LSN_TRACK * ptTrack = TrackById( ui32Id );
				if ( ptTrack ) { ptTrack->wsSeqText[_sqtField] = wsText; }
			}
		}
		catch ( ... ) {}
	}

	/**
	 * Selects a metadata event for the Start Time or Stop Time (the time of the event becomes the text of the field).
	 *
	 * \param _sqcField The combo box.
	 * \param _i32Idx The index of the event.
	 */
	void CWavEditorModel::SetSeqCombo( LSN_SEQ_COMBOS _sqcField, int32_t _i32Idx ) {
		if ( size_t( _sqcField ) >= LSN_SQC_TOTAL ) { return; }
		m_tShown.i32SeqCombo[_sqcField] = _i32Idx;
		for ( auto ui32Id : EditedTracks() ) {
			LSN_TRACK * ptTrack = TrackById( ui32Id );
			if ( ptTrack ) { ptTrack->i32SeqCombo[_sqcField] = _i32Idx; }
		}
		auto pwfsSet = m_ui32ShownId ? m_weEditor.WavById( m_ui32ShownId ) : nullptr;
		if ( pwfsSet && _i32Idx >= 0 && size_t( _i32Idx ) < pwfsSet->vMetadata.size() ) {
			SetSeqText( _sqcField == LSN_SQC_START ? LSN_SQT_START : LSN_SQT_STOP, ToUtf8( TimeText( pwfsSet->vMetadata[size_t( _i32Idx )].dTime ) ) );
		}
	}

	/**
	 * Sets the start modifier.
	 *
	 * \param _sstMod The LSN_START_STOP_TIME value.
	 */
	void CWavEditorModel::SetStartMod( LSN_START_STOP_TIME _sstMod ) {
		m_tShown.i32StartMod = int32_t( _sstMod );
		for ( auto ui32Id : EditedTracks() ) {
			LSN_TRACK * ptTrack = TrackById( ui32Id );
			if ( ptTrack ) { ptTrack->i32StartMod = int32_t( _sstMod ); }
		}
	}

	/**
	 * Sets the stop modifier.
	 *
	 * \param _sstMod The LSN_START_STOP_TIME value.
	 */
	void CWavEditorModel::SetStopMod( LSN_START_STOP_TIME _sstMod ) {
		m_tShown.i32StopMod = int32_t( _sstMod );
		for ( auto ui32Id : EditedTracks() ) {
			LSN_TRACK * ptTrack = TrackById( ui32Id );
			if ( ptTrack ) { ptTrack->i32StopMod = int32_t( _sstMod ); }
		}
	}

	/**
	 * Sets whether the tracks loop.
	 *
	 * \param _bLoop True for looping, false for one-shot.
	 */
	void CWavEditorModel::SetLoop( bool _bLoop ) {
		m_tShown.i32Loop = _bLoop ? 1 : 0;
		for ( auto ui32Id : EditedTracks() ) {
			LSN_TRACK * ptTrack = TrackById( ui32Id );
			if ( ptTrack ) { ptTrack->i32Loop = _bLoop ? 1 : 0; }
		}
	}

	/**
	 * Sets a File Settings text.
	 *
	 * \param _sttField The field.
	 * \param _sText The UTF-8 text.
	 */
	void CWavEditorModel::SetSetText( LSN_SET_TEXTS _sttField, const std::string &_sText ) {
		if ( size_t( _sttField ) >= LSN_STT_TOTAL ) { return; }
		try {
			std::wstring wsText = ToWide( _sText );
			m_tShown.wsSetText[_sttField] = wsText;
			for ( auto ui32Id : EditedTracks() ) {
				LSN_TRACK * ptTrack = TrackById( ui32Id );
				if ( ptTrack ) { ptTrack->wsSetText[_sttField] = wsText; }
			}
		}
		catch ( ... ) {}
		UpdatePreset();
	}

	/**
	 * Sets a File Settings combo-box selection.  Selecting a preset applies it.
	 *
	 * \param _stcField The combo box.
	 * \param _i32Idx The index of the item.
	 */
	void CWavEditorModel::SetSetCombo( LSN_SET_COMBOS _stcField, int32_t _i32Idx ) {
		if ( size_t( _stcField ) >= LSN_STC_TOTAL ) { return; }
		m_tShown.i32SetCombo[_stcField] = _i32Idx;
		for ( auto ui32Id : EditedTracks() ) {
			LSN_TRACK * ptTrack = TrackById( ui32Id );
			if ( ptTrack ) { ptTrack->i32SetCombo[_stcField] = _i32Idx; }
		}
		if ( _stcField == LSN_STC_PRESET && _i32Idx >= 0 && size_t( _i32Idx ) < LSN_AUDIO_OPTIONS::PresetTotal() ) {
			ApplyPreset( size_t( _i32Idx ) );
		}
		UpdatePreset();
	}

	/**
	 * Sets a File Settings check box.
	 *
	 * \param _stkField The check box.
	 * \param _bChecked Whether it is checked.
	 */
	void CWavEditorModel::SetSetCheck( LSN_SET_CHECKS _stkField, bool _bChecked ) {
		if ( size_t( _stkField ) >= LSN_STK_TOTAL ) { return; }
		auto aSet = [&]( LSN_TRACK &_tTrack ) {
			_tTrack.i8SetCheck[_stkField] = _bChecked ? LSN_CS_ON : LSN_CS_OFF;
			// RF 1 and RF 2 are mutually exclusive.
			if ( _bChecked && _stkField == LSN_STK_RF1 ) { _tTrack.i8SetCheck[LSN_STK_RF2] = LSN_CS_OFF; }
			if ( _bChecked && _stkField == LSN_STK_RF2 ) { _tTrack.i8SetCheck[LSN_STK_RF1] = LSN_CS_OFF; }
		};
		aSet( m_tShown );
		for ( auto ui32Id : EditedTracks() ) {
			LSN_TRACK * ptTrack = TrackById( ui32Id );
			if ( ptTrack ) { aSet( (*ptTrack) ); }
		}
		UpdatePreset();
	}

	/**
	 * Applies the shown characteristics, file-name prefix and postfix, and metadata to every other track.
	 */
	void CWavEditorModel::ApplyToAll() {
		static const LSN_SET_COMBOS stcCombos[] = { LSN_STC_PRESET, LSN_STC_LPF_TYPE, LSN_STC_HPF0_TYPE, LSN_STC_HPF1_TYPE, LSN_STC_HPF2_TYPE };
		static const LSN_SET_TEXTS sttTexts[] = {
			LSN_STT_PREFIX, LSN_STT_POSTFIX, LSN_STT_VOLUME, LSN_STT_LPF, LSN_STT_LPF_FALLOFF, LSN_STT_HPF0, LSN_STT_HPF0_FALLOFF, LSN_STT_HPF1,
			LSN_STT_HPF1_FALLOFF, LSN_STT_HPF2, LSN_STT_HPF2_FALLOFF, LSN_STT_ARTIST, LSN_STT_ALBUM, LSN_STT_YEAR, LSN_STT_COMMENT,
		};
		try {
			for ( auto & aTrack : m_mTracks ) {
				if ( aTrack.first == m_ui32ShownId ) { continue; }
				for ( auto stcThis : stcCombos ) { aTrack.second.i32SetCombo[stcThis] = m_tShown.i32SetCombo[stcThis]; }
				for ( auto sttThis : sttTexts ) { aTrack.second.wsSetText[sttThis] = m_tShown.wsSetText[sttThis]; }
				for ( size_t I = 0; I < LSN_STK_TOTAL; ++I ) {
					// A mixed check box is unchecked (as an indeterminate check box reads as unchecked on Windows).
					aTrack.second.i8SetCheck[I] = m_tShown.i8SetCheck[I] == LSN_CS_ON ? LSN_CS_ON : LSN_CS_OFF;
				}
				if ( aTrack.second.i8SetCheck[LSN_STK_RF1] == LSN_CS_ON ) { aTrack.second.i8SetCheck[LSN_STK_RF2] = LSN_CS_OFF; }
			}
		}
		catch ( ... ) {}
		Refresh();
	}

	/**
	 * Determines whether a File Settings text field is enabled.
	 *
	 * \param _sttField The field.
	 * \return Returns true if the field is enabled.
	 */
	bool CWavEditorModel::SetTextEnabled( LSN_SET_TEXTS _sttField ) const {
		switch ( _sttField ) {
			case LSN_STT_HZ : { return SetComboValue( LSN_STC_HZ, m_tShown.i32SetCombo[LSN_STC_HZ], 0 ) == CWavEditor::LSN_AH_CUSTOM; }
			case LSN_STT_LPF_FALLOFF : { return SetComboValue( LSN_STC_LPF_TYPE, m_tShown.i32SetCombo[LSN_STC_LPF_TYPE], 0 ) == CWavEditor::LSN_F_SINC; }
			case LSN_STT_HPF0_FALLOFF : { return SetComboValue( LSN_STC_HPF0_TYPE, m_tShown.i32SetCombo[LSN_STC_HPF0_TYPE], 0 ) == CWavEditor::LSN_F_SINC; }
			case LSN_STT_HPF1_FALLOFF : { return SetComboValue( LSN_STC_HPF1_TYPE, m_tShown.i32SetCombo[LSN_STC_HPF1_TYPE], 0 ) == CWavEditor::LSN_F_SINC; }
			case LSN_STT_HPF2_FALLOFF : { return SetComboValue( LSN_STC_HPF2_TYPE, m_tShown.i32SetCombo[LSN_STC_HPF2_TYPE], 0 ) == CWavEditor::LSN_F_SINC; }
			default : { return true; }
		}
	}

	/**
	 * Gets the items of a File Settings combo box.
	 *
	 * \param _stcField The combo box.
	 * \return Returns the UTF-8 texts of the items.
	 */
	std::vector<std::string> CWavEditorModel::SetComboItems( LSN_SET_COMBOS _stcField ) {
		std::vector<std::string> vRet;
		try {
			switch ( _stcField ) {
				case LSN_STC_HZ : {
					vRet = { CPortableStrings::m_pcWeNtscHz, CPortableStrings::m_pcWePalHz, CPortableStrings::m_pcWeDendyHz, CPortableStrings::m_pcWePalMHz,
						CPortableStrings::m_pcWePalNHz, CPortableStrings::m_pcWeSetByFile, CPortableStrings::m_pcWeAoCustom };
					break;
				}
				case LSN_STC_PRESET : {
					for ( size_t I = 0; I < LSN_AUDIO_OPTIONS::PresetTotal(); ++I ) {
						vRet.push_back( ToUtf8( LSN_AUDIO_OPTIONS::s_apProfiles[I].wsName ) );
					}
					vRet.push_back( CPortableStrings::m_pcWeAoCustom );
					break;
				}
				default : {
					vRet = { CPortableStrings::m_pcWePole };
				}
			}
		}
		catch ( ... ) { vRet.clear(); }
		return vRet;
	}

	/**
	 * Gets the folder in which to start browsing for a characteristics file:  the folder from which one was last saved or loaded, or else the
	 *	folder of the saved characteristics.
	 *
	 * \return Returns the UTF-8 folder.
	 */
	std::string CWavEditorModel::CharacteristicsStartFolder() const {
		try {
			std::error_code ecErr;
			const std::filesystem::path pFolder = (!m_wewoOptions.wsLastCharacteristicsFolder.empty() &&
				std::filesystem::is_directory( m_wewoOptions.wsLastCharacteristicsFolder, ecErr )) ? std::filesystem::path( m_wewoOptions.wsLastCharacteristicsFolder ) :
				m_pCharacteristicsFolder;
			const std::u8string u8Folder = pFolder.u8string();
			return std::string( u8Folder.begin(), u8Folder.end() );
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Gets the folder in which to start browsing for a metadata file:  the folder from which one was last loaded, or else the folder of the
	 *	WAV file.
	 *
	 * \param _sWav The UTF-8 path of the WAV file to which the metadata belongs.
	 * \return Returns the UTF-8 folder.
	 */
	std::string CWavEditorModel::MetadataFolder( const std::string &_sWav ) const {
		try {
			const std::filesystem::path pFolder = !m_wewoOptions.wsLastMetaFolder.empty() ? std::filesystem::path( m_wewoOptions.wsLastMetaFolder ) :
				std::filesystem::path( reinterpret_cast<const char8_t *>(_sWav.c_str()) ).parent_path();
			const std::u8string u8Folder = pFolder.u8string();
			return std::string( u8Folder.begin(), u8Folder.end() );
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Saves the shown characteristics to a file.
	 *
	 * \param _sPath The UTF-8 path of the file.
	 * \return Returns the UTF-8 error, or an empty string.
	 */
	std::string CWavEditorModel::SaveCharacteristics( const std::string &_sPath ) {
		try {
			std::filesystem::path pPath( reinterpret_cast<const char8_t *>(_sPath.c_str()) );
			if ( !pPath.has_extension() ) { pPath += ".bwc"; }
			std::error_code ecErr;
			std::filesystem::create_directories( pPath.parent_path(), ecErr );
			CStdFile sfFile;
			if ( !sfFile.Create( pPath.u16string().c_str() ) ) { return CPortableStrings::m_pcWeGenFailedToCreateFile; }
			m_wewoOptions.wsLastCharacteristicsFolder = pPath.parent_path().wstring();
			CFileStream sStream( sfFile );
			bool bOk = sStream.WriteUi8( 'B' ) && sStream.WriteUi8( 'W' ) && sStream.WriteUi8( 'C' ) && sStream.WriteUi8( 'H' ) &&
				sStream.WriteUi8( g_ui8CharacteristicsVersion );
			for ( size_t I = 0; I < std::size( g_sttCharTexts ) && bOk; ++I ) { bOk = sStream.WriteStringU16( m_tShown.wsSetText[g_sttCharTexts[I]] ); }
			for ( size_t I = 0; I < std::size( g_stcCharCombos ) && bOk; ++I ) {
				bOk = sStream.WriteUi8( uint8_t( SetComboValue( g_stcCharCombos[I], m_tShown.i32SetCombo[g_stcCharCombos[I]], CWavEditor::LSN_F_POLE ) ) );
			}
			for ( size_t I = 0; I < std::size( g_stkCharChecks ) && bOk; ++I ) { bOk = sStream.WriteBool( m_tShown.i8SetCheck[g_stkCharChecks[I]] == LSN_CS_ON ); }
			return bOk ? std::string() : std::string( CPortableStrings::m_pcFailedToWriteFile );
		}
		catch ( ... ) { return CPortableStrings::m_pcOutOfMemory; }
	}

	/**
	 * Loads characteristics from a file into the tracks being edited.
	 *
	 * \param _sPath The UTF-8 path of the file.
	 * \return Returns the UTF-8 error, or an empty string.
	 */
	std::string CWavEditorModel::LoadCharacteristics( const std::string &_sPath ) {
		try {
			std::filesystem::path pPath( reinterpret_cast<const char8_t *>(_sPath.c_str()) );
			CStdFile sfFile;
			if ( !sfFile.Open( pPath.u16string().c_str() ) ) { return CPortableStrings::m_pcFailedToOpenFile; }
			m_wewoOptions.wsLastCharacteristicsFolder = pPath.parent_path().wstring();
			CFileStream sStream( sfFile );
			// Read everything before changing anything.
			uint8_t ui8Header[5];
			for ( auto & ui8This : ui8Header ) {
				if ( !sStream.ReadUi8( ui8This ) ) { return CPortableStrings::m_pcWeGenFailedToReadFromFile; }
			}
			if ( ui8Header[0] != 'B' || ui8Header[1] != 'W' || ui8Header[2] != 'C' || ui8Header[3] != 'H' ||
				ui8Header[4] == 0 || ui8Header[4] > g_ui8CharacteristicsVersion ) { return CPortableStrings::m_pcWeGenInvalidFileFormat; }
			std::wstring wsTexts[std::size( g_sttCharTexts )];
			uint8_t ui8Types[std::size( g_stcCharCombos )];
			bool bChecks[std::size( g_stkCharChecks )];
			bool bOk = true;
			for ( size_t I = 0; I < std::size( wsTexts ) && bOk; ++I ) { bOk = sStream.ReadStringU16( wsTexts[I] ); }
			for ( size_t I = 0; I < std::size( ui8Types ) && bOk; ++I ) { bOk = sStream.ReadUi8( ui8Types[I] ); }
			for ( size_t I = 0; I < std::size( bChecks ) && bOk; ++I ) { bOk = sStream.ReadBool( bChecks[I] ); }
			if ( !bOk ) { return CPortableStrings::m_pcWeGenFailedToReadFromFile; }

			// As with the presets, a checked Lock Volume keeps the current volume (and stays checked).
			const bool bLockVolume = m_tShown.i8SetCheck[LSN_STK_LOCK] == LSN_CS_ON;
			std::vector<uint32_t> vEdited = EditedTracks();
			auto aApply = [&]( LSN_TRACK &_tTrack ) {
				for ( size_t I = 0; I < std::size( g_sttCharTexts ); ++I ) {
					if ( bLockVolume && g_sttCharTexts[I] == LSN_STT_VOLUME ) { continue; }
					_tTrack.wsSetText[g_sttCharTexts[I]] = wsTexts[I];
				}
				for ( size_t I = 0; I < std::size( g_stcCharCombos ); ++I ) {
					int32_t i32Sel = SetComboIndex( g_stcCharCombos[I], int32_t( ui8Types[I] ) );
					if ( i32Sel < 0 ) { i32Sel = SetComboIndex( g_stcCharCombos[I], CWavEditor::LSN_F_POLE ); }
					_tTrack.i32SetCombo[g_stcCharCombos[I]] = i32Sel;
				}
				for ( size_t I = 0; I < std::size( g_stkCharChecks ); ++I ) {
					bool bChecked = bChecks[I];
					if ( bLockVolume && g_stkCharChecks[I] == LSN_STK_LOCK ) { bChecked = true; }
					_tTrack.i8SetCheck[g_stkCharChecks[I]] = bChecked ? LSN_CS_ON : LSN_CS_OFF;
				}
				// The values no longer match a preset.
				_tTrack.i32SetCombo[LSN_STC_PRESET] = SetComboIndex( LSN_STC_PRESET, -1 );
			};
			aApply( m_tShown );
			for ( auto ui32Id : vEdited ) {
				LSN_TRACK * ptTrack = TrackById( ui32Id );
				if ( ptTrack ) { aApply( (*ptTrack) ); }
			}
			UpdatePreset();
			return std::string();
		}
		catch ( ... ) { return CPortableStrings::m_pcOutOfMemory; }
	}

	/**
	 * Gets an Output text.
	 *
	 * \param _otField The field.
	 * \return Returns the UTF-8 text.
	 */
	std::string CWavEditorModel::OutText( LSN_OUT_TEXTS _otField ) const {
		const std::wstring * pwsText = const_cast<CWavEditorModel *>(this)->OutTextPtr( _otField );
		return pwsText ? ToUtf8( (*pwsText) ) : std::string();
	}

	/**
	 * Sets an Output text.
	 *
	 * \param _otField The field.
	 * \param _sText The UTF-8 text.
	 */
	void CWavEditorModel::SetOutText( LSN_OUT_TEXTS _otField, const std::string &_sText ) {
		std::wstring * pwsText = OutTextPtr( _otField );
		if ( pwsText ) {
			try {
				(*pwsText) = ToWide( _sText );
			}
			catch ( ... ) {}
		}
	}

	/**
	 * Gets an Output combo-box selection.
	 *
	 * \param _ocField The combo box.
	 * \return Returns the index of the selected item, or -1.
	 */
	int32_t CWavEditorModel::OutCombo( LSN_OUT_COMBOS _ocField ) const {
		const uint32_t * pui32Value = const_cast<CWavEditorModel *>(this)->OutComboPtr( _ocField );
		if ( !pui32Value ) { return -1; }
		const size_t sTotal = OutComboItems( _ocField ).size();
		for ( size_t I = 0; I < sTotal; ++I ) {
			if ( OutComboValue( _ocField, int32_t( I ) ) == (*pui32Value) ) { return int32_t( I ); }
		}
		// An unknown value shows the default item (as FillComboBox() does on Windows).
		static const uint32_t ui32Defaults[LSN_OC_TOTAL] = { CWavEditor::LSN_MH_BLACK, CWavEditor::LSN_WN_GAUSSIAN, CWavFile::LSN_F_PCM, 16, CWavEditor::LSN_C_MONO };
		for ( size_t I = 0; I < sTotal; ++I ) {
			if ( OutComboValue( _ocField, int32_t( I ) ) == ui32Defaults[_ocField] ) { return int32_t( I ); }
		}
		return -1;
	}

	/**
	 * Sets an Output combo-box selection.
	 *
	 * \param _ocField The combo box.
	 * \param _i32Idx The index of the item.
	 */
	void CWavEditorModel::SetOutCombo( LSN_OUT_COMBOS _ocField, int32_t _i32Idx ) {
		uint32_t * pui32Value = OutComboPtr( _ocField );
		const uint32_t ui32Value = OutComboValue( _ocField, _i32Idx );
		if ( pui32Value && ui32Value != UINT32_MAX ) { (*pui32Value) = ui32Value; }
	}

	/**
	 * Gets an Output check box.
	 *
	 * \param _okField The check box.
	 * \return Returns true if it is checked.
	 */
	bool CWavEditorModel::OutCheck( LSN_OUT_CHECKS _okField ) const {
		const bool * pbCheck = const_cast<CWavEditorModel *>(this)->OutCheckPtr( _okField );
		return pbCheck && (*pbCheck);
	}

	/**
	 * Sets an Output check box.
	 *
	 * \param _okField The check box.
	 * \param _bChecked Whether it is checked.
	 */
	void CWavEditorModel::SetOutCheck( LSN_OUT_CHECKS _okField, bool _bChecked ) {
		bool * pbCheck = OutCheckPtr( _okField );
		if ( pbCheck ) { (*pbCheck) = _bChecked; }
	}

	/**
	 * Gets the master-volume mode.
	 *
	 * \return Returns the LSN_VOLUME_MODES value.
	 */
	CWavEditorModel::LSN_VOLUME_MODES CWavEditorModel::VolumeMode() const {
		if ( m_wewoOptions.bAbsolute ) { return LSN_VM_ABSOLUTE; }
		if ( m_wewoOptions.bNormalize ) { return LSN_VM_NORMALIZE; }
		return LSN_VM_LOUDNESS;
	}

	/**
	 * Sets the master-volume mode.
	 *
	 * \param _vmMode The LSN_VOLUME_MODES value.
	 */
	void CWavEditorModel::SetVolumeMode( LSN_VOLUME_MODES _vmMode ) {
		m_wewoOptions.bAbsolute = _vmMode == LSN_VM_ABSOLUTE;
		m_wewoOptions.bNormalize = _vmMode == LSN_VM_NORMALIZE;
		m_wewoOptions.bLoudness = _vmMode == LSN_VM_LOUDNESS;
	}

	/**
	 * Determines whether an Output control is enabled.
	 *
	 * \param _ocField The combo box (LSN_OC_MAINS, LSN_OC_NOISE, and LSN_OC_BITS depend on other controls).
	 * \return Returns true if the combo box is enabled.
	 */
	bool CWavEditorModel::OutComboEnabled( LSN_OUT_COMBOS _ocField ) const {
		switch ( _ocField ) {
			case LSN_OC_MAINS : { return m_wewoOptions.bMainsHum; }
			case LSN_OC_NOISE : { return m_wewoOptions.bWhiteNoise; }
			case LSN_OC_BITS : { return m_wewoOptions.ui32OutFormat == CWavFile::LSN_F_PCM; }
			default : { return true; }
		}
	}

	/**
	 * Determines whether Dither is enabled (16-bit PCM).
	 *
	 * \return Returns true if Dither is enabled.
	 */
	bool CWavEditorModel::DitherEnabled() const {
		return m_wewoOptions.ui32OutFormat == CWavFile::LSN_F_PCM && m_wewoOptions.ui32OutBits == 16;
	}

	/**
	 * Gets the items of an Output combo box.
	 *
	 * \param _ocField The combo box.
	 * \return Returns the UTF-8 texts of the items.
	 */
	std::vector<std::string> CWavEditorModel::OutComboItems( LSN_OUT_COMBOS _ocField ) {
		try {
			switch ( _ocField ) {
				case LSN_OC_MAINS : {
					return { CPortableStrings::m_pcWeXxBlack, CPortableStrings::m_pcWeXBlack, CPortableStrings::m_pcWeBlack, CPortableStrings::m_pcWeGrey00,
						CPortableStrings::m_pcWeGrey10, CPortableStrings::m_pcWeGrey20em, CPortableStrings::m_pcWeWhite, CPortableStrings::m_pcWeRed,
						CPortableStrings::m_pcWeGreen, CPortableStrings::m_pcWeBlue };
				}
				case LSN_OC_NOISE : { return { CPortableStrings::m_pcWeGaussian, CPortableStrings::m_pcWeUniform }; }
				case LSN_OC_FORMAT : { return { CPortableStrings::m_pcWeWavPcm, CPortableStrings::m_pcWeWavIeeeFloat }; }
				case LSN_OC_BITS : { return { "8", "16", "24", "32" }; }
				case LSN_OC_CHANNELS : { return { CPortableStrings::m_pcWeMono, CPortableStrings::m_pcWeStereo, CPortableStrings::m_pcWeSurround }; }
				default : { return {}; }
			}
		}
		catch ( ... ) { return {}; }
	}

	/**
	 * Verifies every page and track.  On an error the bad track is selected (and shown).
	 *
	 * \param _eError Receives the error.
	 * \return Returns true if everything is valid.
	 */
	bool CWavEditorModel::Verify( LSN_ERROR &_eError ) {
		_eError = LSN_ERROR();
		try {
			if ( !VerifyOutput( _eError ) ) { return false; }
			for ( size_t I = 0; I < m_weEditor.Total(); ++I ) {
				auto pwfsSet = m_weEditor.WavByIdx( I );
				const LSN_TRACK * ptTrack = pwfsSet ? TrackById( pwfsSet->ui32Id ) : nullptr;
				if ( !ptTrack ) { continue; }
				if ( !VerifySequencing( pwfsSet->ui32Id, (*ptTrack), _eError ) || !VerifySettings( (*ptTrack), _eError ) ) {
					// Show the bad track's values so the bad field can be fixed.
					_eError.ui32Track = pwfsSet->ui32Id;
					SetSelection( { pwfsSet->ui32Id } );
					return false;
				}
			}
			return true;
		}
		catch ( ... ) {
			_eError.sMessage = CPortableStrings::m_pcWeGenInternalError;
			return false;
		}
	}

	/**
	 * Verifies everything and creates the output files.
	 *
	 * \param _eError Receives the error (Verify() errors, or an error from creating the files in sMessage).
	 * \return Returns true if the files were created.
	 */
	bool CWavEditorModel::Export( LSN_ERROR &_eError ) {
		if ( !Verify( _eError ) ) { return false; }
		try {
			std::vector<CWavEditor::LSN_PER_FILE> vPerFile;
			CWavEditor::LSN_OUTPUT oOutput;
			SaveOutput( oOutput );
			for ( auto & aTrack : m_mTracks ) {
				LSN_WAV_EDITOR_WINDOW_OPTIONS::LSN_PER_FILE pfTmp;
				CWavEditor::LSN_PER_FILE pfFile;
				pfFile.ui32Id = aTrack.first;
				SaveTrack( aTrack.first, aTrack.second, pfTmp, &pfFile );
				vPerFile.push_back( std::move( pfFile ) );
			}
			m_weEditor.SetParms( vPerFile, oOutput );
			std::wstring wsError;
			if ( !m_weEditor.Execute( wsError ) ) {
				_eError.sMessage = ToUtf8( wsError );
				return false;
			}
			return true;
		}
		catch ( const std::bad_alloc & ) {
			_eError.sMessage = CPortableStrings::m_pcOutOfMemory;
			return false;
		}
		catch ( const std::exception &_eException ) {
			_eError.sMessage = _eException.what();
			return false;
		}
		catch ( ... ) {
			_eError.sMessage = CPortableStrings::m_pcWeGenInternalError;
			return false;
		}
	}

	/**
	 * Saves the project to a .bwav file.
	 *
	 * \param _sPath The UTF-8 path of the file.
	 * \return Returns the UTF-8 error, or an empty string.
	 */
	std::string CWavEditorModel::SaveProject( const std::string &_sPath ) {
		try {
			std::filesystem::path pPath( reinterpret_cast<const char8_t *>(_sPath.c_str()) );
			m_wewoOptions.wsLastProjectsFolder = pPath.parent_path().wstring();
			if ( !pPath.has_extension() ) { pPath += ".bwav"; }
			m_wewoOptions.wsLastProjectName = pPath.stem().wstring();

			LSN_WAV_EDITOR_WINDOW_OPTIONS wewoSaveMe = m_wewoOptions;
			if ( !m_weEditor.SaveToStruct( wewoSaveMe ) ) { return CPortableStrings::m_pcWeGenInternalError; }
			for ( size_t I = 0; I < wewoSaveMe.vPerFileOptions.size(); ++I ) {
				auto pwfsSet = m_weEditor.WavByIdx( I );
				const LSN_TRACK * ptTrack = pwfsSet ? TrackById( pwfsSet->ui32Id ) : nullptr;
				if ( !ptTrack ) { return CPortableStrings::m_pcWeGenInternalError; }
				SaveTrack( pwfsSet->ui32Id, (*ptTrack), wewoSaveMe.vPerFileOptions[I], nullptr );
			}

			std::error_code ecErr;
			if ( !std::filesystem::create_directories( pPath.parent_path(), ecErr ) && ecErr ) { return CPortableStrings::m_pcWeGenFailedToCreateDirectories; }
			CStdFile sfFile;
			if ( !sfFile.Create( pPath.u16string().c_str() ) ) { return CPortableStrings::m_pcWeGenFailedToCreateFile; }
			CFileStream sStream( sfFile );
			if ( !sStream.WriteUi8( 'B' ) || !sStream.WriteUi8( 'W' ) || !sStream.WriteUi8( 'A' ) || !sStream.WriteUi8( 'V' ) ||
				!sStream.WriteUi8( LSN_WAV_EDITOR_VERSION ) || !wewoSaveMe.Save( sStream ) ) {
				return CPortableStrings::m_pcFailedToWriteFile;
			}
			return std::string();
		}
		catch ( ... ) { return CPortableStrings::m_pcOutOfMemory; }
	}

	/**
	 * Reads a project file (without changing the tracks).
	 *
	 * \param _sPath The UTF-8 path of the file.
	 * \param _wewoProject Receives the project.
	 * \return Returns the UTF-8 error, or an empty string.
	 */
	std::string CWavEditorModel::ReadProject( const std::string &_sPath, LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoProject ) {
		try {
			std::filesystem::path pPath( reinterpret_cast<const char8_t *>(_sPath.c_str()) );
			CStdFile sfFile;
			if ( !sfFile.Open( pPath.u16string().c_str() ) ) { return CPortableStrings::m_pcFailedToOpenFile; }
			CFileStream sStream( sfFile );
			const uint8_t ui8Header[] = { 'B', 'W', 'A', 'V' };
			for ( auto ui8Expected : ui8Header ) {
				uint8_t ui8Tmp;
				if ( !sStream.ReadUi8( ui8Tmp ) ) { return CPortableStrings::m_pcWeGenFailedToReadFromFile; }
				if ( ui8Tmp != ui8Expected ) { return CPortableStrings::m_pcWeGenInvalidFileFormat; }
			}
			uint8_t ui8Version;
			if ( !sStream.ReadUi8( ui8Version ) ) { return CPortableStrings::m_pcWeGenFailedToReadFromFile; }
			if ( ui8Version > LSN_WAV_EDITOR_VERSION ) { return CPortableStrings::m_pcWeGenUnsupportedVersion; }
			if ( !_wewoProject.Load( sStream, ui8Version ) ) { return CPortableStrings::m_pcWeGenInvalidFileFormat; }
			return std::string();
		}
		catch ( ... ) { return CPortableStrings::m_pcOutOfMemory; }
	}

	/**
	 * Replaces the tracks and output settings with those of a project read by ReadProject().
	 *
	 * \param _wewoProject The project.
	 * \return Returns the UTF-8 error, or an empty string.
	 */
	std::string CWavEditorModel::LoadProject( const LSN_WAV_EDITOR_WINDOW_OPTIONS &_wewoProject ) {
		try {
			if ( !m_weEditor.LoadFromStruct( _wewoProject ) ) {
				m_mTracks.clear();
				m_vSelected.clear();
				Refresh();
				return CPortableStrings::m_pcWeFailedToLoadProject;
			}
			// Keep the values of the default track for new tracks.
			const LSN_TRACK * ptDefault = m_ui32DefaultTrackId ? TrackById( m_ui32DefaultTrackId ) : nullptr;
			if ( ptDefault ) {
				m_tDefaultTrack = (*ptDefault);
				m_bHaveDefaultTrack = true;
			}
			m_ui32DefaultTrackId = 0;
			m_mTracks.clear();
			m_vSelected.clear();
			for ( size_t I = 0; I < _wewoProject.vPerFileOptions.size(); ++I ) {
				auto pwfsSet = m_weEditor.WavByIdx( I );
				if ( !pwfsSet ) { break; }
				LSN_TRACK tTrack;
				LoadTrack( _wewoProject.vPerFileOptions[I], tTrack );
				m_mTracks[pwfsSet->ui32Id] = std::move( tTrack );
			}
			// The output settings (the folders of this window are kept).
			const std::wstring wsLastWav = m_wewoOptions.wsLastWavFolder, wsLastMeta = m_wewoOptions.wsLastMetaFolder, wsLastProjects = m_wewoOptions.wsLastProjectsFolder;
			const std::wstring wsLastProjectName = m_wewoOptions.wsLastProjectName, wsLastCharacteristics = m_wewoOptions.wsLastCharacteristicsFolder;
			auto vRemembered = m_wewoOptions.vPerFileOptions;
			m_wewoOptions = _wewoProject;
			m_wewoOptions.vPerFileOptions = vRemembered;
			m_wewoOptions.wsLastWavFolder = wsLastWav;
			m_wewoOptions.wsLastMetaFolder = wsLastMeta;
			m_wewoOptions.wsLastProjectsFolder = wsLastProjects;
			m_wewoOptions.wsLastProjectName = wsLastProjectName;
			m_wewoOptions.wsLastCharacteristicsFolder = wsLastCharacteristics;
			Refresh();
			return std::string();
		}
		catch ( ... ) {
			Refresh();
			return CPortableStrings::m_pcOutOfMemory;
		}
	}

	/**
	 * Searches for loops in the metadata of the shown track, using the texts of FindLoops().
	 *
	 * \param _sError Receives the UTF-8 error.
	 * \param _i32Field Receives the bad field (0 = start, 1 = loop, 2 = loops, 3 = range, 4 = mismatches), or -1.
	 * \return Returns the UTF-8 summary of the search, or an empty string on error.
	 */
	std::string CWavEditorModel::FindLoopsSearch( std::string &_sError, int32_t &_i32Field ) {
		_sError.clear();
		_i32Field = -1;
		m_flFindLoops.vResults.clear();
		auto pwfsSet = m_ui32ShownId ? m_weEditor.WavById( m_ui32ShownId ) : nullptr;
		if ( !pwfsSet || pwfsSet->wsMetaPath.empty() || pwfsSet->vMetadata.empty() ) {
			_sError = CPortableStrings::m_pcWeFlNoMetadata;
			return std::string();
		}
		const std::string * psTexts[] = { &m_flFindLoops.sStart, &m_flFindLoops.sLoop, &m_flFindLoops.sLoops, &m_flFindLoops.sRange, &m_flFindLoops.sMismatch };
		const char * pcErrors[] = { CPortableStrings::m_pcWeFlErrStart, CPortableStrings::m_pcWeFlErrLoop, CPortableStrings::m_pcWeFlErrLoops,
			CPortableStrings::m_pcWeFlErrRange, CPortableStrings::m_pcWeFlErrMismatch };
		double dValues[5];
		for ( size_t I = 0; I < std::size( dValues ); ++I ) {
			if ( !TextAsDouble( ToWide( (*psTexts[I]) ), dValues[I] ) || std::isnan( dValues[I] ) ) {
				_sError = pcErrors[I];
				_i32Field = int32_t( I );
				return std::string();
			}
		}
		if ( !(dValues[2] >= 1.0 && dValues[2] < 1000000.0) ) {
			_sError = pcErrors[2];
			_i32Field = 2;
			return std::string();
		}
		if ( !(dValues[3] >= 0.0) ) {
			_sError = pcErrors[3];
			_i32Field = 3;
			return std::string();
		}
		if ( !(dValues[4] >= 0.0 && dValues[4] <= 100.0) ) {
			_sError = pcErrors[4];
			_i32Field = 4;
			return std::string();
		}
		if ( !CWavEditor::FindLoops( pwfsSet->vMetadata, dValues[0], dValues[1], dValues[3], uint32_t( std::floor( dValues[2] ) ), dValues[4], m_flFindLoops.vResults ) ) {
			m_flFindLoops.vResults.clear();
			_sError = CPortableStrings::m_pcOutOfMemory;
			return std::string();
		}
		if ( m_flFindLoops.vResults.empty() ) { return CCheatsModel::Lines( CPortableStrings::m_pcWeFlNoneFound ); }
		return Format( CPortableStrings::m_pcWeFlFound, m_flFindLoops.vResults.size() );
	}

	/**
	 * Gets the text of a result of the loop search.
	 *
	 * \param _sIdx The index of the result.
	 * \return Returns the UTF-8 text.
	 */
	std::string CWavEditorModel::FindLoopsResult( size_t _sIdx ) const {
		auto pwfsSet = m_ui32ShownId ? const_cast<CWavEditor &>(m_weEditor).WavById( m_ui32ShownId ) : nullptr;
		if ( !pwfsSet || _sIdx >= m_flFindLoops.vResults.size() ) { return std::string(); }
		const auto & lrRange = m_flFindLoops.vResults[_sIdx];
		if ( lrRange.sStart >= pwfsSet->vMetadata.size() || lrRange.sEnd >= pwfsSet->vMetadata.size() ) { return std::string(); }
		return std::string( CPortableStrings::m_pcWeFlItemStart ) + " " + MetadataText( pwfsSet->vMetadata, lrRange.sStart ) + "    " +
			CPortableStrings::m_pcWeFlItemEnd + " " + MetadataText( pwfsSet->vMetadata, lrRange.sEnd );
	}

	/**
	 * Gets the details of a result of the loop search.
	 *
	 * \param _sIdx The index of the result.
	 * \return Returns the UTF-8 details.
	 */
	std::string CWavEditorModel::FindLoopsDetails( size_t _sIdx ) const {
		auto pwfsSet = m_ui32ShownId ? const_cast<CWavEditor &>(m_weEditor).WavById( m_ui32ShownId ) : nullptr;
		if ( !pwfsSet || _sIdx >= m_flFindLoops.vResults.size() ) { return std::string(); }
		const auto & lrRange = m_flFindLoops.vResults[_sIdx];
		const auto & vMeta = pwfsSet->vMetadata;
		if ( lrRange.sStart >= vMeta.size() || lrRange.sLoop >= vMeta.size() || lrRange.sEnd >= vMeta.size() ) { return std::string(); }
		try {
			return std::string( CPortableStrings::m_pcWeFlItemStart ) + " " + MetadataText( vMeta, lrRange.sStart ) + "\n" +
				CPortableStrings::m_pcWeFlFirstLoop + " " + MetadataText( vMeta, lrRange.sLoop ) + "\n" +
				CPortableStrings::m_pcWeFlItemEnd + " " + MetadataText( vMeta, lrRange.sEnd ) + "\n" +
				Format( CPortableStrings::m_pcWeFlDetails, vMeta[lrRange.sLoop].dTime - vMeta[lrRange.sStart].dTime, lrRange.sLoop - lrRange.sStart,
					vMeta[lrRange.sEnd].dTime - vMeta[lrRange.sStart].dTime, lrRange.sMismatches );
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Gets the text shown beside a Find Loop Points field:  its value in seconds or "(Invalid Expression)".
	 *
	 * \param _sText The UTF-8 text of the field.
	 * \return Returns the UTF-8 text.
	 */
	std::string CWavEditorModel::FindLoopsSeconds( const std::string &_sText ) {
		if ( _sText.find_first_not_of( " \t\r\n" ) == std::string::npos ) { return std::string(); }
		double dVal;
		if ( TextAsDouble( ToWide( _sText ), dVal ) && !std::isnan( dVal ) ) { return Format( CPortableStrings::m_pcWeFlSeconds, dVal ); }
		return CPortableStrings::m_pcWeFlInvalid;
	}

	/**
	 * Applies a result of the loop search:  its end becomes the Stop Time.
	 *
	 * \param _sIdx The index of the result.
	 */
	void CWavEditorModel::FindLoopsApply( size_t _sIdx ) {
		auto pwfsSet = m_ui32ShownId ? m_weEditor.WavById( m_ui32ShownId ) : nullptr;
		if ( !pwfsSet || _sIdx >= m_flFindLoops.vResults.size() ) { return; }
		const size_t sEnd = m_flFindLoops.vResults[_sIdx].sEnd;
		if ( sEnd >= pwfsSet->vMetadata.size() ) { return; }
		// The combo box holds one item per metadata entry, in order, so the entry index is the item index.
		SetSeqCombo( LSN_SQC_STOP, int32_t( sEnd ) );
	}

	/**
	 * Evaluates text as an expression with a numeric result.
	 *
	 * \param _wsText The text to evaluate.
	 * \param _dResult Receives the result.
	 * \return Returns true if the text is a valid expression with a numeric result.
	 */
	bool CWavEditorModel::TextAsDouble( const std::wstring &_wsText, double &_dResult ) {
		return CExpression::AsDouble( ToUtf8( _wsText ), _dResult );
	}

	/**
	 * Evaluates text as an expression whose result is a number or a vector of numbers.
	 *
	 * \param _wsText The text to evaluate.
	 * \param _vResult Receives the values.
	 * \return Returns true if the text is a valid expression whose result can be converted to floats.
	 */
	bool CWavEditorModel::TextAsFloats( const std::wstring &_wsText, std::vector<float> &_vResult ) {
		return CExpression::AsFloats( ToUtf8( _wsText ), _vResult );
	}

	/**
	 * Converts a wide string to UTF-8.
	 *
	 * \param _wsText The string to convert.
	 * \return Returns the UTF-8 string.
	 */
	std::string CWavEditorModel::ToUtf8( const std::wstring &_wsText ) {
		try {
			std::string sRet;
			sRet.reserve( _wsText.size() );
			for ( size_t I = 0; I < _wsText.size(); ++I ) {
				uint32_t ui32Char = uint32_t( _wsText[I] );
				// UTF-16 surrogate pairs (wchar_t is 16 bits on Windows; streams can also produce them).
				if ( ui32Char >= 0xD800 && ui32Char <= 0xDBFF && I + 1 < _wsText.size() ) {
					uint32_t ui32Low = uint32_t( _wsText[I+1] );
					if ( ui32Low >= 0xDC00 && ui32Low <= 0xDFFF ) {
						ui32Char = 0x10000 + ((ui32Char - 0xD800) << 10) + (ui32Low - 0xDC00);
						++I;
					}
				}
				if ( ui32Char < 0x80 ) { sRet.push_back( char( ui32Char ) ); }
				else if ( ui32Char < 0x800 ) {
					sRet.push_back( char( 0xC0 | (ui32Char >> 6) ) );
					sRet.push_back( char( 0x80 | (ui32Char & 0x3F) ) );
				}
				else if ( ui32Char < 0x10000 ) {
					sRet.push_back( char( 0xE0 | (ui32Char >> 12) ) );
					sRet.push_back( char( 0x80 | ((ui32Char >> 6) & 0x3F) ) );
					sRet.push_back( char( 0x80 | (ui32Char & 0x3F) ) );
				}
				else {
					sRet.push_back( char( 0xF0 | (ui32Char >> 18) ) );
					sRet.push_back( char( 0x80 | ((ui32Char >> 12) & 0x3F) ) );
					sRet.push_back( char( 0x80 | ((ui32Char >> 6) & 0x3F) ) );
					sRet.push_back( char( 0x80 | (ui32Char & 0x3F) ) );
				}
			}
			return sRet;
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Converts a UTF-8 string to a wide string.
	 *
	 * \param _sText The string to convert.
	 * \return Returns the wide string.
	 */
	std::wstring CWavEditorModel::ToWide( const std::string &_sText ) {
		try {
			std::wstring wsRet;
			wsRet.reserve( _sText.size() );
			for ( size_t I = 0; I < _sText.size(); ) {
				uint8_t ui8Lead = uint8_t( _sText[I] );
				uint32_t ui32Char;
				size_t sLen;
				if ( ui8Lead < 0x80 ) { ui32Char = ui8Lead; sLen = 1; }
				else if ( (ui8Lead & 0xE0) == 0xC0 ) { ui32Char = ui8Lead & 0x1F; sLen = 2; }
				else if ( (ui8Lead & 0xF0) == 0xE0 ) { ui32Char = ui8Lead & 0x0F; sLen = 3; }
				else if ( (ui8Lead & 0xF8) == 0xF0 ) { ui32Char = ui8Lead & 0x07; sLen = 4; }
				else { ui32Char = 0xFFFD; sLen = 1; }
				if ( I + sLen > _sText.size() ) { ui32Char = 0xFFFD; sLen = _sText.size() - I; }
				else {
					for ( size_t J = 1; J < sLen; ++J ) { ui32Char = (ui32Char << 6) | (uint8_t( _sText[I+J] ) & 0x3F); }
				}
				I += sLen;
				if constexpr ( sizeof( wchar_t ) == 2 ) {
					if ( ui32Char >= 0x10000 ) {
						ui32Char -= 0x10000;
						wsRet.push_back( wchar_t( 0xD800 | (ui32Char >> 10) ) );
						wsRet.push_back( wchar_t( 0xDC00 | (ui32Char & 0x3FF) ) );
						continue;
					}
				}
				wsRet.push_back( wchar_t( ui32Char ) );
			}
			return wsRet;
		}
		catch ( ... ) { return std::wstring(); }
	}

	/**
	 * Gets the IDs of the tracks being edited:  the shown track, or the selected tracks, or every track if none is selected.
	 *
	 * \return Returns the IDs.
	 */
	std::vector<uint32_t> CWavEditorModel::EditedTracks() const {
		std::vector<uint32_t> vRet;
		try {
			if ( m_ui32ShownId ) {
				vRet.push_back( m_ui32ShownId );
				return vRet;
			}
			if ( m_vSelected.size() ) { return m_vSelected; }
			for ( const auto & aTrack : m_mTracks ) { vRet.push_back( aTrack.first ); }
		}
		catch ( ... ) { vRet.clear(); }
		return vRet;
	}

	/**
	 * Gets a track by ID.
	 *
	 * \param _ui32Id The ID of the track.
	 * \return Returns the track, or nullptr.
	 */
	CWavEditorModel::LSN_TRACK * CWavEditorModel::TrackById( uint32_t _ui32Id ) {
		auto aFound = m_mTracks.find( _ui32Id );
		return aFound == m_mTracks.end() ? nullptr : &aFound->second;
	}

	/**
	 * Updates the shown values after the selection or the tracks change.
	 */
	void CWavEditorModel::Refresh() {
		try {
			// Drop selected tracks that no longer exist.
			m_vSelected.erase( std::remove_if( m_vSelected.begin(), m_vSelected.end(), [this]( uint32_t _ui32Id ) { return !m_mTracks.count( _ui32Id ); } ),
				m_vSelected.end() );
			if ( m_vSelected.size() == 1 ) {
				// A single track:  show its values.
				m_ui32ShownId = m_vSelected[0];
				m_ui32DefaultTrackId = m_ui32ShownId;
				m_tShown = m_mTracks[m_ui32ShownId];
				// Selections refer to the metadata of the track.
				const size_t sMeta = MetadataCount();
				for ( auto & i32Sel : m_tShown.i32SeqCombo ) {
					if ( i32Sel >= 0 && size_t( i32Sel ) >= sMeta ) { i32Sel = -1; }
				}
				UpdatePreset();
				return;
			}
			m_ui32ShownId = 0;
			std::vector<uint32_t> vEdited = EditedTracks();
			// With no tracks the values keep their values, which are saved as the defaults for new tracks.
			if ( vEdited.empty() ) { return; }
			const LSN_TRACK & tFirst = m_mTracks[vEdited[0]];
			m_tShown = tFirst;
			for ( size_t I = 1; I < vEdited.size(); ++I ) {
				const LSN_TRACK & tThis = m_mTracks[vEdited[I]];
				for ( size_t J = 0; J < LSN_SQT_TOTAL; ++J ) {
					if ( m_tShown.wsSeqText[J] != tThis.wsSeqText[J] ) { m_tShown.wsSeqText[J].clear(); }
				}
				if ( m_tShown.i32StartMod != tThis.i32StartMod ) { m_tShown.i32StartMod = -1; }
				if ( m_tShown.i32StopMod != tThis.i32StopMod ) { m_tShown.i32StopMod = -1; }
				if ( m_tShown.i32Loop != tThis.i32Loop ) { m_tShown.i32Loop = -1; }
				for ( size_t J = 0; J < LSN_STT_TOTAL; ++J ) {
					if ( m_tShown.wsSetText[J] != tThis.wsSetText[J] ) { m_tShown.wsSetText[J].clear(); }
				}
				for ( size_t J = 0; J < LSN_STC_TOTAL; ++J ) {
					if ( m_tShown.i32SetCombo[J] != tThis.i32SetCombo[J] ) { m_tShown.i32SetCombo[J] = -1; }
				}
				for ( size_t J = 0; J < LSN_STK_TOTAL; ++J ) {
					if ( m_tShown.i8SetCheck[J] != tThis.i8SetCheck[J] ) { m_tShown.i8SetCheck[J] = LSN_CS_MIXED; }
				}
			}
			// The metadata combo boxes belong to a single track.
			m_tShown.i32SeqCombo[LSN_SQC_START] = m_tShown.i32SeqCombo[LSN_SQC_STOP] = -1;
			UpdatePreset();
		}
		catch ( ... ) {}
	}

	/**
	 * Selects the preset that matches the shown characteristics (or Custom).
	 */
	void CWavEditorModel::UpdatePreset() {
		const LSN_TRACK & tShown = m_tShown;
		for ( auto i8Check : tShown.i8SetCheck ) {
			if ( i8Check == LSN_CS_MIXED ) { return; }
		}
		LSN_AUDIO_PROFILE apProfile;
		apProfile.bLpfEnable = tShown.i8SetCheck[LSN_STK_LPF] == LSN_CS_ON;
		apProfile.bHpf0Enable = tShown.i8SetCheck[LSN_STK_HPF0] == LSN_CS_ON;
		apProfile.bHpf1Enable = tShown.i8SetCheck[LSN_STK_HPF1] == LSN_CS_ON;
		apProfile.bHpf2Enable = tShown.i8SetCheck[LSN_STK_HPF2] == LSN_CS_ON;
		apProfile.bInvert = tShown.i8SetCheck[LSN_STK_INVERT] == LSN_CS_ON;
		apProfile.bSunsoft5b = tShown.i8SetCheck[LSN_STK_SUNSOFT_5B] == LSN_CS_ON;
		const bool bLockVolume = tShown.i8SetCheck[LSN_STK_LOCK] == LSN_CS_ON;
		double dVal;
		if ( !TextAsDouble( tShown.wsSetText[LSN_STT_VOLUME], dVal ) ) { return; }
		apProfile.fVolume = float( dVal );
		if ( !LpfAndZero( tShown.wsSetText[LSN_STT_LPF], apProfile.fLpf, apProfile.fZero ) ) { return; }
		if ( !TextAsDouble( tShown.wsSetText[LSN_STT_HPF0], dVal ) ) { return; }
		apProfile.fHpf0 = float( dVal );
		if ( !TextAsDouble( tShown.wsSetText[LSN_STT_HPF1], dVal ) ) { return; }
		apProfile.fHpf1 = float( dVal );
		if ( !TextAsDouble( tShown.wsSetText[LSN_STT_HPF2], dVal ) ) { return; }
		apProfile.fHpf2 = float( dVal );
		int32_t i32Sel = -1;
		for ( auto I = LSN_AUDIO_OPTIONS::PresetTotal(); I--; ) {
			const auto & apThis = LSN_AUDIO_OPTIONS::s_apProfiles[I];
			if ( apThis.bLpfEnable == apProfile.bLpfEnable &&
				apThis.bHpf0Enable == apProfile.bHpf0Enable &&
				apThis.bHpf1Enable == apProfile.bHpf1Enable &&
				apThis.bHpf2Enable == apProfile.bHpf2Enable &&
				apThis.bInvert == apProfile.bInvert &&
				apThis.bSunsoft5b == apProfile.bSunsoft5b &&
				(!apProfile.bLpfEnable || apThis.fLpf == apProfile.fLpf) &&
				(!apProfile.bLpfEnable || apThis.fZero == apProfile.fZero) &&
				(!apProfile.bHpf0Enable || apThis.fHpf0 == apProfile.fHpf0) &&
				(!apProfile.bHpf1Enable || apThis.fHpf1 == apProfile.fHpf1) &&
				(!apProfile.bHpf2Enable || apThis.fHpf2 == apProfile.fHpf2) &&
				(bLockVolume || apThis.fVolume == apProfile.fVolume) ) {
				i32Sel = int32_t( I );
				break;
			}
		}
		m_tShown.i32SetCombo[LSN_STC_PRESET] = SetComboIndex( LSN_STC_PRESET, i32Sel );
	}

	/**
	 * Applies a preset to the shown values and the tracks being edited.
	 *
	 * \param _sPreset The index of the preset.
	 */
	void CWavEditorModel::ApplyPreset( size_t _sPreset ) {
		if ( _sPreset >= LSN_AUDIO_OPTIONS::PresetTotal() ) { return; }
		try {
			const auto & apProfile = LSN_AUDIO_OPTIONS::s_apProfiles[_sPreset];
			if ( apProfile.fZero != 0.0f ) { SetSetText( LSN_STT_LPF, std::format( "{{{:.27},{:.27}}}", apProfile.fLpf, apProfile.fZero ) ); }
			else { SetSetText( LSN_STT_LPF, std::format( "{:.27}", apProfile.fLpf ) ); }
			SetSetText( LSN_STT_HPF0, std::format( "{:.27}", apProfile.fHpf0 ) );
			SetSetText( LSN_STT_HPF1, std::format( "{:.27}", apProfile.fHpf1 ) );
			SetSetText( LSN_STT_HPF2, std::format( "{:.27}", apProfile.fHpf2 ) );
			const bool bLockVolume = m_tShown.i8SetCheck[LSN_STK_LOCK] == LSN_CS_ON;
			if ( !bLockVolume ) { SetSetText( LSN_STT_VOLUME, std::format( "{:.27}", apProfile.fVolume ) ); }
			SetSetCheck( LSN_STK_LOCK, bLockVolume );
			SetSetCheck( LSN_STK_INVERT, apProfile.bInvert );
			SetSetCheck( LSN_STK_LPF, apProfile.bLpfEnable );
			SetSetCheck( LSN_STK_HPF0, apProfile.bHpf0Enable );
			SetSetCheck( LSN_STK_HPF1, apProfile.bHpf1Enable );
			SetSetCheck( LSN_STK_HPF2, apProfile.bHpf2Enable );
			SetSetCheck( LSN_STK_RF2, apProfile.fmFilterMode == LSN_FM_RF_2 );
			SetSetCheck( LSN_STK_RF1, apProfile.fmFilterMode == LSN_FM_RF_1 );
			SetSetCheck( LSN_STK_SUNSOFT_5B, apProfile.bSunsoft5b );
		}
		catch ( ... ) {}
	}

	/**
	 * Copies the window options of a track into track values.
	 *
	 * \param _pfOptions The window options of the track.
	 * \param _tTrack Receives the values.
	 */
	void CWavEditorModel::LoadTrack( const LSN_WAV_EDITOR_WINDOW_OPTIONS::LSN_PER_FILE &_pfOptions, LSN_TRACK &_tTrack ) {
		_tTrack.wsSeqText[LSN_SQT_START] = _pfOptions.wsStartTime;
		_tTrack.wsSeqText[LSN_SQT_STOP] = _pfOptions.wsStopTime;
		_tTrack.wsSeqText[LSN_SQT_PRE_FADE] = _pfOptions.wsPreFadeDur;
		_tTrack.wsSeqText[LSN_SQT_FADE] = _pfOptions.wsFadeDur;
		_tTrack.wsSeqText[LSN_SQT_OPEN_SILENCE] = _pfOptions.wsOpeningSilence;
		_tTrack.wsSeqText[LSN_SQT_TRAIL_SILENCE] = _pfOptions.wsTrailingSilence;
		_tTrack.i32SeqCombo[LSN_SQC_START] = _pfOptions.i32StartSelection;
		_tTrack.i32SeqCombo[LSN_SQC_STOP] = _pfOptions.i32EndSelection;
		_tTrack.i32StartMod = std::clamp<int32_t>( _pfOptions.i32StartMod, LSN_SST_EXACT, LSN_SST_SNAP );
		_tTrack.i32StopMod = std::clamp<int32_t>( _pfOptions.i32StopMod, LSN_SST_EXACT, LSN_SST_SNAP );
		_tTrack.i32Loop = _pfOptions.bLoop ? 1 : 0;

		_tTrack.wsSetText[LSN_STT_TITLE] = _pfOptions.wsTitle;
		_tTrack.wsSetText[LSN_STT_PREFIX] = _pfOptions.wsTitlePreFix;
		_tTrack.wsSetText[LSN_STT_POSTFIX] = _pfOptions.wsTitlePostFix;
		_tTrack.wsSetText[LSN_STT_HZ] = _pfOptions.wsActualHz;
		_tTrack.wsSetText[LSN_STT_VOLUME] = _pfOptions.wsCharVolume;
		_tTrack.wsSetText[LSN_STT_LPF] = _pfOptions.wsCharLpfHz;
		_tTrack.wsSetText[LSN_STT_LPF_FALLOFF] = _pfOptions.wsCharLpfFall;
		_tTrack.wsSetText[LSN_STT_HPF0] = _pfOptions.wsCharHpf0Hz;
		_tTrack.wsSetText[LSN_STT_HPF0_FALLOFF] = _pfOptions.wsCharHpf0Fall;
		_tTrack.wsSetText[LSN_STT_HPF1] = _pfOptions.wsCharHpf1Hz;
		_tTrack.wsSetText[LSN_STT_HPF1_FALLOFF] = _pfOptions.wsCharHpf1Fall;
		_tTrack.wsSetText[LSN_STT_HPF2] = _pfOptions.wsCharHpf2Hz;
		_tTrack.wsSetText[LSN_STT_HPF2_FALLOFF] = _pfOptions.wsCharHpf2Fall;
		_tTrack.wsSetText[LSN_STT_ARTIST] = _pfOptions.wsArtist;
		_tTrack.wsSetText[LSN_STT_ALBUM] = _pfOptions.wsAlbum;
		_tTrack.wsSetText[LSN_STT_YEAR] = _pfOptions.wsYear;
		_tTrack.wsSetText[LSN_STT_COMMENT] = _pfOptions.wsComment;

		_tTrack.i8SetCheck[LSN_STK_LOCK] = _pfOptions.bLockVol ? LSN_CS_ON : LSN_CS_OFF;
		_tTrack.i8SetCheck[LSN_STK_INVERT] = _pfOptions.bInvert ? LSN_CS_ON : LSN_CS_OFF;
		_tTrack.i8SetCheck[LSN_STK_LPF] = _pfOptions.bLpf ? LSN_CS_ON : LSN_CS_OFF;
		_tTrack.i8SetCheck[LSN_STK_HPF0] = _pfOptions.bHpf0 ? LSN_CS_ON : LSN_CS_OFF;
		_tTrack.i8SetCheck[LSN_STK_HPF1] = _pfOptions.bHpf1 ? LSN_CS_ON : LSN_CS_OFF;
		_tTrack.i8SetCheck[LSN_STK_HPF2] = _pfOptions.bHpf2 ? LSN_CS_ON : LSN_CS_OFF;
		_tTrack.i8SetCheck[LSN_STK_RF1] = _pfOptions.bRf1 ? LSN_CS_ON : LSN_CS_OFF;
		_tTrack.i8SetCheck[LSN_STK_RF2] = (_pfOptions.bRf2 && !_pfOptions.bRf1) ? LSN_CS_ON : LSN_CS_OFF;	// Mutually exclusive; RF 1 wins.
		_tTrack.i8SetCheck[LSN_STK_SUNSOFT_5B] = _pfOptions.bSunsoft5b ? LSN_CS_ON : LSN_CS_OFF;

		_tTrack.i32SetCombo[LSN_STC_HZ] = SetComboIndex( LSN_STC_HZ, int32_t( _pfOptions.ui32ActualHz ) );
		_tTrack.i32SetCombo[LSN_STC_PRESET] = -1;
		_tTrack.i32SetCombo[LSN_STC_LPF_TYPE] = SetComboIndex( LSN_STC_LPF_TYPE, _pfOptions.ui8LpfType );
		_tTrack.i32SetCombo[LSN_STC_HPF0_TYPE] = SetComboIndex( LSN_STC_HPF0_TYPE, _pfOptions.ui8Hpf0Type );
		_tTrack.i32SetCombo[LSN_STC_HPF1_TYPE] = SetComboIndex( LSN_STC_HPF1_TYPE, _pfOptions.ui8Hpf1Type );
		_tTrack.i32SetCombo[LSN_STC_HPF2_TYPE] = SetComboIndex( LSN_STC_HPF2_TYPE, _pfOptions.ui8Hpf2Type );
	}

	/**
	 * Sets the values of a new track that depend on its file (the start from its metadata, the title, and the actual Hz).
	 *
	 * \param _ui32Id The ID of the track.
	 * \param _tTrack The values to modify.
	 */
	void CWavEditorModel::InitTrack( uint32_t _ui32Id, LSN_TRACK &_tTrack ) const {
		_tTrack.wsSeqText[LSN_SQT_START] = L"0";
		_tTrack.wsSeqText[LSN_SQT_STOP].clear();
		_tTrack.i32SeqCombo[LSN_SQC_START] = _tTrack.i32SeqCombo[LSN_SQC_STOP] = -1;
		auto pwfsSet = const_cast<CWavEditor &>(m_weEditor).WavById( _ui32Id );
		if ( !pwfsSet ) { return; }
		if ( pwfsSet->wsMetaPath.size() && pwfsSet->vMetadata.size() ) {
			_tTrack.i32SeqCombo[LSN_SQC_START] = 0;
			_tTrack.wsSeqText[LSN_SQT_START] = TimeText( pwfsSet->vMetadata[0].dTime );
		}
		_tTrack.wsSetText[LSN_STT_TITLE] = std::filesystem::path( pwfsSet->wfFile.wsPath ).filename().replace_extension( "" ).wstring();
		int32_t i32Hz;
		switch ( pwfsSet->wfFile.fcFormat.uiSampleRate ) {
			case 1789773 : { i32Hz = CWavEditor::LSN_AH_NTSC; break; }
			case 1662608 : { i32Hz = CWavEditor::LSN_AH_PAL; break; }
			case 1773448 : { i32Hz = CWavEditor::LSN_AH_DENDY; break; }
			case 1787806 : { i32Hz = CWavEditor::LSN_AH_PALM; break; }
			case 1791029 : { i32Hz = CWavEditor::LSN_AH_PALN; break; }
			default : { i32Hz = CWavEditor::LSN_AH_BY_FILE; }
		}
		_tTrack.i32SetCombo[LSN_STC_HZ] = SetComboIndex( LSN_STC_HZ, i32Hz );
	}

	/**
	 * Copies track values into window options and, optionally, into the values used to create the file.
	 *
	 * \param _ui32Id The ID of the track (for the actual Hz set by the file), or 0.
	 * \param _tTrack The values.
	 * \param _pfOptions Receives the window options.
	 * \param _ppfOutput Optionally receives the values used to create the file.
	 */
	void CWavEditorModel::SaveTrack( uint32_t _ui32Id, const LSN_TRACK &_tTrack, LSN_WAV_EDITOR_WINDOW_OPTIONS::LSN_PER_FILE &_pfOptions,
		CWavEditor::LSN_PER_FILE * _ppfOutput ) const {
		// == Sequencing.
		if ( _tTrack.i32StartMod >= 0 ) { _pfOptions.i32StartMod = _tTrack.i32StartMod; }
		if ( _tTrack.i32StopMod >= 0 ) { _pfOptions.i32StopMod = _tTrack.i32StopMod; }
		if ( _tTrack.i32Loop >= 0 ) { _pfOptions.bLoop = _tTrack.i32Loop == 1; }
		_pfOptions.wsStartTime = _tTrack.wsSeqText[LSN_SQT_START];
		_pfOptions.i32StartSelection = _tTrack.i32SeqCombo[LSN_SQC_START];
		_pfOptions.wsStopTime = _tTrack.wsSeqText[LSN_SQT_STOP];
		_pfOptions.i32EndSelection = _tTrack.i32SeqCombo[LSN_SQC_STOP];
		_pfOptions.wsPreFadeDur = _tTrack.wsSeqText[LSN_SQT_PRE_FADE];
		_pfOptions.wsFadeDur = _tTrack.wsSeqText[LSN_SQT_FADE];
		_pfOptions.wsOpeningSilence = _tTrack.wsSeqText[LSN_SQT_OPEN_SILENCE];
		_pfOptions.wsTrailingSilence = _tTrack.wsSeqText[LSN_SQT_TRAIL_SILENCE];

		// == File settings.
		_pfOptions.wsTitle = _tTrack.wsSetText[LSN_STT_TITLE];
		_pfOptions.wsTitlePreFix = _tTrack.wsSetText[LSN_STT_PREFIX];
		_pfOptions.wsTitlePostFix = _tTrack.wsSetText[LSN_STT_POSTFIX];
		_pfOptions.wsActualHz = _tTrack.wsSetText[LSN_STT_HZ];
		_pfOptions.ui32ActualHz = uint32_t( SetComboValue( LSN_STC_HZ, _tTrack.i32SetCombo[LSN_STC_HZ], int32_t( _pfOptions.ui32ActualHz ) ) );
		_pfOptions.wsCharVolume = _tTrack.wsSetText[LSN_STT_VOLUME];
		_pfOptions.bLockVol = _tTrack.i8SetCheck[LSN_STK_LOCK] == LSN_CS_ON;
		_pfOptions.bInvert = _tTrack.i8SetCheck[LSN_STK_INVERT] == LSN_CS_ON;
		_pfOptions.bLpf = _tTrack.i8SetCheck[LSN_STK_LPF] == LSN_CS_ON;
		_pfOptions.bHpf0 = _tTrack.i8SetCheck[LSN_STK_HPF0] == LSN_CS_ON;
		_pfOptions.bHpf1 = _tTrack.i8SetCheck[LSN_STK_HPF1] == LSN_CS_ON;
		_pfOptions.bHpf2 = _tTrack.i8SetCheck[LSN_STK_HPF2] == LSN_CS_ON;
		_pfOptions.bRf1 = _tTrack.i8SetCheck[LSN_STK_RF1] == LSN_CS_ON;
		_pfOptions.bRf2 = _tTrack.i8SetCheck[LSN_STK_RF2] == LSN_CS_ON;
		_pfOptions.bSunsoft5b = _tTrack.i8SetCheck[LSN_STK_SUNSOFT_5B] == LSN_CS_ON;
		_pfOptions.wsCharLpfHz = _tTrack.wsSetText[LSN_STT_LPF];
		_pfOptions.ui8LpfType = uint8_t( SetComboValue( LSN_STC_LPF_TYPE, _tTrack.i32SetCombo[LSN_STC_LPF_TYPE], _pfOptions.ui8LpfType ) );
		_pfOptions.wsCharLpfFall = _tTrack.wsSetText[LSN_STT_LPF_FALLOFF];
		_pfOptions.wsCharHpf0Hz = _tTrack.wsSetText[LSN_STT_HPF0];
		_pfOptions.ui8Hpf0Type = uint8_t( SetComboValue( LSN_STC_HPF0_TYPE, _tTrack.i32SetCombo[LSN_STC_HPF0_TYPE], _pfOptions.ui8Hpf0Type ) );
		_pfOptions.wsCharHpf0Fall = _tTrack.wsSetText[LSN_STT_HPF0_FALLOFF];
		_pfOptions.wsCharHpf1Hz = _tTrack.wsSetText[LSN_STT_HPF1];
		_pfOptions.ui8Hpf1Type = uint8_t( SetComboValue( LSN_STC_HPF1_TYPE, _tTrack.i32SetCombo[LSN_STC_HPF1_TYPE], _pfOptions.ui8Hpf1Type ) );
		_pfOptions.wsCharHpf1Fall = _tTrack.wsSetText[LSN_STT_HPF1_FALLOFF];
		_pfOptions.wsCharHpf2Hz = _tTrack.wsSetText[LSN_STT_HPF2];
		_pfOptions.ui8Hpf2Type = uint8_t( SetComboValue( LSN_STC_HPF2_TYPE, _tTrack.i32SetCombo[LSN_STC_HPF2_TYPE], _pfOptions.ui8Hpf2Type ) );
		_pfOptions.wsCharHpf2Fall = _tTrack.wsSetText[LSN_STT_HPF2_FALLOFF];
		_pfOptions.wsArtist = _tTrack.wsSetText[LSN_STT_ARTIST];
		_pfOptions.wsAlbum = _tTrack.wsSetText[LSN_STT_ALBUM];
		_pfOptions.wsYear = _tTrack.wsSetText[LSN_STT_YEAR];
		_pfOptions.wsComment = _tTrack.wsSetText[LSN_STT_COMMENT];

		if ( !_ppfOutput ) { return; }
		double dVal;
		auto aVal = [&]( const std::wstring &_wsText, double &_dStore ) {
			if ( TextAsDouble( _wsText, dVal ) ) { _dStore = dVal; }
		};
		// == Sequencing.
		aVal( _tTrack.wsSeqText[LSN_SQT_START], _ppfOutput->dStartTime );
		_ppfOutput->sstStartMod = LSN_START_STOP_TIME( _pfOptions.i32StartMod );
		_ppfOutput->sstStopMod = LSN_START_STOP_TIME( _pfOptions.i32StopMod );
		_ppfOutput->bLoop = _pfOptions.bLoop;
		aVal( _tTrack.wsSeqText[LSN_SQT_STOP], _ppfOutput->dStopTime );
		if ( _ppfOutput->bLoop ) {
			aVal( _tTrack.wsSeqText[LSN_SQT_PRE_FADE], _ppfOutput->dDelayTime );
			aVal( _tTrack.wsSeqText[LSN_SQT_FADE], _ppfOutput->dFadeTime );
		}
		aVal( _tTrack.wsSeqText[LSN_SQT_OPEN_SILENCE], _ppfOutput->dOpeningSilence );
		aVal( _tTrack.wsSeqText[LSN_SQT_TRAIL_SILENCE], _ppfOutput->dTrailingSilence );

		// == File settings.
		_ppfOutput->wsName = _tTrack.wsSetText[LSN_STT_TITLE];
		_ppfOutput->wsFilePrefix = _tTrack.wsSetText[LSN_STT_PREFIX];
		_ppfOutput->wsFilePostFix = _tTrack.wsSetText[LSN_STT_POSTFIX];
		switch ( SetComboValue( LSN_STC_HZ, _tTrack.i32SetCombo[LSN_STC_HZ], CWavEditor::LSN_AH_CUSTOM ) ) {
			case CWavEditor::LSN_AH_NTSC : { _ppfOutput->dActualHz = 1789772.7272727272727272727272727; break; }
			case CWavEditor::LSN_AH_PAL : { _ppfOutput->dActualHz = 1662607.03125; break; }
			case CWavEditor::LSN_AH_DENDY : { _ppfOutput->dActualHz = 1773447.5; break; }
			case CWavEditor::LSN_AH_PALM : { _ppfOutput->dActualHz = 1787805.9440559440559440559440559; break; }
			case CWavEditor::LSN_AH_PALN : { _ppfOutput->dActualHz = 1791028.125; break; }
			case CWavEditor::LSN_AH_BY_FILE : {
				auto pwfsSet = _ui32Id ? const_cast<CWavEditor &>(m_weEditor).WavById( _ui32Id ) : nullptr;
				if ( pwfsSet ) { _ppfOutput->dActualHz = double( pwfsSet->wfFile.fcFormat.uiSampleRate ); }
				break;
			}
			default : {
				aVal( _tTrack.wsSetText[LSN_STT_HZ], _ppfOutput->dActualHz );
			}
		}
		aVal( _tTrack.wsSetText[LSN_STT_VOLUME], _ppfOutput->dVolume );
		_ppfOutput->bInvert = _pfOptions.bInvert;
		_ppfOutput->bLpf = _pfOptions.bLpf;
		_ppfOutput->bHpf0 = _pfOptions.bHpf0;
		_ppfOutput->bHpf1 = _pfOptions.bHpf1;
		_ppfOutput->bHpf2 = _pfOptions.bHpf2;
		if ( _pfOptions.bLpf ) {
			float fPole, fZero;
			if ( LpfAndZero( _tTrack.wsSetText[LSN_STT_LPF], fPole, fZero ) ) {
				_ppfOutput->dLpf = fPole;
				_ppfOutput->dZero = fZero;
			}
			_ppfOutput->fLpfType = CWavEditor::LSN_FILTER( _pfOptions.ui8LpfType );
			if ( _ppfOutput->fLpfType == CWavEditor::LSN_F_SINC ) { aVal( _tTrack.wsSetText[LSN_STT_LPF_FALLOFF], _ppfOutput->dFalloffLpf ); }
		}
		if ( _pfOptions.bHpf0 ) {
			aVal( _tTrack.wsSetText[LSN_STT_HPF0], _ppfOutput->dHpf0 );
			_ppfOutput->fHpf0Type = CWavEditor::LSN_FILTER( _pfOptions.ui8Hpf0Type );
			if ( _ppfOutput->fHpf0Type == CWavEditor::LSN_F_SINC ) { aVal( _tTrack.wsSetText[LSN_STT_HPF0_FALLOFF], _ppfOutput->dFalloffHpf0 ); }
		}
		if ( _pfOptions.bHpf1 ) {
			aVal( _tTrack.wsSetText[LSN_STT_HPF1], _ppfOutput->dHpf1 );
			_ppfOutput->fHpf1Type = CWavEditor::LSN_FILTER( _pfOptions.ui8Hpf1Type );
			if ( _ppfOutput->fHpf1Type == CWavEditor::LSN_F_SINC ) { aVal( _tTrack.wsSetText[LSN_STT_HPF1_FALLOFF], _ppfOutput->dFalloffHpf1 ); }
		}
		if ( _pfOptions.bHpf2 ) {
			aVal( _tTrack.wsSetText[LSN_STT_HPF2], _ppfOutput->dHpf2 );
			_ppfOutput->fHpf2Type = CWavEditor::LSN_FILTER( _pfOptions.ui8Hpf2Type );
			if ( _ppfOutput->fHpf2Type == CWavEditor::LSN_F_SINC ) { aVal( _tTrack.wsSetText[LSN_STT_HPF2_FALLOFF], _ppfOutput->dFalloffHpf2 ); }
		}
		_ppfOutput->bRf1 = _pfOptions.bRf1;
		_ppfOutput->bRf2 = _pfOptions.bRf2;
		_ppfOutput->bSunsoft5b = _pfOptions.bSunsoft5b;
		_ppfOutput->wsArtist = _tTrack.wsSetText[LSN_STT_ARTIST];
		_ppfOutput->wsAlbum = _tTrack.wsSetText[LSN_STT_ALBUM];
		_ppfOutput->wsYear = _tTrack.wsSetText[LSN_STT_YEAR];
		_ppfOutput->wsComment = _tTrack.wsSetText[LSN_STT_COMMENT];
	}

	/**
	 * Fills the values used to create the files from the Output settings.
	 *
	 * \param _oOutput Receives the values.
	 */
	void CWavEditorModel::SaveOutput( CWavEditor::LSN_OUTPUT &_oOutput ) const {
		double dVal;
		if ( TextAsDouble( m_wewoOptions.wsMainsHumVolume, dVal ) ) { _oOutput.dMainsHumVol = dVal; }
		if ( TextAsDouble( m_wewoOptions.wsWhiteNoiseVolume, dVal ) ) { _oOutput.dWhiteNoiseVol = dVal; }
		if ( TextAsDouble( m_wewoOptions.wsAbsoluteVolume, dVal ) ) { _oOutput.dAbsoluteVol = dVal; }
		if ( TextAsDouble( m_wewoOptions.wsNormalizeVolume, dVal ) ) { _oOutput.dNormalizeTo = dVal; }
		if ( TextAsDouble( m_wewoOptions.wsLoudnessVolume, dVal ) ) { _oOutput.dLoudness = dVal; }
		double dHz = 48000.0;
		if ( TextAsDouble( m_wewoOptions.wsOutputHz, dVal ) ) { dHz = dVal; }
		_oOutput.ui32Hz = uint32_t( std::ceil( dHz ) );
		_oOutput.bMainsHum = m_wewoOptions.bMainsHum;
		_oOutput.i32MainsHumType = int32_t( m_wewoOptions.ui32MainsHum );
		_oOutput.bWhiteNoise = m_wewoOptions.bWhiteNoise;
		_oOutput.i32WhiteNoiseType = int32_t( m_wewoOptions.ui32WhiteNoise );
		if ( m_wewoOptions.bAbsolute ) { _oOutput.i32VolType = CWavEditor::LSN_VT_ABS; }
		else if ( m_wewoOptions.bNormalize ) { _oOutput.i32VolType = CWavEditor::LSN_VT_NORM; }
		else { _oOutput.i32VolType = CWavEditor::LSN_VT_LOUDNESS; }
		_oOutput.i32Format = int32_t( m_wewoOptions.ui32OutFormat );
		_oOutput.ui16Bits = uint16_t( m_wewoOptions.ui32OutBits );
		_oOutput.i32Channels = int32_t( m_wewoOptions.ui32Stereo );
		_oOutput.bDither = m_wewoOptions.bDither;
		_oOutput.bNumbered = m_wewoOptions.bNumbered;
		_oOutput.wsFolder = m_wewoOptions.wsOutputFolder;
	}

	/**
	 * Verifies the Sequencing values of a track.
	 *
	 * \param _ui32Id The ID of the track.
	 * \param _tTrack The values.
	 * \param _eError Receives the error.
	 * \return Returns true if the values are valid.
	 */
	bool CWavEditorModel::VerifySequencing( uint32_t _ui32Id, const LSN_TRACK &_tTrack, LSN_ERROR &_eError ) const {
		_eError.pPage = LSN_P_SEQUENCING;
		double dVal;
		auto aCheck = [&]( LSN_SEQ_TEXTS _sqtField, const char * _pcBad, const char * _pcNeg ) {
			_eError.i32Field = _sqtField;
			if ( !TextAsDouble( _tTrack.wsSeqText[_sqtField], dVal ) ) {
				_eError.sMessage = _pcBad;
				return false;
			}
			if ( dVal < 0.0 ) {
				_eError.sMessage = _pcNeg;
				return false;
			}
			return true;
		};
		if ( !aCheck( LSN_SQT_START, CPortableStrings::m_pcWeOutputErrSeqStartTime, CPortableStrings::m_pcWeOutputErrSeqStartTimeNeg ) ) { return false; }
		const double dStartTime = dVal;
		if ( !aCheck( LSN_SQT_STOP, CPortableStrings::m_pcWeOutputErrSeqEndTime, CPortableStrings::m_pcWeOutputErrSeqEndTimeNeg ) ) { return false; }
		double dFinalDur = dVal - dStartTime;
		if ( _tTrack.i32Loop == 1 ) {
			if ( !aCheck( LSN_SQT_PRE_FADE, CPortableStrings::m_pcWeOutputErrSeqDelTime, CPortableStrings::m_pcWeOutputErrSeqDelTimeNeg ) ) { return false; }
			dFinalDur += dVal;
			if ( !aCheck( LSN_SQT_FADE, CPortableStrings::m_pcWeOutputErrSeqFadTime, CPortableStrings::m_pcWeOutputErrSeqFadTimeNeg ) ) { return false; }
			dFinalDur += dVal;
		}
		auto pwfsSet = const_cast<CWavEditor &>(m_weEditor).WavById( _ui32Id );
		if ( pwfsSet && pwfsSet->wfFile.fcFormat.uiSampleRate ) {
			const double dMaxDur = double( pwfsSet->ui64FullSampleCnt ) / pwfsSet->wfFile.fcFormat.uiSampleRate;
			if ( dFinalDur - dMaxDur > DBL_EPSILON ) {
				_eError.i32Field = LSN_SQT_STOP;
				_eError.sMessage = CPortableStrings::m_pcWeOutputErrSeqTooLong;
				return false;
			}
		}
		if ( !aCheck( LSN_SQT_OPEN_SILENCE, CPortableStrings::m_pcWeOutputErrSeqOpenTime, CPortableStrings::m_pcWeOutputErrSeqOpenNeg ) ) { return false; }
		if ( !aCheck( LSN_SQT_TRAIL_SILENCE, CPortableStrings::m_pcWeOutputErrSeqTrailTime, CPortableStrings::m_pcWeOutputErrSeqTrailNeg ) ) { return false; }
		_eError = LSN_ERROR();
		return true;
	}

	/**
	 * Verifies the File Settings values of a track.
	 *
	 * \param _tTrack The values.
	 * \param _eError Receives the error.
	 * \return Returns true if the values are valid.
	 */
	bool CWavEditorModel::VerifySettings( const LSN_TRACK &_tTrack, LSN_ERROR &_eError ) const {
		_eError.pPage = LSN_P_SETTINGS;
		double dVal;
		auto aFail = [&]( LSN_SET_TEXTS _sttField, const char * _pcMsg ) {
			_eError.i32Field = _sttField;
			_eError.sMessage = _pcMsg;
			return false;
		};
		if ( _tTrack.wsSetText[LSN_STT_TITLE].empty() ) { return aFail( LSN_STT_TITLE, CPortableStrings::m_pcWeOutputErrSetNoName ); }
		if ( SetComboValue( LSN_STC_HZ, _tTrack.i32SetCombo[LSN_STC_HZ], 0 ) == CWavEditor::LSN_AH_CUSTOM ) {
			if ( !TextAsDouble( _tTrack.wsSetText[LSN_STT_HZ], dVal ) ) { return aFail( LSN_STT_HZ, CPortableStrings::m_pcWeOutputErrSetBadSr ); }
			if ( dVal < 0.0 ) { return aFail( LSN_STT_HZ, CPortableStrings::m_pcWeOutputErrSetSrNeg ); }
		}
		if ( !TextAsDouble( _tTrack.wsSetText[LSN_STT_VOLUME], dVal ) ) { return aFail( LSN_STT_VOLUME, CPortableStrings::m_pcWeOutputErrSetBadVol ); }
		if ( _tTrack.i8SetCheck[LSN_STK_LPF] == LSN_CS_ON ) {
			float fPole, fZero;
			if ( !LpfAndZero( _tTrack.wsSetText[LSN_STT_LPF], fPole, fZero ) ) { return aFail( LSN_STT_LPF, CPortableStrings::m_pcWeOutputErrSetBadHz ); }
			if ( fPole < 0.0f || fZero < 0.0f ) { return aFail( LSN_STT_LPF, CPortableStrings::m_pcWeOutputErrSetHzNeg ); }
			if ( SetComboValue( LSN_STC_LPF_TYPE, _tTrack.i32SetCombo[LSN_STC_LPF_TYPE], 0 ) == CWavEditor::LSN_F_SINC ) {
				if ( !TextAsDouble( _tTrack.wsSetText[LSN_STT_LPF_FALLOFF], dVal ) ) { return aFail( LSN_STT_LPF_FALLOFF, CPortableStrings::m_pcWeOutputErrSetFalloffBad ); }
				if ( dVal >= 0.0 ) { return aFail( LSN_STT_LPF_FALLOFF, CPortableStrings::m_pcWeOutputErrSetFalloffPos ); }
			}
		}
		static const struct {
			LSN_SET_CHECKS										stkCheck;
			LSN_SET_TEXTS										sttHz;
			LSN_SET_COMBOS										stcType;
			LSN_SET_TEXTS										sttFalloff;
		} sHpfs[] = {
			{ LSN_STK_HPF0, LSN_STT_HPF0, LSN_STC_HPF0_TYPE, LSN_STT_HPF0_FALLOFF },
			{ LSN_STK_HPF1, LSN_STT_HPF1, LSN_STC_HPF1_TYPE, LSN_STT_HPF1_FALLOFF },
			{ LSN_STK_HPF2, LSN_STT_HPF2, LSN_STC_HPF2_TYPE, LSN_STT_HPF2_FALLOFF },
		};
		for ( const auto & sThis : sHpfs ) {
			if ( _tTrack.i8SetCheck[sThis.stkCheck] != LSN_CS_ON ) { continue; }
			if ( !TextAsDouble( _tTrack.wsSetText[sThis.sttHz], dVal ) ) { return aFail( sThis.sttHz, CPortableStrings::m_pcWeOutputErrSetBadHz ); }
			if ( dVal < 0.0 ) { return aFail( sThis.sttHz, CPortableStrings::m_pcWeOutputErrSetHzNeg ); }
			if ( SetComboValue( sThis.stcType, _tTrack.i32SetCombo[sThis.stcType], 0 ) == CWavEditor::LSN_F_SINC ) {
				if ( !TextAsDouble( _tTrack.wsSetText[sThis.sttFalloff], dVal ) ) { return aFail( sThis.sttFalloff, CPortableStrings::m_pcWeOutputErrSetFalloffBad ); }
				if ( dVal >= 0.0 ) { return aFail( sThis.sttFalloff, CPortableStrings::m_pcWeOutputErrSetFalloffPos ); }
			}
		}
		_eError = LSN_ERROR();
		return true;
	}

	/**
	 * Verifies the Output values.
	 *
	 * \param _eError Receives the error.
	 * \return Returns true if the values are valid.
	 */
	bool CWavEditorModel::VerifyOutput( LSN_ERROR &_eError ) const {
		_eError.pPage = LSN_P_OUTPUT;
		double dVal;
		auto aFail = [&]( LSN_OUT_TEXTS _otField, const char * _pcMsg ) {
			_eError.i32Field = _otField;
			_eError.sMessage = _pcMsg;
			return false;
		};
		if ( m_wewoOptions.bMainsHum && !TextAsDouble( m_wewoOptions.wsMainsHumVolume, dVal ) ) { return aFail( LSN_OT_MAINS_VOL, CPortableStrings::m_pcWeOutputErrMainshumVol ); }
		if ( m_wewoOptions.bWhiteNoise && !TextAsDouble( m_wewoOptions.wsWhiteNoiseVolume, dVal ) ) { return aFail( LSN_OT_NOISE_VOL, CPortableStrings::m_pcWeOutputErrWhiteNoiseVol ); }
		switch ( VolumeMode() ) {
			case LSN_VM_ABSOLUTE : {
				if ( !TextAsDouble( m_wewoOptions.wsAbsoluteVolume, dVal ) ) { return aFail( LSN_OT_ABSOLUTE, CPortableStrings::m_pcWeOutputErrAbsoluteVol ); }
				break;
			}
			case LSN_VM_NORMALIZE : {
				if ( !TextAsDouble( m_wewoOptions.wsNormalizeVolume, dVal ) ) { return aFail( LSN_OT_NORMALIZE, CPortableStrings::m_pcWeOutputErrNormalizeLevel ); }
				break;
			}
			default : {
				if ( !TextAsDouble( m_wewoOptions.wsLoudnessVolume, dVal ) ) { return aFail( LSN_OT_LOUDNESS, CPortableStrings::m_pcWeOutputErrLoudnessLevel ); }
			}
		}
		if ( !TextAsDouble( m_wewoOptions.wsOutputHz, dVal ) ) { return aFail( LSN_OT_HZ, CPortableStrings::m_pcWeOutputErrOutHz ); }
		if ( std::ceil( dVal ) <= 0.0 || std::ceil( dVal ) > double( UINT_MAX ) ) { return aFail( LSN_OT_HZ, CPortableStrings::m_pcWeOutputErrOutHzNegative ); }
		if ( m_wewoOptions.wsOutputFolder.empty() ) { return aFail( LSN_OT_FOLDER, CPortableStrings::m_pcWeOutputErrOutPathEmpty ); }
		_eError = LSN_ERROR();
		return true;
	}

	/**
	 * Gets the pole and zero of the LPF text ("Hz" or "{pole, zero}").
	 *
	 * \param _wsText The text.
	 * \param _fPole Receives the pole.
	 * \param _fZero Receives the zero.
	 * \return Returns true if the text is valid.
	 */
	bool CWavEditorModel::LpfAndZero( const std::wstring &_wsText, float &_fPole, float &_fZero ) {
		std::vector<float> vValues;
		if ( !TextAsFloats( _wsText, vValues ) ) { return false; }
		if ( vValues.size() == 2 ) {
			_fPole = vValues[0];
			_fZero = vValues[1];
			return true;
		}
		if ( vValues.size() == 1 ) {
			_fPole = vValues[0];
			_fZero = 0.0f;
			return true;
		}
		return false;
	}

	/**
	 * Gets the value of a File Settings combo-box item.
	 *
	 * \param _stcField The combo box.
	 * \param _i32Idx The index of the item.
	 * \param _i32Bad The value to return for an invalid index.
	 * \return Returns the value of the item.
	 */
	int32_t CWavEditorModel::SetComboValue( LSN_SET_COMBOS _stcField, int32_t _i32Idx, int32_t _i32Bad ) {
		if ( _i32Idx < 0 ) { return _i32Bad; }
		switch ( _stcField ) {
			case LSN_STC_HZ : { return size_t( _i32Idx ) < std::size( g_i32HzValues ) ? g_i32HzValues[_i32Idx] : _i32Bad; }
			case LSN_STC_PRESET : {
				if ( size_t( _i32Idx ) < LSN_AUDIO_OPTIONS::PresetTotal() ) { return _i32Idx; }
				return size_t( _i32Idx ) == LSN_AUDIO_OPTIONS::PresetTotal() ? -1 : _i32Bad;
			}
			default : { return size_t( _i32Idx ) < std::size( g_i32FilterValues ) ? g_i32FilterValues[_i32Idx] : _i32Bad; }
		}
	}

	/**
	 * Gets the index of a File Settings combo-box item by value.
	 *
	 * \param _stcField The combo box.
	 * \param _i32Value The value of the item.
	 * \return Returns the index of the item, or -1.
	 */
	int32_t CWavEditorModel::SetComboIndex( LSN_SET_COMBOS _stcField, int32_t _i32Value ) {
		switch ( _stcField ) {
			case LSN_STC_HZ : {
				for ( size_t I = 0; I < std::size( g_i32HzValues ); ++I ) {
					if ( g_i32HzValues[I] == _i32Value ) { return int32_t( I ); }
				}
				return -1;
			}
			case LSN_STC_PRESET : {
				if ( _i32Value >= 0 && size_t( _i32Value ) < LSN_AUDIO_OPTIONS::PresetTotal() ) { return _i32Value; }
				return _i32Value == -1 ? int32_t( LSN_AUDIO_OPTIONS::PresetTotal() ) : -1;
			}
			default : {
				for ( size_t I = 0; I < std::size( g_i32FilterValues ); ++I ) {
					if ( g_i32FilterValues[I] == _i32Value ) { return int32_t( I ); }
				}
				return -1;
			}
		}
	}

	/**
	 * Gets the value of an Output combo-box item.
	 *
	 * \param _ocField The combo box.
	 * \param _i32Idx The index of the item.
	 * \return Returns the value of the item, or UINT32_MAX for an invalid index.
	 */
	uint32_t CWavEditorModel::OutComboValue( LSN_OUT_COMBOS _ocField, int32_t _i32Idx ) {
		if ( _i32Idx < 0 ) { return UINT32_MAX; }
		const size_t sIdx = size_t( _i32Idx );
		switch ( _ocField ) {
			case LSN_OC_MAINS : { return sIdx < std::size( g_ui32MainsValues ) ? g_ui32MainsValues[sIdx] : UINT32_MAX; }
			case LSN_OC_NOISE : { return sIdx < std::size( g_ui32NoiseValues ) ? g_ui32NoiseValues[sIdx] : UINT32_MAX; }
			case LSN_OC_FORMAT : { return sIdx < std::size( g_ui32FormatValues ) ? g_ui32FormatValues[sIdx] : UINT32_MAX; }
			case LSN_OC_BITS : { return sIdx < std::size( g_ui32BitsValues ) ? g_ui32BitsValues[sIdx] : UINT32_MAX; }
			case LSN_OC_CHANNELS : { return sIdx < std::size( g_ui32ChannelValues ) ? g_ui32ChannelValues[sIdx] : UINT32_MAX; }
			default : { return UINT32_MAX; }
		}
	}

	/**
	 * Gets a pointer to an Output text.
	 *
	 * \param _otField The field.
	 * \return Returns the pointer to the text.
	 */
	std::wstring * CWavEditorModel::OutTextPtr( LSN_OUT_TEXTS _otField ) {
		switch ( _otField ) {
			case LSN_OT_MAINS_VOL : { return &m_wewoOptions.wsMainsHumVolume; }
			case LSN_OT_NOISE_VOL : { return &m_wewoOptions.wsWhiteNoiseVolume; }
			case LSN_OT_ABSOLUTE : { return &m_wewoOptions.wsAbsoluteVolume; }
			case LSN_OT_NORMALIZE : { return &m_wewoOptions.wsNormalizeVolume; }
			case LSN_OT_LOUDNESS : { return &m_wewoOptions.wsLoudnessVolume; }
			case LSN_OT_HZ : { return &m_wewoOptions.wsOutputHz; }
			case LSN_OT_FOLDER : { return &m_wewoOptions.wsOutputFolder; }
			default : { return nullptr; }
		}
	}

	/**
	 * Gets a pointer to an Output combo-box value.
	 *
	 * \param _ocField The combo box.
	 * \return Returns the pointer to the value.
	 */
	uint32_t * CWavEditorModel::OutComboPtr( LSN_OUT_COMBOS _ocField ) {
		switch ( _ocField ) {
			case LSN_OC_MAINS : { return &m_wewoOptions.ui32MainsHum; }
			case LSN_OC_NOISE : { return &m_wewoOptions.ui32WhiteNoise; }
			case LSN_OC_FORMAT : { return &m_wewoOptions.ui32OutFormat; }
			case LSN_OC_BITS : { return &m_wewoOptions.ui32OutBits; }
			case LSN_OC_CHANNELS : { return &m_wewoOptions.ui32Stereo; }
			default : { return nullptr; }
		}
	}

	/**
	 * Gets a pointer to an Output check box.
	 *
	 * \param _okField The check box.
	 * \return Returns the pointer to the state.
	 */
	bool * CWavEditorModel::OutCheckPtr( LSN_OUT_CHECKS _okField ) {
		switch ( _okField ) {
			case LSN_OK_MAINS : { return &m_wewoOptions.bMainsHum; }
			case LSN_OK_NOISE : { return &m_wewoOptions.bWhiteNoise; }
			case LSN_OK_DITHER : { return &m_wewoOptions.bDither; }
			case LSN_OK_NUMBERED : { return &m_wewoOptions.bNumbered; }
			default : { return nullptr; }
		}
	}

	/**
	 * Gets the text of a metadata event of the shown track (MetadataText() of the Windows Sequencing page).
	 *
	 * \param _vMetadata The metadata.
	 * \param _sIdx The index of the event.
	 * \return Returns the text.
	 */
	std::string CWavEditorModel::MetadataText( const std::vector<CWavEditor::LSN_METADATA> &_vMetadata, size_t _sIdx ) {
		try {
			size_t sDigits = size_t( std::ceil( std::log10( _vMetadata.size() + 1 ) ) );
			return std::format( "{:0{}}: {:.30g} {}", _vMetadata[_sIdx].ui32Idx, sDigits, _vMetadata[_sIdx].dTime, _vMetadata[_sIdx].sText );
		}
		catch ( ... ) { return std::string(); }
	}

	/**
	 * Gets the file names of the tracks for the title of a group box.
	 *
	 * \param _pcAll The title to use when no track is selected.
	 * \return Returns the UTF-8 title.
	 */
	std::string CWavEditorModel::GroupTitle( const char * _pcAll ) const {
		if ( m_vSelected.empty() ) { return _pcAll; }
		std::string sRet;
		try {
			auto & weEditor = const_cast<CWavEditor &>(m_weEditor);
			size_t I = 0;
			for ( ; I < m_vSelected.size() && sRet.size() < 50; ++I ) {
				if ( sRet.size() ) { sRet += ", "; }
				auto pwfsSet = weEditor.WavById( m_vSelected[I] );
				sRet += pwfsSet ? ToUtf8( std::filesystem::path( pwfsSet->wfFile.wsPath ).filename().wstring() ) : std::string( CPortableStrings::m_pcError );
			}
			if ( I != m_vSelected.size() ) { sRet += "…"; }
		}
		catch ( ... ) {}
		return sRet;
	}

}
