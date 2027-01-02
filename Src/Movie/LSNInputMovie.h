/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: An input-playback file (a "movie" of controller input, such as a TAS):  FCEUX (.fm2), FCE Ultra (.fcm), BizHawk (.bk2), and
 *	Mesen (.mmo).
 */


#pragma once

#include "../LSNLSpiroNes.h"

#include <string>
#include <vector>


namespace lsn {

	/**
	 * Class CInputMovie
	 * \brief An input-playback file (a "movie" of controller input, such as a TAS):  FCEUX (.fm2), FCE Ultra (.fcm), BizHawk (.bk2), and Mesen (.mmo).
	 *
	 * Description: An input-playback file (a "movie" of controller input, such as a TAS):  FCEUX (.fm2), FCE Ultra (.fcm), BizHawk (.bk2), and
	 *	Mesen (.mmo).
	 *	Each frame holds the buttons of controllers 1 and 2 (as LSN_INPUT_BITS) and any reset or power command.  A frame starts at the start
	 *	of vertical blank, as it does in all three emulators.
	 */
	class CInputMovie {
	public :
		// == Enumerations.
		/** The file formats. */
		enum LSN_FORMAT : uint8_t {
			LSN_F_UNKNOWN,																						/**< Not loaded. */
			LSN_F_FM2,																							/**< FCEUX (.fm2). */
			LSN_F_BK2,																							/**< BizHawk (.bk2). */
			LSN_F_MMO,																							/**< Mesen (.mmo). */
			LSN_F_FCM,																							/**< FCE Ultra and early FCEUX (.fcm). */
		};

		/** The commands a frame can carry. */
		enum LSN_COMMANDS : uint8_t {
			LSN_C_RESET																	= (1 << 0),				/**< Press Reset. */
			LSN_C_POWER																	= (1 << 1),				/**< Power-cycle the console. */
		};

		/** The patterns to which the CPU's internal RAM can be set at power-on. */
		enum LSN_RAM_PATTERN : uint8_t {
			LSN_RP_EMULATOR,																					/**< Leave the RAM as BeesNES powers it on. */
			LSN_RP_FCEUX,																						/**< 00 00 00 00 FF FF FF FF repeated (the FCEUX and BizHawk default). */
			LSN_RP_FCEUX_INVERTED,																				/**< FF FF FF FF 00 00 00 00 repeated. */
			LSN_RP_ZEROS,																						/**< All $00. */
			LSN_RP_ONES,																						/**< All $FF. */
			LSN_RP_RANDOM,																						/**< Random bytes. */
			LSN_RP_CUSTOM,																						/**< A custom repeating pattern. */
			LSN_RP_TOTAL,																						/**< The number of patterns. */
		};

		/** The reasons a file can fail to load. */
		enum LSN_ERRORS : uint8_t {
			LSN_E_NONE,																							/**< No error. */
			LSN_E_OPEN,																							/**< The file could not be read. */
			LSN_E_UNKNOWN_FORMAT,																				/**< The file is not an FM2, BK2, or MMO file. */
			LSN_E_BAD_FILE,																						/**< The file is damaged or missing its input log. */
			LSN_E_NO_FRAMES,																					/**< The file holds no input. */
			LSN_E_SAVESTATE,																					/**< The movie starts from a save state. */
			LSN_E_BINARY,																						/**< The movie is a binary FM2 file. */
			LSN_E_CONSOLE,																						/**< The movie is not for the NES/Famicom. */
			LSN_E_DEVICE,																						/**< The movie uses a device other than standard controllers. */
			LSN_E_FDS,																							/**< The movie is for the Famicom Disk System. */
			LSN_E_OUT_OF_MEMORY,																				/**< Not enough memory. */
			LSN_E_FCM_VERSION,																					/**< The movie is a version-1 FCM file (FCE Ultra 0.98.11 and earlier). */
		};


		// == Types.
		/**
		 * Struct LSN_FRAME
		 * \brief One frame of input.
		 *
		 * Description: One frame of input.
		 */
		struct LSN_FRAME {
			uint8_t												ui8Ports[2] = {};										/**< The buttons of controllers 1 and 2 (LSN_INPUT_BITS). */
			uint8_t												ui8Commands = 0;										/**< LSN_COMMANDS. */
		};


		// == Functions.
		/**
		 * Loads a movie file.
		 *
		 * \param _u16Path The path of the file.
		 * \return Returns LSN_E_NONE if the file was loaded.
		 */
		LSN_ERRORS												LoadFromFile( const std::u16string &_u16Path );

		/**
		 * Loads a movie from memory.  The format is decided by the contents (a ZIP file is BK2 or MMO by the files it holds).
		 *
		 * \param _vData The contents of the file.
		 * \return Returns LSN_E_NONE if the file was loaded.
		 */
		LSN_ERRORS												LoadFromMemory( const std::vector<uint8_t> &_vData );

		/**
		 * Gets the format of the loaded movie.
		 *
		 * \return Returns the format of the loaded movie.
		 */
		inline LSN_FORMAT										Format() const { return m_fFormat; }

		/**
		 * Gets the frames of the movie.
		 *
		 * \return Returns the frames of the movie.
		 */
		inline const std::vector<LSN_FRAME> &					Frames() const { return m_vFrames; }

		/**
		 * Gets the name of the ROM given in the movie, if any.
		 *
		 * \return Returns the UTF-8 name of the ROM given in the movie.
		 */
		inline const std::string &								RomName() const { return m_sRomName; }

		/**
		 * Gets the author given in the movie, if any.
		 *
		 * \return Returns the UTF-8 author given in the movie.
		 */
		inline const std::string &								Author() const { return m_sAuthor; }

		/**
		 * Gets the emulator (and version) that made the movie, if given.
		 *
		 * \return Returns the UTF-8 name of the emulator that made the movie.
		 */
		inline const std::string &								Emulator() const { return m_sEmulator; }

		/**
		 * Gets the rerecord count given in the movie.
		 *
		 * \return Returns the rerecord count given in the movie.
		 */
		inline uint64_t											Rerecords() const { return m_ui64Rerecords; }

		/**
		 * Determines whether the movie was made on a PAL console.
		 *
		 * \return Returns true if the movie was made on a PAL console.
		 */
		inline bool												IsPal() const { return m_bPal; }

		/**
		 * Gets the RAM pattern the emulator that made the movie used at power-on.
		 *
		 * \return Returns the RAM pattern the emulator that made the movie used at power-on.
		 */
		inline LSN_RAM_PATTERN									RamPattern() const { return m_rpRamPattern; }

		/**
		 * Gets the custom RAM pattern the emulator that made the movie used at power-on (when RamPattern() is LSN_RP_CUSTOM).
		 *
		 * \return Returns the custom RAM pattern.
		 */
		inline const std::vector<uint8_t> &						CustomRamPattern() const { return m_vRamPattern; }

		/**
		 * Gets the number of frames by which a command is late:  BizHawk and Mesen act on a Reset or Power command at the start of the frame
		 *	after the one that holds it.
		 *
		 * \return Returns the number of frames by which a command is late.
		 */
		uint32_t												CommandDelay() const { return (m_fFormat == LSN_F_FM2 || m_fFormat == LSN_F_FCM) ? 0 : 1; }

		/**
		 * Gets the row of the movie that is in effect from power-on until the first vertical blank (row N follows each Nth vertical blank).
		 *	FCEUX runs 2 frames without a vertical blank after power-on, so its first vertical blank starts row 2; BizHawk's first frame
		 *	ends at the first vertical blank (row 1 follows it); Mesen reads its first row at the first vertical blank (nothing is pressed
		 *	before it).
		 *
		 * \return Returns the row in effect from power-on until the first vertical blank.
		 */
		int32_t													InputOffset() const {
			switch ( m_fFormat ) {
				case LSN_F_FM2 : {}
				case LSN_F_FCM : { return 1; }
				case LSN_F_MMO : { return -1; }
				default : { return 0; }
			}
		}

		/**
		 * Gets the number of rows that pass between a Reset and the first vertical blank after it, beyond the 1 that passes in BeesNES (whose
		 *	PPU keeps running through a reset).  FCEUX runs 2 frames without a vertical blank after a reset and BizHawk restarts the PPU's
		 *	frame (1 frame without a vertical blank); Mesen also restarts it but reads rows only at vertical blanks.
		 *
		 * \return Returns the number of rows to skip after a Reset.
		 */
		int32_t													ResetRows() const {
			switch ( m_fFormat ) {
				case LSN_F_FM2 : {}
				case LSN_F_FCM : { return 2; }
				case LSN_F_BK2 : { return 1; }
				default : { return 0; }
			}
		}

		/**
		 * Gets the phase at which the emulator that made the movie powers up its PPU relative to its CPU.  Battletoads, among others, reads
		 *	its random numbers from a loop that vertical blanks interrupt, so a movie can sync only with the alignment it was made with.
		 *
		 *	BizHawk changed its power-on state in version 2.6.3, so a BizHawk movie uses the alignment of the version that last saved it.
		 *
		 * \return Returns the power-on alignment of the movie's emulator.
		 */
		LSN_POWER_ON_ALIGNMENT									PowerOnAlignment() const { return m_poaAlignment; }

		/**
		 * Determines whether each controller latch ends a row as well as each frame.  BizHawk's SubNESHawk core records a new row
		 *	whenever the game latches the controllers (OUT0 going from 1 to 0) and whenever a frame ends, so a game that reads its
		 *	controllers several times in a frame can be given different buttons for each read.
		 *
		 * \return Returns true if the rows of the movie end at controller latches as well as at the ends of frames.
		 */
		inline bool												RowPerLatch() const { return m_bRowPerLatch; }

		/**
		 * Gets the name of a format.
		 *
		 * \param _fFormat The format.
		 * \return Returns the UTF-8 name of the format.
		 */
		static const char *										FormatName( LSN_FORMAT _fFormat );

		/**
		 * Parses a custom RAM pattern:  hexadecimal bytes separated by spaces or commas (an optional "$" or "0x" may precede each).
		 *
		 * \param _sText The text to parse.
		 * \param _vPattern Receives the bytes.
		 * \return Returns true if the text holds 1 to 2048 bytes and nothing else.
		 */
		static bool												ParseRamPattern( const std::string &_sText, std::vector<uint8_t> &_vPattern );

		/**
		 * Fills RAM with a pattern.  LSN_RP_EMULATOR leaves the RAM unchanged.
		 *
		 * \param _pui8Ram The RAM to fill.
		 * \param _sSize The size of the RAM.
		 * \param _rpPattern The pattern.
		 * \param _vCustom The bytes of LSN_RP_CUSTOM.
		 */
		static void												FillRam( uint8_t * _pui8Ram, size_t _sSize, LSN_RAM_PATTERN _rpPattern, const std::vector<uint8_t> &_vCustom );

		/**
		 * Describes the movie for the Play Input Movie dialogs:  its format, length, ROM, author, emulator, rerecords, region, and any
		 *	resets or power cycles, one per line (separated by '\n').
		 *
		 * \return Returns the UTF-8 description.
		 */
		std::string												InfoText() const;

		/**
		 * Formats a length of time as [H:]MM:SS.ss.
		 *
		 * \param _dSeconds The length in seconds.
		 * \return Returns the formatted time.
		 */
		static std::string										TimeString( double _dSeconds );


	protected :
		// == Members.
		/** The frames. */
		std::vector<LSN_FRAME>									m_vFrames;
		/** The custom RAM pattern. */
		std::vector<uint8_t>									m_vRamPattern;
		/** The name of the ROM. */
		std::string												m_sRomName;
		/** The author. */
		std::string												m_sAuthor;
		/** The emulator that made the movie. */
		std::string												m_sEmulator;
		/** The rerecord count. */
		uint64_t												m_ui64Rerecords = 0;
		/** The format. */
		LSN_FORMAT												m_fFormat = LSN_F_UNKNOWN;
		/** The RAM pattern of the emulator that made the movie. */
		LSN_RAM_PATTERN											m_rpRamPattern = LSN_RP_FCEUX;
		/** PAL. */
		bool													m_bPal = false;
		/** Each controller latch ends a row (SubNESHawk). */
		bool													m_bRowPerLatch = false;
		/** The power-on alignment of the emulator that made the movie. */
		LSN_POWER_ON_ALIGNMENT									m_poaAlignment = LSN_POA_DEFAULT;


		// == Functions.
		/**
		 * Clears the movie.
		 */
		void													Clear();

		/**
		 * Loads an FCEUX movie.
		 *
		 * \param _sText The contents of the file.
		 * \return Returns LSN_E_NONE if the movie was loaded.
		 */
		LSN_ERRORS												LoadFm2( const std::string &_sText );

		/**
		 * Loads an FCE Ultra movie (FCM version 2).  The input is stored as a stream of button toggles, each with the number of frames since
		 *	the previous one.
		 *
		 * \param _vData The contents of the file.
		 * \return Returns LSN_E_NONE if the movie was loaded.
		 */
		LSN_ERRORS												LoadFcm( const std::vector<uint8_t> &_vData );

		/**
		 * Gets the name of an FCE Ultra or FCEUX version from its number.
		 *
		 * \param _ui32Version The version number (such as 9828 for 0.98.28 or 20605 for 2.6.5).
		 * \return Returns the name and version of the emulator.
		 */
		static std::string										FceuVersion( uint32_t _ui32Version );

		/**
		 * Gets the power-on alignment of a BizHawk version.
		 *
		 * \param _sVersion The value of the emuVersion key (such as "Version 2.11.1").  If empty or unreadable, the newest alignment is returned.
		 * \return Returns the power-on alignment of the given BizHawk version.
		 */
		static LSN_POWER_ON_ALIGNMENT							BizHawkAlignment( const std::string &_sVersion );

		/**
		 * Loads a BizHawk movie.
		 *
		 * \param _sHeader The contents of Header.txt.
		 * \param _sInput The contents of Input Log.txt.
		 * \param _sSync The contents of SyncSettings.json (may be empty).
		 * \return Returns LSN_E_NONE if the movie was loaded.
		 */
		LSN_ERRORS												LoadBk2( const std::string &_sHeader, const std::string &_sInput, const std::string &_sSync );

		/**
		 * Loads a Mesen movie.
		 *
		 * \param _sSettings The contents of GameSettings.txt.
		 * \param _sInput The contents of Input.txt.
		 * \return Returns LSN_E_NONE if the movie was loaded.
		 */
		LSN_ERRORS												LoadMmo( const std::string &_sSettings, const std::string &_sInput );

		/**
		 * Splits text into lines, removing carriage returns.
		 *
		 * \param _sText The text to split.
		 * \return Returns the lines.
		 */
		static std::vector<std::string>							Lines( const std::string &_sText );

		/**
		 * Splits a "key value" line at its first space.
		 *
		 * \param _sLine The line.
		 * \param _sKey Receives the key.
		 * \param _sValue Receives the value (with surrounding white space removed).
		 * \return Returns true if the line has a key.
		 */
		static bool												KeyValue( const std::string &_sLine, std::string &_sKey, std::string &_sValue );

		/**
		 * Splits text at a character.
		 *
		 * \param _sText The text to split.
		 * \param _cSep The separator.
		 * \return Returns the parts.
		 */
		static std::vector<std::string>							Split( const std::string &_sText, char _cSep );

		/**
		 * Compares two strings without regard to case.
		 *
		 * \param _sA The first string.
		 * \param _sB The second string.
		 * \return Returns true if the strings are equal without regard to case.
		 */
		static bool												EqualNoCase( const std::string &_sA, const std::string &_sB );

		/**
		 * Determines whether a string ends with another without regard to case.
		 *
		 * \param _sText The string to check.
		 * \param _sEnd The ending.
		 * \return Returns true if _sText ends with _sEnd.
		 */
		static bool												EndsWithNoCase( const std::string &_sText, const std::string &_sEnd );

		/**
		 * Converts a button name ("Up", "Select", etc.) to its LSN_INPUT_BITS bit.
		 *
		 * \param _sName The name.
		 * \return Returns the bit or 0 if the name is not a button of a standard controller.
		 */
		static uint8_t											ButtonBit( const std::string &_sName );
	};

}	// namespace lsn
