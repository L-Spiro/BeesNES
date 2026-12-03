/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The model of the Video Recording Settings dialog of the macOS and Linux front ends (the logic of the Windows
 *	CVideoRecordingWindow), shared by both.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "../Options/LSNVideoExportOptions.h"
#include "../Video/LSNVideoExporter.h"

#include <string>
#include <vector>

namespace lsn {

	/**
	 * Class CVideoRecordingModel
	 * \brief The model of the Video Recording Settings dialog.
	 *
	 * Description: The model of the Video Recording Settings dialog of the macOS and Linux front ends (the logic of the Windows
	 *	CVideoRecordingWindow).  The front ends show its texts, selections, and check states, and pass the user's changes to it.  Every
	 *	number is an expression (such as "60*60").
	 */
	class CVideoRecordingModel {
	public :
		// == Enumerations.
		/** The edit fields. */
		enum LSN_TEXTS : uint32_t {
			LSN_T_FOLDER,																	/**< The output folder. */
			LSN_T_FFMPEG,																	/**< The FFmpeg path. */
			LSN_T_QUALITY,																	/**< The quality. */
			LSN_T_ALT_QUALITY,																/**< The alternative quality. */
			LSN_T_FPS,																		/**< The frame rate. */
			LSN_T_BITRATE,																	/**< The audio bitrate. */
			LSN_T_START,																	/**< The value of the start condition. */
			LSN_T_END,																		/**< The value of the end condition. */
			LSN_T_TOTAL,																	/**< The number of edit fields. */
		};

		/** The combo boxes (pop-up buttons). */
		enum LSN_COMBOS : uint32_t {
			LSN_C_FORMAT,																	/**< The video format. */
			LSN_C_PRESET,																	/**< The encoder speed preset. */
			LSN_C_PIXEL_FORMAT,																/**< The pixel format. */
			LSN_C_CODEC,																	/**< The audio codec. */
			LSN_C_START_COND,																/**< The start condition. */
			LSN_C_END_COND,																	/**< The end condition. */
			LSN_C_TOTAL,																	/**< The number of combo boxes. */
		};

		/** The check boxes. */
		enum LSN_CHECKS : uint32_t {
			LSN_K_LOSSLESS,																	/**< Lossless. */
			LSN_K_USE_ALT,																	/**< Use the alternative quality. */
			LSN_K_MATCH_CONSOLE,															/**< Match Console (frame rate). */
			LSN_K_BLEND,																	/**< Blend Frames When Not Matching the Console. */
			LSN_K_TOTAL,																	/**< The number of check boxes. */
		};

		/** The sliders (each with an edit field). */
		enum LSN_SLIDERS : uint32_t {
			LSN_S_QUALITY,																	/**< The quality. */
			LSN_S_ALT_QUALITY,																/**< The alternative quality. */
			LSN_S_BITRATE,																	/**< The audio bitrate. */
			LSN_S_TOTAL,																	/**< The number of sliders. */
		};

		/** The hints (labels that describe settings). */
		enum LSN_HINTS : uint32_t {
			LSN_H_QUALITY,																	/**< Describes the quality. */
			LSN_H_ALT_QUALITY,																/**< Describes the alternative quality. */
			LSN_H_BITRATE,																	/**< Describes the bitrate. */
			LSN_H_TOTAL,																	/**< The number of hints. */
		};

		/** The controls that can be enabled or disabled. */
		enum LSN_ENABLES : uint32_t {
			LSN_E_PRESET,																	/**< The preset combo box. */
			LSN_E_LOSSLESS,																	/**< The Lossless check box. */
			LSN_E_QUALITY,																	/**< The quality slider and edit. */
			LSN_E_USE_ALT,																	/**< The Use (alternative quality) check box. */
			LSN_E_ALT_QUALITY,																/**< The alternative-quality slider and edit. */
			LSN_E_FPS,																		/**< The frame-rate edit. */
			LSN_E_BLEND,																	/**< The Blend Frames check box. */
			LSN_E_BITRATE,																	/**< The bitrate slider and edit. */
			LSN_E_START,																	/**< The value of the start condition. */
			LSN_E_END,																		/**< The value of the end condition. */
			LSN_E_TOTAL,																	/**< The number of enables. */
		};


		// == Types.
		/**
		 * Struct LSN_ERROR
		 * \brief An invalid input.
		 *
		 * Description: An invalid input:  the UTF-8 message and the edit field to focus (or LSN_T_TOTAL).
		 */
		struct LSN_ERROR {
			std::string											sMessage;									/**< The UTF-8 message. */
			LSN_TEXTS											tField = LSN_T_TOTAL;						/**< The field to focus, or LSN_T_TOTAL. */
		};


		// == Functions.
		/**
		 * Prepares the model.
		 *
		 * \param _veoOptions The video-recording options to edit (copied).
		 * \param _rConsoleRate The frame rate of the current console.
		 * \param _sDefaultFolder The UTF-8 default movie folder (shown when no folder is set).
		 */
		void													Init( const LSN_VIDEO_EXPORT_OPTIONS &_veoOptions, CVideoExporter::LSN_RATE _rConsoleRate, const std::string &_sDefaultFolder );

		/**
		 * Gets the text of an edit field.
		 *
		 * \param _tField The field.
		 * \return Returns the UTF-8 text.
		 */
		const std::string &										Text( LSN_TEXTS _tField ) const { return m_sTexts[_tField < LSN_T_TOTAL ? _tField : 0]; }

		/**
		 * Sets the text of an edit field (as the user types).  A quality or bitrate moves its slider.
		 *
		 * \param _tField The field.
		 * \param _sText The UTF-8 text.
		 */
		void													SetText( LSN_TEXTS _tField, const std::string &_sText );

		/**
		 * Gets the cue (placeholder) of an edit field:  an example of what to enter.
		 *
		 * \param _tField The field.
		 * \return Returns the UTF-8 cue, or an empty string.
		 */
		std::string												Cue( LSN_TEXTS _tField ) const;

		/**
		 * Gets the items of a combo box.
		 *
		 * \param _cCombo The combo box.
		 * \return Returns the UTF-8 items.
		 */
		std::vector<std::string>								ComboItems( LSN_COMBOS _cCombo ) const;

		/**
		 * Gets the selected item of a combo box.
		 *
		 * \param _cCombo The combo box.
		 * \return Returns the index of the selected item, or -1.
		 */
		int32_t													ComboSel( LSN_COMBOS _cCombo ) const;

		/**
		 * Selects an item of a combo box.  Selecting another format first reads the shown format; if it is invalid, the selection does not
		 *	change and the error is returned.
		 *
		 * \param _cCombo The combo box.
		 * \param _i32Sel The index of the item.
		 * \param _eError Receives the error if the format could not change.
		 * \return Returns false if the selection could not change.
		 */
		bool													SetComboSel( LSN_COMBOS _cCombo, int32_t _i32Sel, LSN_ERROR &_eError );

		/**
		 * Gets the state of a check box.
		 *
		 * \param _kCheck The check box.
		 * \return Returns true if the check box is checked.
		 */
		bool													Check( LSN_CHECKS _kCheck ) const { return m_bChecks[_kCheck < LSN_K_TOTAL ? _kCheck : 0]; }

		/**
		 * Checks or unchecks a check box.  Checking Match Console shows the console's frame rate (as an example of how to enter a
		 *	fraction); unchecking it restores the custom frame rate.
		 *
		 * \param _kCheck The check box.
		 * \param _bChecked Whether the check box is checked.
		 */
		void													SetCheck( LSN_CHECKS _kCheck, bool _bChecked );

		/**
		 * Gets the number of positions of a slider minus 1.
		 *
		 * \param _sSlider The slider.
		 * \return Returns the highest position of the slider.
		 */
		int32_t													SliderMax( LSN_SLIDERS _sSlider ) const;

		/**
		 * Gets the position of a slider.
		 *
		 * \param _sSlider The slider.
		 * \return Returns the position of the slider.
		 */
		int32_t													SliderPos( LSN_SLIDERS _sSlider ) const { return m_i32SliderPos[_sSlider < LSN_S_TOTAL ? _sSlider : 0]; }

		/**
		 * Moves a slider (as the user drags it), setting the text of its edit field.
		 *
		 * \param _sSlider The slider.
		 * \param _i32Pos The position.
		 */
		void													SetSliderPos( LSN_SLIDERS _sSlider, int32_t _i32Pos );

		/**
		 * Gets a hint.
		 *
		 * \param _hHint The hint.
		 * \return Returns the UTF-8 hint.
		 */
		std::string												Hint( LSN_HINTS _hHint ) const;

		/**
		 * Determines whether a control is enabled.
		 *
		 * \param _eControl The control.
		 * \return Returns true if the control is enabled.
		 */
		bool													Enabled( LSN_ENABLES _eControl ) const;

		/**
		 * Restores the default settings of the shown format.
		 */
		void													Defaults();

		/**
		 * Verifies the inputs and copies them to options.
		 *
		 * \param _veoOptions Receives the options if every input is valid.
		 * \param _eError Receives the error if an input is invalid.
		 * \return Returns true if every input is valid.
		 */
		bool													Save( LSN_VIDEO_EXPORT_OPTIONS &_veoOptions, LSN_ERROR &_eError );

		/**
		 * Gets the default movie folder (shown when no folder is set).
		 *
		 * \return Returns the UTF-8 default movie folder.
		 */
		const std::string &										DefaultFolder() const { return m_sDefaultFolder; }

		/**
		 * Gets the folder from which to browse for FFmpeg:  the folder of the FFmpeg that would be used, or an empty string.
		 *
		 * \return Returns the UTF-8 folder.
		 */
		std::string												FfmpegFolder() const;

		/**
		 * Gets the text shown for a frame rate:  the number of frames per second if it is a whole number, otherwise {numerator,denominator}.
		 *
		 * \param _ui32Num The numerator.
		 * \param _ui32Den The denominator.
		 * \return Returns the text for the frame rate.
		 */
		static std::string										FrameRateText( uint32_t _ui32Num, uint32_t _ui32Den );

		/**
		 * Parses a frame rate:  a whole number of frames per second or a {numerator,denominator} pair of whole numbers (each an expression).
		 *
		 * \param _sText The text to parse.
		 * \param _ui32Num Receives the numerator.
		 * \param _ui32Den Receives the denominator.
		 * \return Returns true if the text is a valid frame rate.
		 */
		static bool												ParseFrameRate( const std::string &_sText, uint32_t &_ui32Num, uint32_t &_ui32Den );


	protected :
		// == Members.
		LSN_VIDEO_EXPORT_OPTIONS								m_veoWorking;								/**< The options being edited. */
		CVideoExporter::LSN_RATE								m_rConsoleRate;								/**< The frame rate of the current console. */
		std::string												m_sDefaultFolder;							/**< The default movie folder. */
		std::string												m_sTexts[LSN_T_TOTAL];						/**< The texts of the edit fields. */
		std::string												m_sCustomFps;								/**< The custom frame rate, kept while Match Console is checked. */
		int32_t													m_i32ComboSel[LSN_C_TOTAL] = {};			/**< The selected items of the combo boxes. */
		bool													m_bChecks[LSN_K_TOTAL] = {};				/**< The states of the check boxes. */
		int32_t													m_i32SliderPos[LSN_S_TOTAL] = {};			/**< The positions of the sliders. */
		LSN_VIDEO_FORMAT										m_vfShown = LSN_VF_H264;					/**< The format whose settings are shown. */
		std::vector<LSN_VIDEO_PIXEL_FORMAT>						m_vPixelFormats;							/**< The pixel formats of the pixel-format combo box. */
		std::vector<LSN_VIDEO_AUDIO_CODEC>						m_vCodecs;									/**< The audio codecs of the codec combo box. */


		// == Functions.
		/**
		 * Shows the settings of a video format.
		 *
		 * \param _vfFormat The video format whose settings (in m_veoWorking) are to be shown.
		 */
		void													LoadFormat( LSN_VIDEO_FORMAT _vfFormat );

		/**
		 * Reads the shown settings of a video format into m_veoWorking.
		 *
		 * \param _vfFormat The video format whose settings are shown.
		 * \param _eError Receives the error if an input is invalid.
		 * \return Returns true if every input is valid.
		 */
		bool													ReadFormat( LSN_VIDEO_FORMAT _vfFormat, LSN_ERROR &_eError );

		/**
		 * Reads the settings shared by every video format (the output, the frame blending, and the conditions) into m_veoWorking.
		 *
		 * \param _eError Receives the error if an input is invalid.
		 * \return Returns true if every input is valid.
		 */
		bool													ReadGlobal( LSN_ERROR &_eError );

		/**
		 * Shows the bitrate of an audio codec.
		 *
		 * \param _vacCodec The audio codec.
		 * \param _ui32Bitrate The bitrate to show.  It is replaced by the codec's best bitrate if the codec does not support it.
		 */
		void													LoadBitrate( LSN_VIDEO_AUDIO_CODEC _vacCodec, uint32_t _ui32Bitrate );

		/**
		 * Gets the selected audio codec.
		 *
		 * \return Returns the selected audio codec or LSN_VAC_TOTAL.
		 */
		LSN_VIDEO_AUDIO_CODEC									SelectedCodec() const;

		/**
		 * Gets the range of a slider.
		 *
		 * \param _sSlider The slider.
		 * \param _i32Min Receives the minimum value.
		 * \param _i32Max Receives the maximum value.
		 * \param _i32Step Receives the step between positions.
		 * \return Returns false if the slider has no range.
		 */
		bool													SliderRange( LSN_SLIDERS _sSlider, int32_t &_i32Min, int32_t &_i32Max, int32_t &_i32Step ) const;

		/**
		 * Sets a slider and its edit field to a value.
		 *
		 * \param _sSlider The slider.
		 * \param _i32Value The value.
		 */
		void													SetUpSlider( LSN_SLIDERS _sSlider, int32_t _i32Value );

		/**
		 * Reads a whole number in a range from an edit field.
		 *
		 * \param _tField The edit field.
		 * \param _i32Min The minimum value.
		 * \param _i32Max The maximum value.
		 * \param _i32Value Receives the value.
		 * \return Returns true if the field holds a whole number from _i32Min to _i32Max.
		 */
		bool													ReadRangedValue( LSN_TEXTS _tField, int32_t _i32Min, int32_t _i32Max, int32_t &_i32Value ) const;

		/**
		 * Gets the hint that describes a quality setting:  its name and range (or the name of its value).
		 *
		 * \param _vqdQuality The quality setting.
		 * \param _i32Value The current value.
		 * \return Returns the UTF-8 hint.
		 */
		static std::string										QualityHint( const LSN_VIDEO_QUALITY_DATA &_vqdQuality, int32_t _i32Value );

		/**
		 * Removes the whitespace from the start and end of a string.
		 *
		 * \param _sText The string to trim.
		 * \return Returns the trimmed string.
		 */
		static std::string										Trim( const std::string &_sText );
	};

}	// namespace lsn
