#ifdef __APPLE__

#import <Cocoa/Cocoa.h>

#include "LSNMacInputMovieWindow.h"
#include "LSNMacUi.h"
#include "../Portable/LSNPortableCheatsModel.h"
#include "../Portable/LSNPortableInputLayouts.h"
#include "../Portable/LSNPortableStrings.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <string>
#include <vector>

using namespace lsn::macui;

namespace {

	/** The tags of the controls of the Play Input Movie dialog. */
	enum LSN_INPUT_MOVIE_TAGS : NSInteger {
		LSN_IMT_FILE											= 1,				/**< The file edit. */
		LSN_IMT_BROWSE,																/**< The Browse button. */
		LSN_IMT_START,																/**< The start pop-up button. */
		LSN_IMT_RAM,																/**< The RAM-pattern pop-up button. */
		LSN_IMT_PATTERN,															/**< The custom-pattern edit. */
		LSN_IMT_OFFSET,																/**< The input-offset edit. */
		LSN_IMT_RECORD,																/**< The Record check box. */
		LSN_IMT_FIND,																/**< The TASVideos button. */
		LSN_IMT_PLAY,																/**< The Play button. */
		LSN_IMT_CANCEL,																/**< The Cancel button. */
	};

	/** The RAM patterns, in the order of the RAM-pattern pop-up button. */
	constexpr lsn::CInputMovie::LSN_RAM_PATTERN					s_rpPatterns[] = {
		lsn::CInputMovie::LSN_RP_FCEUX, lsn::CInputMovie::LSN_RP_FCEUX_INVERTED, lsn::CInputMovie::LSN_RP_ZEROS, lsn::CInputMovie::LSN_RP_ONES,
		lsn::CInputMovie::LSN_RP_RANDOM, lsn::CInputMovie::LSN_RP_CUSTOM, lsn::CInputMovie::LSN_RP_EMULATOR };

	/** The page of movies on TASVideos. */
	constexpr const char *										s_pcTasVideosUrl = "https://tasvideos.org/Movies-NES";

	/**
	 * Gets the index of a RAM pattern in the RAM-pattern pop-up button.
	 *
	 * \param _rpPattern The RAM pattern.
	 * \return Returns the index of the pattern, or 0.
	 */
	NSInteger													RamIndex( lsn::CInputMovie::LSN_RAM_PATTERN _rpPattern ) {
		for ( size_t I = 0; I < std::size( s_rpPatterns ); ++I ) {
			if ( s_rpPatterns[I] == _rpPattern ) { return NSInteger( I ); }
		}
		return 0;
	}

	/**
	 * Gets the message for a movie that failed to load.
	 *
	 * \param _eError The error.
	 * \return Returns the UTF-8 message.
	 */
	const char *												InputMovieError( lsn::CInputMovie::LSN_ERRORS _eError ) {
		using namespace lsn;
		switch ( _eError ) {
			case CInputMovie::LSN_E_OPEN : { return CPortableStrings::m_pcImEOpen; }
			case CInputMovie::LSN_E_UNKNOWN_FORMAT : { return CPortableStrings::m_pcImEUnknownFormat; }
			case CInputMovie::LSN_E_BAD_FILE : { return CPortableStrings::m_pcImEBadFile; }
			case CInputMovie::LSN_E_NO_FRAMES : { return CPortableStrings::m_pcImENoFrames; }
			case CInputMovie::LSN_E_SAVESTATE : { return CPortableStrings::m_pcImESavestate; }
			case CInputMovie::LSN_E_BINARY : { return CPortableStrings::m_pcImEBinary; }
			case CInputMovie::LSN_E_CONSOLE : { return CPortableStrings::m_pcImEConsole; }
			case CInputMovie::LSN_E_DEVICE : { return CPortableStrings::m_pcImEDevice; }
			case CInputMovie::LSN_E_FDS : { return CPortableStrings::m_pcImEFds; }
			case CInputMovie::LSN_E_FCM_VERSION : { return CPortableStrings::m_pcImEFcmVersion; }
			default : { return ""; }
		}
	}

	/**
	 * Converts a RAM pattern to text (hexadecimal bytes separated by spaces).
	 *
	 * \param _vPattern The pattern.
	 * \return Returns the UTF-8 text.
	 */
	std::string													PatternText( const std::vector<uint8_t> &_vPattern ) {
		std::string sRet;
		char szByte[4];
		for ( size_t I = 0; I < _vPattern.size(); ++I ) {
			if ( I ) { sRet += ' '; }
			std::snprintf( szByte, sizeof( szByte ), "%02X", _vPattern[I] );
			sRet += szByte;
		}
		return sRet;
	}

	/**
	 * Removes the whitespace from the start and end of a string, and the quotes around it.
	 *
	 * \param _sText The string to trim.
	 * \return Returns the trimmed string.
	 */
	std::string													Trim( const std::string &_sText ) {
		size_t sStart = 0;
		size_t sEnd = _sText.size();
		while ( sStart < sEnd && (_sText[sStart] == ' ' || _sText[sStart] == '\t' || _sText[sStart] == '\n' || _sText[sStart] == '\r') ) { ++sStart; }
		while ( sEnd > sStart && (_sText[sEnd-1] == ' ' || _sText[sEnd-1] == '\t' || _sText[sEnd-1] == '\n' || _sText[sEnd-1] == '\r') ) { --sEnd; }
		if ( sEnd - sStart >= 2 && _sText[sStart] == '"' && _sText[sEnd-1] == '"' ) {
			++sStart;
			--sEnd;
		}
		return _sText.substr( sStart, sEnd - sStart );
	}

	/**
	 * Converts a UTF-8 path to a filesystem path.
	 *
	 * \param _sPath The UTF-8 path.
	 * \return Returns the path.
	 */
	std::filesystem::path										PathFromUtf8( const std::string &_sPath ) {
		return std::filesystem::path( std::u8string( _sPath.begin(), _sPath.end() ) );
	}

	/**
	 * Gets the UTF-8 folder that holds a file.
	 *
	 * \param _sPath The UTF-8 path of the file.
	 * \return Returns the UTF-8 folder.
	 */
	std::string													ParentFolder( const std::string &_sPath ) {
		const std::u8string u8Folder = PathFromUtf8( _sPath ).parent_path().u8string();
		return std::string( u8Folder.begin(), u8Folder.end() );
	}

}


/**
 * Class LSNInputMovieFlippedView
 * \brief A view with a top-left origin, like the layouts.
 *
 * Description: A view with a top-left origin, like the layouts.
 */
@interface LSNInputMovieFlippedView : NSView
@end

@implementation LSNInputMovieFlippedView
/**
 * Makes the view use a top-left origin, like the layouts.
 *
 * \return Returns YES.
 */
- ( BOOL )												isFlipped { return YES; }
@end


/**
 * Class LSNInputMovieDialog
 * \brief The Play Input Movie dialog.
 *
 * Description: The Play Input Movie dialog.
 */
@interface LSNInputMovieDialog : NSObject <NSWindowDelegate, NSTextFieldDelegate> {
	lsn::LSN_INPUT_MOVIE_OPTIONS *						m_pimoOptions;				/**< The options to update when Play is pressed. */
	std::string *										m_psPath;					/**< The path to update when Play is pressed. */
	std::string *										m_psFolder;					/**< The folder in which Browse starts. */
	lsn::CInputMovie *									m_pimResult;				/**< Receives the movie when Play is pressed. */
	lsn::CInputMovie									m_imMovie;					/**< The loaded movie. */
	std::string											m_sLoaded;					/**< The path of the loaded movie. */
	lsn::CInputMovie::LSN_ERRORS						m_eLoadError;				/**< The result of loading the movie. */
	NSWindow *											m_pwWindow;					/**< The window. */
	NSTextField *										m_ptfFile;					/**< The file edit. */
	NSTextView *										m_ptvInfo;					/**< The description of the movie. */
	NSPopUpButton *										m_ppbStart;					/**< The start pop-up button. */
	NSTextField *										m_ptfRamLabel;				/**< The label of the RAM-pattern pop-up button. */
	NSPopUpButton *										m_ppbRam;					/**< The RAM-pattern pop-up button. */
	NSTextField *										m_ptfPatternLabel;			/**< The label of the custom-pattern edit. */
	NSTextField *										m_ptfPattern;				/**< The custom-pattern edit. */
	NSTextField *										m_ptfOffset;				/**< The input-offset edit. */
	NSButton *											m_pbRecord;					/**< The Record check box. */
	BOOL												m_bOk;						/**< Set when Play was pressed. */
}
/**
 * Shows the dialog (modal).
 *
 * \param _pimoOptions The options to edit.
 * \param _psPath The path of the movie.
 * \param _psFolder The folder in which Browse starts.
 * \param _pimMovie Receives the movie if Play is pressed.
 * \return Returns YES if Play was pressed.
 */
- ( BOOL )												runWithOptions:( lsn::LSN_INPUT_MOVIE_OPTIONS * )_pimoOptions path:( std::string * )_psPath folder:( std::string * )_psFolder
	movie:( lsn::CInputMovie * )_pimMovie;
@end

@implementation LSNInputMovieDialog

/**
 * Shows the dialog (modal).
 *
 * \param _pimoOptions The options to edit.
 * \param _psPath The path of the movie.
 * \param _psFolder The folder in which Browse starts.
 * \param _pimMovie Receives the movie if Play is pressed.
 * \return Returns YES if Play was pressed.
 */
- ( BOOL )												runWithOptions:( lsn::LSN_INPUT_MOVIE_OPTIONS * )_pimoOptions path:( std::string * )_psPath folder:( std::string * )_psFolder
	movie:( lsn::CInputMovie * )_pimMovie {
	using namespace lsn;
	m_pimoOptions = _pimoOptions;
	m_psPath = _psPath;
	m_psFolder = _psFolder;
	m_pimResult = _pimMovie;
	m_eLoadError = CInputMovie::LSN_E_NO_FRAMES;
	m_bOk = NO;

	constexpr int iM = CPortableInputLayouts::LSN_M;
	constexpr int iTitle = CPortableInputLayouts::LSN_TITLE;
	constexpr int iCtrl = CPortableInputLayouts::LSN_CTRL;
	constexpr int iRow = CPortableInputLayouts::LSN_ROW;
	constexpr int iLabelH = CPortableInputLayouts::LSN_LABEL;
	constexpr int iW = 640;
	constexpr int iLabelW = 150;
	constexpr int iButtonW = 110;
	constexpr int iInfoH = iLabelH * 8 + iM;
	constexpr int iGroupX = iM;
	constexpr int iGroupW = iW - iM * 2;
	constexpr int iLabelX = iGroupX + iM;
	constexpr int iCtrlX = iLabelX + iLabelW;
	constexpr int iCtrlW = iGroupX + iGroupW - iM - iCtrlX;
	constexpr int iMovieH = iTitle + iRow + iInfoH + iM;
	constexpr int iPlaybackH = iTitle + iRow * 5 + iM;
	constexpr int iButtonsY = iM + iMovieH + iM + iPlaybackH + iM;
	constexpr int iH = iButtonsY + iCtrl + iM;
	auto aLabelRect = [&]( int _iY, int _iWidth ) {
		return LSN_UI_RECT{ iLabelX, _iY + (iCtrl - iLabelH) / 2, _iWidth, iLabelH };
	};

	LSNInputMovieFlippedView * pvContent = [[LSNInputMovieFlippedView alloc] initWithFrame:NSMakeRect( 0.0, 0.0, iW, iH )];
	int iY = iM;
	Group( pvContent, { iGroupX, iY, iGroupW, iMovieH }, CPortableStrings::m_pcImMovie );
	iY += iTitle;
	Label( pvContent, aLabelRect( iY, iLabelW ), CPortableStrings::m_pcImFile );
	m_ptfFile = Edit( pvContent, { iCtrlX, iY, iCtrlW - iButtonW - iM, iCtrl }, self, LSN_IMT_FILE );
	m_ptfFile.lineBreakMode = NSLineBreakByTruncatingHead;
	m_ptfFile.cell.scrollable = YES;
	m_ptfFile.stringValue = Ns( (*_psPath) );
	Button( pvContent, { iCtrlX + iCtrlW - iButtonW, iY, iButtonW, iCtrl }, CPortableStrings::m_pcImBrowse, self, @selector( button: ), LSN_IMT_BROWSE );
	iY += iRow;
	NSScrollView * psvInfo = [[NSScrollView alloc] initWithFrame:R( { iLabelX, iY, iGroupW - iM * 2, iInfoH } )];
	psvInfo.hasVerticalScroller = YES;
	psvInfo.borderType = NSBezelBorder;
	m_ptvInfo = [[NSTextView alloc] initWithFrame:psvInfo.bounds];
	m_ptvInfo.editable = NO;
	m_ptvInfo.selectable = YES;
	m_ptvInfo.richText = NO;
	m_ptvInfo.font = [NSFont systemFontOfSize:[NSFont smallSystemFontSize]];
	m_ptvInfo.autoresizingMask = NSViewWidthSizable;
	psvInfo.documentView = m_ptvInfo;
	[pvContent addSubview:psvInfo];
	[self setInfo:CPortableStrings::m_pcImInfoNone];

	iY = iM + iMovieH + iM;
	Group( pvContent, { iGroupX, iY, iGroupW, iPlaybackH }, CPortableStrings::m_pcImPlayback );
	iY += iTitle;
	Label( pvContent, aLabelRect( iY, iLabelW ), CPortableStrings::m_pcImStart );
	m_ppbStart = Popup( pvContent, { iCtrlX, iY, iCtrlW, iCtrl }, self, @selector( update: ), LSN_IMT_START );
	SetItems( m_ppbStart, { CPortableStrings::m_pcImFromPowerOn, CPortableStrings::m_pcImFromCurrent }, _pimoOptions->bFromPowerOn ? 0 : 1 );
	iY += iRow;
	m_ptfRamLabel = Label( pvContent, aLabelRect( iY, iLabelW ), CPortableStrings::m_pcImRam );
	m_ppbRam = Popup( pvContent, { iCtrlX, iY, iCtrlW, iCtrl }, self, @selector( update: ), LSN_IMT_RAM );
	SetItems( m_ppbRam, { CPortableStrings::m_pcImRamFceux, CPortableStrings::m_pcImRamFceuxInverted, CPortableStrings::m_pcImRamZeros,
		CPortableStrings::m_pcImRamOnes, CPortableStrings::m_pcImRamRandom, CPortableStrings::m_pcImRamCustom, CPortableStrings::m_pcImRamEmulator },
		int( RamIndex( _pimoOptions->rpRamPattern ) ) );
	iY += iRow;
	m_ptfPatternLabel = Label( pvContent, aLabelRect( iY, iLabelW ), CPortableStrings::m_pcImPattern );
	m_ptfPattern = Edit( pvContent, { iCtrlX, iY, iCtrlW, iCtrl }, self, LSN_IMT_PATTERN );
	m_ptfPattern.placeholderString = Ns( CPortableStrings::m_pcImPatternCue );
	m_ptfPattern.stringValue = Ns( PatternText( _pimoOptions->vCustomPattern ) );
	iY += iRow;
	Label( pvContent, aLabelRect( iY, iLabelW ), CPortableStrings::m_pcImOffset );
	m_ptfOffset = Edit( pvContent, { iCtrlX, iY, iCtrlW, iCtrl }, self, LSN_IMT_OFFSET );
	m_ptfOffset.placeholderString = Ns( CPortableStrings::m_pcImOffsetCue );
	m_ptfOffset.stringValue = _pimoOptions->i32FrameOffset ? Ns( std::to_string( _pimoOptions->i32FrameOffset ) ) : @"";
	iY += iRow;
	m_pbRecord = Check( pvContent, { iLabelX, iY, iGroupW - iM * 2, iCtrl }, CPortableStrings::m_pcImRecord, self, @selector( update: ), LSN_IMT_RECORD );
	m_pbRecord.state = _pimoOptions->bRecordVideo ? NSControlStateValueOn : NSControlStateValueOff;

	Button( pvContent, { iM, iButtonsY, iButtonW, iCtrl }, CPortableStrings::m_pcImFindMovies, self, @selector( button: ), LSN_IMT_FIND );
	NSButton * pbPlay = Button( pvContent, { iW - (iButtonW + iM) * 2, iButtonsY, iButtonW, iCtrl }, CPortableStrings::m_pcImPlay, self, @selector( button: ), LSN_IMT_PLAY );
	pbPlay.keyEquivalent = @"\r";
	NSButton * pbCancel = Button( pvContent, { iW - (iButtonW + iM), iButtonsY, iButtonW, iCtrl }, CPortableStrings::m_pcCancel, self, @selector( button: ), LSN_IMT_CANCEL );
	pbCancel.keyEquivalent = @"\033";

	if ( _psPath->size() ) { [self load:(*_psPath) applyDefaults:NO]; }
	[self update:nil];
	m_pwWindow = MakeWindow( CPortableStrings::m_pcImTitle, NSMakeSize( iW, iH ), pvContent );
	m_pwWindow.delegate = self;
	[NSApp runModalForWindow:m_pwWindow];
	[m_pwWindow orderOut:nil];
	return m_bOk;
}

/**
 * Shows text in the description of the movie.
 *
 * \param _sText The UTF-8 text.
 */
- ( void )												setInfo:( const std::string & )_sText {
	m_ptvInfo.string = Ns( lsn::CCheatsModel::Lines( _sText ) );
}

/**
 * Loads a movie and shows what it is (or why it could not be loaded).
 *
 * \param _sPath The UTF-8 path of the movie.
 * \param _bApplyDefaults If YES, the RAM pattern of the emulator that made the movie is selected.
 */
- ( void )												load:( const std::string & )_sPath applyDefaults:( BOOL )_bApplyDefaults {
	using namespace lsn;
	try {
		m_sLoaded = _sPath;
		m_eLoadError = m_imMovie.LoadFromFile( PathFromUtf8( _sPath ).u16string() );
		if ( m_eLoadError != CInputMovie::LSN_E_NONE ) {
			[self setInfo:InputMovieError( m_eLoadError )];
			return;
		}
		[self setInfo:m_imMovie.InfoText()];
		if ( _bApplyDefaults ) {
			[m_ppbRam selectItemAtIndex:RamIndex( m_imMovie.RamPattern() )];
			if ( m_imMovie.RamPattern() == CInputMovie::LSN_RP_CUSTOM ) { m_ptfPattern.stringValue = Ns( PatternText( m_imMovie.CustomRamPattern() ) ); }
		}
	}
	catch ( ... ) {
		m_eLoadError = CInputMovie::LSN_E_OUT_OF_MEMORY;
		[self setInfo:CPortableStrings::m_pcOutOfMemory];
	}
}

/**
 * Enables and disables controls according to the choices.
 *
 * \param _pSender The control that changed, or nil.
 */
- ( void )												update:( id )_pSender {
	const BOOL bPowerOn = m_ppbStart.indexOfSelectedItem != 1;
	const NSInteger iRam = m_ppbRam.indexOfSelectedItem;
	const BOOL bCustom = bPowerOn && iRam >= 0 && size_t( iRam ) < std::size( s_rpPatterns ) && s_rpPatterns[iRam] == lsn::CInputMovie::LSN_RP_CUSTOM;
	m_ptfRamLabel.textColor = bPowerOn ? [NSColor labelColor] : [NSColor disabledControlTextColor];
	m_ppbRam.enabled = bPowerOn;
	m_ptfPatternLabel.textColor = bCustom ? [NSColor labelColor] : [NSColor disabledControlTextColor];
	m_ptfPattern.enabled = bCustom;
}

/**
 * Shows an error and focuses the control at fault.
 *
 * \param _pcText The UTF-8 error.
 * \param _pcControl The control at fault, or nil.
 */
- ( void )												error:( const char * )_pcText focus:( NSControl * )_pcControl {
	NSAlert * paAlert = [[NSAlert alloc] init];
	paAlert.alertStyle = NSAlertStyleWarning;
	paAlert.messageText = Ns( lsn::CPortableStrings::m_pcImTitle );
	paAlert.informativeText = Ns( lsn::CCheatsModel::Lines( _pcText ? _pcText : "" ) );
	[paAlert runModal];
	if ( _pcControl && _pcControl.enabled ) {
		[m_pwWindow makeFirstResponder:_pcControl];
		if ( [_pcControl isKindOfClass:[NSTextField class]] ) { [( NSTextField * )_pcControl selectText:nil]; }
	}
}

/**
 * Loads the movie whose path was typed when the file edit loses the focus.
 *
 * \param _nNotification The notification.
 */
- ( void )												controlTextDidEndEditing:( NSNotification * )_nNotification {
	if ( _nNotification.object != m_ptfFile ) { return; }
	const std::string sPath = Trim( Str( m_ptfFile.stringValue ) );
	if ( sPath.size() && sPath != m_sLoaded ) { [self load:sPath applyDefaults:YES]; }
	[self update:nil];
}

/**
 * Asks for a movie file.
 */
- ( void )												browse {
	using namespace lsn;
	NSOpenPanel * popPanel = [NSOpenPanel openPanel];
	popPanel.message = Ns( CPortableStrings::m_pcImFileTypes );
	popPanel.canChooseDirectories = NO;
	popPanel.canChooseFiles = YES;
	popPanel.allowsMultipleSelection = NO;
	popPanel.allowedFileTypes = @[ @"fm2", @"fcm", @"bk2", @"mmo", @"FM2", @"FCM", @"BK2", @"MMO" ];
	const std::string sCur = Trim( Str( m_ptfFile.stringValue ) );
	std::string sFolder = sCur.size() ? ParentFolder( sCur ) : std::string();
	if ( sFolder.empty() ) { sFolder = (*m_psFolder); }
	if ( sFolder.size() ) { popPanel.directoryURL = [NSURL fileURLWithPath:Ns( sFolder ) isDirectory:YES]; }
	if ( [popPanel runModal] != NSModalResponseOK || !popPanel.URL.path ) { return; }
	const std::string sFile = Str( popPanel.URL.path );
	(*m_psFolder) = ParentFolder( sFile );
	m_ptfFile.stringValue = Ns( sFile );
	[self load:sFile applyDefaults:YES];
}

/**
 * Verifies the choices, copies them to the options, and closes the dialog.  If a choice is invalid, the error is shown instead.
 */
- ( void )												play {
	using namespace lsn;
	try {
		const std::string sFile = Trim( Str( m_ptfFile.stringValue ) );
		if ( sFile.empty() ) {
			[self error:CPortableStrings::m_pcImENoFile focus:m_ptfFile];
			return;
		}
		if ( sFile != m_sLoaded || m_eLoadError != CInputMovie::LSN_E_NONE ) { [self load:sFile applyDefaults:NO]; }
		if ( m_eLoadError != CInputMovie::LSN_E_NONE ) {
			[self error:(m_eLoadError == CInputMovie::LSN_E_OUT_OF_MEMORY ? CPortableStrings::m_pcOutOfMemory : InputMovieError( m_eLoadError )) focus:m_ptfFile];
			return;
		}
		LSN_INPUT_MOVIE_OPTIONS imoNew = (*m_pimoOptions);
		imoNew.bFromPowerOn = m_ppbStart.indexOfSelectedItem != 1;
		const NSInteger iRam = m_ppbRam.indexOfSelectedItem;
		imoNew.rpRamPattern = (iRam >= 0 && size_t( iRam ) < std::size( s_rpPatterns )) ? s_rpPatterns[iRam] : CInputMovie::LSN_RP_FCEUX;
		std::vector<uint8_t> vPattern;
		const bool bPatternOk = CInputMovie::ParseRamPattern( Str( m_ptfPattern.stringValue ), vPattern );
		if ( imoNew.bFromPowerOn && imoNew.rpRamPattern == CInputMovie::LSN_RP_CUSTOM && !bPatternOk ) {
			[self error:CPortableStrings::m_pcImEPattern focus:m_ptfPattern];
			return;
		}
		if ( bPatternOk ) { imoNew.vCustomPattern = vPattern; }
		const std::string sOffset = Trim( Str( m_ptfOffset.stringValue ) );
		int32_t i32Offset = 0;
		if ( sOffset.size() ) {
			char * pcEnd = nullptr;
			const long lVal = std::strtol( sOffset.c_str(), &pcEnd, 10 );
			if ( !pcEnd || (*pcEnd) != '\0' || lVal < -600 || lVal > 600 ) {
				[self error:CPortableStrings::m_pcImEOffset focus:m_ptfOffset];
				return;
			}
			i32Offset = int32_t( lVal );
		}
		imoNew.i32FrameOffset = i32Offset;
		imoNew.bRecordVideo = m_pbRecord.state == NSControlStateValueOn;
		(*m_pimoOptions) = std::move( imoNew );
		(*m_psPath) = sFile;
		(*m_psFolder) = ParentFolder( sFile );
		(*m_pimResult) = std::move( m_imMovie );
		m_bOk = YES;
		[NSApp stopModalWithCode:NSModalResponseOK];
	}
	catch ( ... ) {
		[self error:CPortableStrings::m_pcOutOfMemory focus:nil];
	}
}

/**
 * Handles the buttons.
 *
 * \param _pSender The button.
 */
- ( void )												button:( id )_pSender {
	switch ( [_pSender tag] ) {
		case LSN_IMT_BROWSE : {
			[self browse];
			break;
		}
		case LSN_IMT_FIND : {
			[[NSWorkspace sharedWorkspace] openURL:[NSURL URLWithString:Ns( s_pcTasVideosUrl )]];
			break;
		}
		case LSN_IMT_PLAY : {
			[m_pwWindow makeFirstResponder:nil];
			[self play];
			break;
		}
		case LSN_IMT_CANCEL : {
			[NSApp stopModalWithCode:NSModalResponseCancel];
			break;
		}
		default : {}
	}
	[self update:nil];
}

/**
 * Closes the dialog (as Cancel).
 *
 * \param _pwSender The window.
 * \return Returns NO (the modal loop closes the window).
 */
- ( BOOL )												windowShouldClose:( NSWindow * )_pwSender {
	[NSApp stopModalWithCode:NSModalResponseCancel];
	return NO;
}

@end

namespace lsn {

	/**
	 * Shows the Play Input Movie dialog (modal).
	 *
	 * \param _imoOptions The playback options to edit.  They are changed only if Play is pressed.
	 * \param _sPath The UTF-8 path of the movie.  It is changed only if Play is pressed.
	 * \param _sFolder The UTF-8 folder in which Browse starts.  It is changed whenever a movie is chosen.
	 * \param _imMovie Receives the loaded movie if Play is pressed.
	 * \return Returns true if Play was pressed.
	 */
	bool CMacInputMovieDialog::Show( LSN_INPUT_MOVIE_OPTIONS &_imoOptions, std::string &_sPath, std::string &_sFolder, CInputMovie &_imMovie ) {
		LSNInputMovieDialog * pimdDialog = [[LSNInputMovieDialog alloc] init];
		return [pimdDialog runWithOptions:&_imoOptions path:&_sPath folder:&_sFolder movie:&_imMovie];
	}

}

#endif
