/**
 * Copyright L. Spiro 2024
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: My own implementation of a PAL filter.
 */

#pragma once

#include "../LSNLSpiroNes.h"
#include "../Event/LSNEvent.h"
#include "../Utilities/LSNAlignmentAllocator.h"
#include "../Utilities/LSNUtilities.h"
#include "LSNFilterBase.h"

#include "../Utilities/LSNSse4Neon.h"

#include <thread>

#pragma warning( push )
#pragma warning( disable : 4324 )	// warning C4324: 'lsn::CLSpiroPalFilterBase': structure was padded due to alignment specifier

namespace lsn {

	/**
	 * Class CLSpiroPalFilterBase
	 * \brief My own implementation of a PAL filter.
	 *
	 * Description: My own implementation of a PAL filter.
	 */
	class CLSpiroPalFilterBase {
	public :
		CLSpiroPalFilterBase();
		virtual ~CLSpiroPalFilterBase();


		// == Enumerations.
		/** The resolution of the sRGB table. **/
		enum : size_t {
			LSN_SRGB_RES									= 512,
		};

		/** Vertical (line) comb filters applied to the decoded chroma.  Each is non-recursive:  only decoded (not combed) lines are combined. */
		enum LSN_COMB_FILTER : uint8_t {
			LSN_CF_NONE										= 0,												/**< No comb filter.  Each line's chroma is used as decoded (PAL-S, "simple PAL"). */
			LSN_CF_DELAY_LINE,																					/**< 1H chroma delay line (PAL-D, standard PAL):  each line's chroma is averaged with the line above. */
			LSN_CF_3_LINE,																						/**< 2H (3-line) chroma comb:  each line's chroma is averaged with the lines above and below. */
			LSN_CF_TOTAL																						/**< The number of comb filters. */
		};

		/** The parts of a frame render that can be split across a barrier. */
		enum LSN_RENDER_PHASE : uint8_t {
			LSN_RP_FULL										= 0,												/**< Decode and convert each scanline (a comb filter needs the range to cover the whole frame). */
			LSN_RP_YUV,																							/**< Decode scanlines to Y/U/V only. */
			LSN_RP_RGB,																							/**< Comb (if enabled) and convert decoded scanlines to the output. */
		};


		// == Types.


		// == Functions.
		/**
		 * Sets the filter kernel size for both Y and chroma.
		 * 
		 * \param _ui32Size The new size of the filter.
		 * \return Returns true if the memory for the internal buffer(s) was allocated.
		 **/
		bool												SetKernelSize( uint32_t _ui32Size );

		/**
		 * Sets the Y filter kernel size.
		 * 
		 * \param _ui32Size The new size of the Y filter.
		 * \return Returns true if the memory for the internal buffer(s) was allocated.
		 **/
		bool												SetKernelSizeY( uint32_t _ui32Size );

		/**
		 * Sets the chroma (U/V) filter kernel size.
		 * 
		 * \param _ui32Size The new size of the chroma filter.
		 * \return Returns true if the memory for the internal buffer(s) was allocated.
		 **/
		bool												SetKernelSizeChroma( uint32_t _ui32Size );

		/**
		 * Gets the Y filter kernel size.
		 * 
		 * \return Returns the size of the Y filter kernel.
		 **/
		inline uint32_t										GetKernelSizeY() const { return m_ui32FilterKernelSizeY; }

		/**
		 * Gets the chroma (U/V) filter kernel size.
		 * 
		 * \return Returns the size of the chroma filter kernel.
		 **/
		inline uint32_t										GetKernelSizeChroma() const { return m_ui32FilterKernelSize; }

		/**
		 * Sets the vertical comb filter.
		 * 
		 * \param _cfFilter The comb filter to use.  LSN_CF_NONE disables comb filtering.
		 * \return Returns true if the memory for the internal buffer(s) was allocated.
		 **/
		bool												SetCombFilter( LSN_COMB_FILTER _cfFilter );

		/**
		 * Gets the vertical comb filter.
		 * 
		 * \return Returns the comb filter in use.
		 **/
		inline LSN_COMB_FILTER								GetCombFilter() const { return m_cfCombFilter; }

		/**
		 * Determines whether a vertical comb filter is in use.
		 * 
		 * \return Returns true if a comb filter is in use.
		 **/
		inline bool											CombFilterEnabled() const { return m_cfCombFilter != LSN_CF_NONE; }

		/**
		 * Sets the comb filter's weight:  the share of each output line's chroma that comes from the neighboring line(s).  0.5 is an ideal delay
		 *	line (1/2 + 1/2) or 3-line comb (1/4 + 1/2 + 1/4).  Lower values model a delay line with less gain on its delayed path.
		 * 
		 * \param _fWeight The weight, clamped to [0,1].
		 **/
		void												SetCombWeight( float _fWeight ) { m_fCombWeight = std::clamp( _fWeight, 0.0f, 1.0f ); }

		/**
		 * Gets the comb filter's weight.
		 * 
		 * \return Returns the share of each output line's chroma that comes from the neighboring line(s).
		 **/
		inline float										GetCombWeight() const { return m_fCombWeight; }

		/**
		 * Sets the width of the input.
		 * 
		 * \param _ui16Width The width to set.
		 * \return Returns true if the memory for the internal buffer(s) was allocated.
		 **/
		bool												SetWidth( uint16_t _ui16Width );

		/**
		 * Sets the width scale.
		 * 
		 * \param _ui16WidthScale The width scale to set.
		 * \return Returns true if the memory for the internal buffer(s) was allocated.
		 **/
		bool												SetWidthScale( uint16_t _ui16WidthScale );

		/**
		 * Sets the height of the input.
		 * 
		 * \param _ui16Height The height to set.
		 * \return Returns true if the memory for the internal buffer(s) was allocated.
		 **/
		bool												SetHeight( uint16_t _ui16Height );

		/**
		 * Sets the CRT gamma.
		 * 
		 * \param _fGamma The gamma to set.
		 **/
		void												SetGamma( float _fGamma );

		/**
		 * Enables or disables baking of monitor gamma into the gamma table.
		 * 
		 * \param _bApplyMonitorGamma If true, an sRGB curve to compensate for the monitor is applied to the gamma table.
		 **/
		void												SetMonitorGammaApply( bool _bApplyMonitorGamma );

		/**
		 * Sets the hue.
		 * 
		 * \param _fHue The hue to set.
		 **/
		void												SetHue( float _fHue );

		/**
		 * Sets the coefficients that convert the decoded Y'UV to R'G'B' (the decoder chip of the emulated television; see
		 *	CColorSpace::DemodulatorMatrix()):  R' = Y' + _pfMatrix[0] * U + _pfMatrix[1] * V, G' = Y' + _pfMatrix[2] * U + _pfMatrix[3] * V,
		 *	and B' = Y' + _pfMatrix[4] * U + _pfMatrix[5] * V.
		 * 
		 * \param _pfMatrix The 6 coefficients.
		 **/
		inline void											SetDemodulatorMatrix( const float * _pfMatrix ) {
			for ( size_t I = 0; I < 6; ++I ) { m_fDemodMatrix[I] = _pfMatrix[I]; }
		}

		/**
		 * Gets the coefficients that convert the decoded Y'UV to R'G'B' (see SetDemodulatorMatrix()).
		 * 
		 * \return Returns the 6 coefficients.
		 **/
		inline const float *								DemodulatorMatrix() const { return m_fDemodMatrix; }

		/**
		 * Sets the brightness:  the black level of the picture, as the brightness control of a television sets it.  It is added to
		 *	luma after the contrast gain (so it raises or lowers every channel equally and does not change the saturation).  0.0 leaves
		 *	the picture unchanged; 1.0 is the distance from black to white.
		 * 
		 * \param _fBrightness The brightness to set.
		 **/
		void												SetBrightness( float _fBrightness );

		/**
		 * Sets the saturation.
		 * 
		 * \param _fSat The saturation to set.
		 **/
		void												SetSaturation( float _fSat );

		/**
		 * Sets the contrast (picture):  the gain of the video amplifier, as the contrast control of a television sets it.  Luma and
		 *	chroma are both multiplied by it, so black stays black and the saturation of the picture is unchanged.
		 * 
		 * \param _fContrast The contrast to set.
		 **/
		void												SetContrast( float _fContrast );

		/**
		 * Sets the black level.
		 * 
		 * \param _fBlack The black level to set.
		 **/
		void												SetBlackLevel( float _fBlack );

		/**
		 * Sets the white level.
		 * 
		 * \param _fWhite The white level to set.
		 **/
		void												SetWhiteLevel( float _fWhite );

		/**
		 * Sets the number of signals per pixel.  10 for PAL, 8 for Dendy.
		 * 
		 * \param _ui16Value The value to set.
		 * \return Returns true if the memory for the internal buffer(s) was allocated.
		 **/
		bool												SetPixelToSignal( uint16_t _ui16Value );

		/**
		 * Gets how many signals each pixel generates.
		 * 
		 * \return Returns how many signals each pixel generates.
		 **/
		inline uint16_t										GetPixelToSignal() const { return m_ui16PixelToSignal; }

		/**
		 * Sets the chroma filter function.
		 * 
		 * \param _ffFunc The filter function.
		 * \param _fParm0 The first parameter of the filter function (its meaning depends on the function; see LSN_FILTER_FUNC).
		 * \param _fParm1 The second parameter of the filter function (its meaning depends on the function; see LSN_FILTER_FUNC).
		 **/
		void												SetFilterFuncChroma( LSN_FILTER_FUNC _ffFunc, float _fParm0 = 0.0f, float _fParm1 = 0.0f ) {
			m_ffFilterFunc = _ffFunc;
			m_fFilterFuncParms[0] = _fParm0;
			m_fFilterFuncParms[1] = _fParm1;
			GenFilterKernel( m_ui32FilterKernelSize );
		}

		/**
		 * Gets the chroma filter function.
		 * 
		 * \return Returns the chroma filter function.
		 **/
		inline LSN_FILTER_FUNC								GetFilterFuncChroma() const { return m_ffFilterFunc; }

		/**
		 * Gets a parameter of the chroma filter function.
		 * 
		 * \param _sIdx The index of the parameter (0 or 1).
		 * \return Returns the requested parameter of the chroma filter function.
		 **/
		inline float										GetFilterFuncChromaParm( size_t _sIdx ) const { return m_fFilterFuncParms[_sIdx&1]; }

		/**
		 * Sets the Y filter function.
		 * 
		 * \param _ffFunc The filter function.
		 * \param _fParm0 The first parameter of the filter function (its meaning depends on the function; see LSN_FILTER_FUNC).
		 * \param _fParm1 The second parameter of the filter function (its meaning depends on the function; see LSN_FILTER_FUNC).
		 **/
		void												SetFilterFuncY( LSN_FILTER_FUNC _ffFunc, float _fParm0 = 0.0f, float _fParm1 = 0.0f ) {
			m_ffFilterFuncY = _ffFunc;
			m_fFilterFuncParmsY[0] = _fParm0;
			m_fFilterFuncParmsY[1] = _fParm1;
			GenFilterKernelY( m_ui32FilterKernelSizeY );
		}

		/**
		 * Gets the Y filter function.
		 * 
		 * \return Returns the Y filter function.
		 **/
		inline LSN_FILTER_FUNC								GetFilterFuncY() const { return m_ffFilterFuncY; }

		/**
		 * Gets a parameter of the Y filter function.
		 * 
		 * \param _sIdx The index of the parameter (0 or 1).
		 * \return Returns the requested parameter of the Y filter function.
		 **/
		inline float										GetFilterFuncYParm( size_t _sIdx ) const { return m_fFilterFuncParmsY[_sIdx&1]; }

		/**
		 * Gets the width scale (how many output samples each input pixel becomes horizontally).
		 * 
		 * \return Returns the width scale.
		 **/
		inline uint16_t										GetWidthScale() const { return m_ui16WidthScale; }

		/**
		 * Gets the CRT gamma (see SetGamma()).  Named differently from CGpuFilterBase::GetGamma() because the GPU versions of this filter
		 *	derive from both.
		 * 
		 * \return Returns the CRT gamma.
		 **/
		inline float										GetCrtGamma() const { return m_fGammaSetting; }

		/**
		 * Gets the hue.
		 * 
		 * \return Returns the hue, in radians.
		 **/
		inline float										GetHue() const { return m_fHueSetting; }

		/**
		 * Gets the brightness.
		 * 
		 * \return Returns the brightness.
		 **/
		inline float										GetBrightness() const { return m_fBrightnessSetting; }

		/**
		 * Gets the saturation.
		 * 
		 * \return Returns the saturation.
		 **/
		inline float										GetSaturation() const { return m_fSaturationSetting; }

		/**
		 * Gets the contrast.
		 * 
		 * \return Returns the contrast.
		 **/
		inline float										GetContrast() const { return m_fContrastSetting; }

		/**
		 * Gets the black level.
		 * 
		 * \return Returns the black level.
		 **/
		inline float										GetBlackLevel() const { return m_fBlackSetting; }

		/**
		 * Gets the white level.
		 * 
		 * \return Returns the white level.
		 **/
		inline float										GetWhiteLevel() const { return m_fWhiteSetting; }

		/**
		 * Sets the bleed (how much of each kernel is spread to its neighbors).  Regenerates the filter kernels.
		 * 
		 * \param _fBleed The bleed amount.
		 **/
		void												SetBleed( float _fBleed ) {
			m_fBleed = _fBleed;
			GenFilterKernel( m_ui32FilterKernelSize );
			GenFilterKernelY( m_ui32FilterKernelSizeY );
		}

		/**
		 * Gets the bleed.
		 * 
		 * \return Returns the bleed amount.
		 **/
		inline float										GetBleed() const { return m_fBleed; }

		/**
		 * Gets the phosphor decay time.
		 * 
		 * \return Returns the time it takes the phosphors to decay to 0.001.
		 **/
		inline float										GetPhosphorDecayPeriod() const { return m_fPhosphorDecayTime; }

		/**
		 * Gets the initial phosphor decay level.
		 * 
		 * \return Returns the strength of the phosphor decay.
		 **/
		inline float										GetPhosphorDecayLevel() const { return m_fInitPhosphorDecay; }

		/**
		 * Sets the phospher decay time.
		 * 
		 * \param _fTime The time it takes the phosphors to decay to 0.001.
		 **/
		void												SetPhosphorDecayPeriod( float _fTime = 1.79113161563873291015625f ) {
			m_fPhosphorDecayTime = _fTime;
			m_fPhosphorDecayRateGreen = static_cast<float>(CUtilities::DecayMultiplier( m_fInitPhosphorDecay, 0.001f, m_fPhosphorDecayTime, m_fFps ));
			m_fPhosphorDecayRateRed = static_cast<float>(CUtilities::DecayMultiplier( m_fInitPhosphorDecay, 0.001f, m_fPhosphorDecayTime * 0.45f, m_fFps ));
			m_fPhosphorDecayRateBlue = static_cast<float>(CUtilities::DecayMultiplier( m_fInitPhosphorDecay, 0.001f, m_fPhosphorDecayTime * 0.25f, m_fFps ));
		}

		/**
		 * Sets the FPS of the hardware.
		 * 
		 * \param _fFps The FPS to set.
		 **/
		void												SetFps( float _fFps  = 50.006977081298828125f ) {
			m_fFps = _fFps;
			m_fPhosphorDecayRateGreen = static_cast<float>(CUtilities::DecayMultiplier( m_fInitPhosphorDecay, 0.001f, m_fPhosphorDecayTime, m_fFps ));
			m_fPhosphorDecayRateRed = static_cast<float>(CUtilities::DecayMultiplier( m_fInitPhosphorDecay, 0.001f, m_fPhosphorDecayTime * 0.45f, m_fFps ));
			m_fPhosphorDecayRateBlue = static_cast<float>(CUtilities::DecayMultiplier( m_fInitPhosphorDecay, 0.001f, m_fPhosphorDecayTime * 0.25f, m_fFps ));
		}

		/**
		 * Enables or disables the phosphor decay of the software filter (the GPU filters have their own; see CGpuFilterBase).
		 * 
		 * \param _bEnable If true, the software filter simulates phosphor decay.
		 **/
		inline void											SetSoftwarePhosphorDecay( bool _bEnable ) { m_bSoftwarePhosphorDecay = _bEnable; }

		/**
		 * Gets whether the software filter simulates phosphor decay.
		 * 
		 * \return Returns true if the software filter simulates phosphor decay.
		 **/
		inline bool											GetSoftwarePhosphorDecay() const { return m_bSoftwarePhosphorDecay; }

		/**
		 * Sets the initial phosphor decay level.
		 * 
		 * \param _fLevel The strength of the phosphor decay.
		 **/
		void												SetPhosphorDecayLevel( float _fLevel = 0.25f ) {
			m_fInitPhosphorDecay = _fLevel;
			m_fPhosphorDecayRateGreen = static_cast<float>(CUtilities::DecayMultiplier( m_fInitPhosphorDecay, 0.001f, m_fPhosphorDecayTime, m_fFps ));
			m_fPhosphorDecayRateRed = static_cast<float>(CUtilities::DecayMultiplier( m_fInitPhosphorDecay, 0.001f, m_fPhosphorDecayTime * 0.45f, m_fFps ));
			m_fPhosphorDecayRateBlue = static_cast<float>(CUtilities::DecayMultiplier( m_fInitPhosphorDecay, 0.001f, m_fPhosphorDecayTime * 0.25f, m_fFps ));
		}


	protected :
		// == Enumerations.
		/** Metrics. */
		enum {
			LSN_MAX_FILTER_SIZE								= 128,												/**< The maximum size of the gather for generating YIQ values. */
		};


		// == Types.
		/** A 4-element float vector for mega-SIMD. */
#ifdef LSN_SSE4_1_OR_NEON
		typedef __m128										simd_4;
#else
		/** A plain 4-float vector when no SIMD path is compiled. */
		struct alignas( 16 ) simd_4 { float f[4]; };
#endif	// #ifdef LSN_SSE4_1_OR_NEON
#ifdef __AVX__
		/** 8 stacked floats (32 bytes) for the filter/phase tables. */
		typedef __m256										LSN_STACKED_8;
#else
		/** 8 stacked floats (32 bytes) for the filter/phase tables (the SSE 4.1/NEON paths use the first 4). */
		struct alignas( 32 ) LSN_STACKED_8 { float f[8]; };
#endif	// #ifdef __AVX__


		// == Members.
		float												m_fFps = 50.006977081298828125f;					/**< The FPS. */
		uint16_t											m_ui16Width = 0;									/**< The last input width. */
		uint16_t											m_ui16Height = 0;									/**< The last input height. */
		uint32_t											m_ui32FinalStride = 0;								/**< The final stride. */

#if defined( __AVX__ ) || defined( LSN_SSE4_1_OR_NEON )
		LSN_STACKED_8										m_mStackedFilterTable[LSN_MAX_FILTER_SIZE];			/**< A stack of chroma filter kernels such that each filter index aligns to 32 bytes. */
		LSN_STACKED_8										m_mStackedFilterTableY[LSN_MAX_FILTER_SIZE];		/**< A stack of Y filter kernels such that each filter index aligns to 32 bytes. */
		LSN_STACKED_8										m_mStackedCosTable[12];								/**< 8 elements of the cosine table stacked. */
		LSN_STACKED_8										m_mStackedSinTable[12];								/**< 8 elements of the sine table stacked. */
#endif	// #if defined( __AVX__ ) || defined( LSN_SSE4_1_OR_NEON )
#ifdef __AVX512F__
		__m512												m_mStackedFilterTable512[LSN_MAX_FILTER_SIZE];		/**< A stack of chroma filter kernels such that each filter index aligns to 64 bytes. */
		__m512												m_mStackedFilterTable512Y[LSN_MAX_FILTER_SIZE];		/**< A stack of Y filter kernels such that each filter index aligns to 64 bytes. */
		__m512												m_mStackedCosTable512[12];							/**< 16 elements of the cosine table stacked. */
		__m512												m_mStackedSinTable512[12];							/**< 16 elements of the sine table stacked. */
#endif	// #ifdef __AVX__
		
		LSN_ALIGN( 32 )
		float												m_fFilter[LSN_MAX_FILTER_SIZE];						/**< The chroma filter kernel. */
		float												m_fFilterY[LSN_MAX_FILTER_SIZE];					/**< The Y filter kernel. */
		float												m_fBleed = 0.35;									/**< The bleed amount. */

		LSN_FILTER_FUNC										m_ffFilterFunc = LSN_FF_BOX;						/**< The filter function for chroma. */
		float												m_fFilterFuncParms[2] = { 0.0f, 0.0f };				/**< The parameters of the chroma filter function. */
		LSN_FILTER_FUNC										m_ffFilterFuncY = LSN_FF_BOX;						/**< The filter function for Y. */
		float												m_fFilterFuncParmsY[2] = { 0.0f, 0.0f };			/**< The parameters of the Y filter function. */
		uint32_t											m_ui32FilterKernelSize = 12;						/**< The kernel size for the chroma (U/V) gather during YUV creation. */
		uint32_t											m_ui32FilterKernelSizeY = 12;						/**< The kernel size for the Y gather during YUV creation. */
		std::vector<float, CAlignmentAllocator<float>>		m_vSignalBuffer;									/**< The intermediate signal buffer for a single scanline. */
		std::vector<float *>								m_vSignalStart;										/**< Points into m_vSignalBuffer.data() at the first location that is both >= to (LSN_MAX_FILTER_SIZE/2) floats and aligned to a 64-byte address. */
		uint32_t											m_ui32SignalPad = 0;								/**< The number of signals (a multiple of 16) before and after each scanline in m_vSignalBuffer, filled with the edge pixels. */
		std::vector<simd_4, CAlignmentAllocator<simd_4>>		m_vY;												/**< The YIQ Y buffer (64-byte aligned for the AVX loads). */
		std::vector<simd_4, CAlignmentAllocator<simd_4>>		m_vI;												/**< The YIQ I buffer (64-byte aligned for the AVX loads). */
		std::vector<simd_4, CAlignmentAllocator<simd_4>>		m_vQ;												/**< The YIQ Q buffer (64-byte aligned for the AVX loads). */
		std::vector<float, CAlignmentAllocator<float>>		m_vBlendBuffer;										/**< The blend buffer. */
		std::vector<float, CAlignmentAllocator<float>>		m_vICombed;											/**< The comb-filtered I (V) buffer. */
		std::vector<float, CAlignmentAllocator<float>>		m_vQCombed;											/**< The comb-filtered Q (U) buffer. */
		LSN_COMB_FILTER										m_cfCombFilter = LSN_CF_NONE;						/**< The vertical comb filter. */
		float												m_fCombWeight = 0.5f;								/**< The share of each output line's chroma that comes from the neighboring line(s). */
		//std::vector<uint8_t>								m_vRgbBuffer;										/**< The output created by calling FilterFrame(). */
		uint16_t											m_ui16ScaledWidth = 0;								/**< Output width. */
		uint16_t											m_ui16PixelToSignal = 10;							/**< How many signals each pixel generates. */
		uint16_t											m_ui16WidthScale = 10;								/**< Scale factor between input and output width. */

		float												m_fPhaseCosTable[12];								/**< The cosine phase table. */
		float												m_fPhaseSinTable[12];								/**< The sine phase table. */

		uint32_t											m_ui32Gamma[LSN_SRGB_RES];							/**< The gamma curve. */
		uint32_t											m_ui32GammaG[LSN_SRGB_RES];							/**< The gamma curve for green. */
		uint8_t												m_ui8Gamma[LSN_SRGB_RES];							/**< The gamma curve. */
		uint8_t												m_ui8GammaG[LSN_SRGB_RES];							/**< The gamma curve for green. */
		float												m_NormalizedLevels[16];								/**< Normalized levels. */
		bool												m_bHandleMonitorGamma = true;						/**< If true, the monitor is assumed to be sRGB and an sRGB monitor curve is baked into gamma. */
		bool												m_bPreProcessNormalization = true;					/**< If true, the signals are normalized once in a preprocessing step. Otherwise normalization happens in real-time after noise has been mixed in. Software preprocesses normalization while GPU filters do it in real-time for correctness. */

		// ** SETTINGS ** //
		float												m_fHueSetting = 0.0f;								/**< The hue. */
		float												m_fDemodMatrix[6] = { 0.0f, 1.139883025203f, -0.394642233974f, -0.580621847591f, 2.032061872219f, 0.0f };	/**< The Y'UV-to-R'G'B' coefficients (R from U and V, G from U and V, B from U and V; see SetDemodulatorMatrix()). */
		float												m_fGammaSetting = 2.2f;								/**< The CRT gamma curve. */
		float												m_fBrightnessSetting = 0.0f;						/**< The brightness setting (a black-level offset). */
		float												m_fSaturationSetting = 1.0f;						/**< The saturation setting. */
		float												m_fContrastSetting = 1.0f;							/**< The contrast setting (a gain from black). */
		float												m_fBlackSetting = 0.0f;								/**< Black level. */
		float												m_fWhiteSetting = 1.100f;							/**< White level. */
		float												m_fPhosphorDecayRateGreen = 0.940216839313507080078125f;	/**< Phosphor decay rate. PAL-N (Argentina Famiclone): 0.940785944461822509765625f. */
		float												m_fPhosphorDecayRateRed = 0.95f * 0.9f;				/**< Red phosphor decay rate. */
		float												m_fPhosphorDecayRateBlue = 0.95f * 0.85f;			/**< Blue phosphor decay rate. */
		float												m_fInitPhosphorDecay = 0.25f;						/**< Initial phosphor decay. */
		float												m_fPhosphorDecayTime = 1.79113161563873291015625f;	/**< The time it takes for the phosphors to decay to 0.001. */
		bool												m_bSoftwarePhosphorDecay = true;					/**< If true, the software filter simulates phosphor decay. */


		// == Functions.
		/**
		 * Converts a 9-bit PPU output index to a PAL signal.
		 * 
		 * \param _ui16Pixel The PPU output index to convert.
		 * \param _ui16Phase The phase counter.
		 * \return Returns the signal produced by the PPU output index.
		 * \param _sRowIdx The scanline index.
		 **/
		inline float										IndexToPalSignal( uint16_t _ui16Pixel, uint16_t _ui16Phase, size_t _sRowIdx );

		/**
		 * Converts a 9-bit PPU output palette value to 8 signals.
		 * 
		 * \param _pfDst The destination for the 8 signals.
		 * \param _ui16Pixel The PPU output index to convert.
		 * \param _ui16Cycle The cycle count for the pixel (modulo 12).
		 * \param _sRowIdx The scanline index.
		 **/
		inline void											PixelToPalSignals( float * _pfDst, uint16_t _ui16Pixel, uint16_t _ui16Cycle, size_t _sRowIdx );

		/**
		 * Creates a single scanline from 9-bit PPU output to a float buffer of YIQ values.
		 * 
		 * \param _pfDstY The destination for where to begin storing the YIQ Y values.  Must be aligned to a 16-byte boundary.
		 * \param _pfDstI The destination for where to begin storing the YIQ I values.  Must be aligned to a 16-byte boundary.
		 * \param _pfDstQ The destination for where to begin storing the YIQ Q values.  Must be aligned to a 16-byte boundary.
		 * \param _pui16Pixels The start of the 9-bit PPU output for this scanline.
		 * \param _ui16Cycle The cycle count at the start of the scanline.
		 * \param _sRowIdx The scanline index.
		 **/
		void												ScanlineToYiq( float * _pfDstY, float * _pfDstI, float * _pfDstQ, const uint16_t * _pui16Pixels, uint16_t _ui16Cycle, size_t _sRowIdx );

		/**
		 * Renders a range of scanlines.  When the comb filter is enabled, the range must be the whole frame, since combing reads the scanlines
		 *	above and below.
		 * 
		 * \param _pui8Pixels The input array of 9-bit PPU outputs.
		 * \param _ui16Start Index of the first scanline to render.
		 * \param _ui16End INdex of the end scanline.
		 * \param _ui64RenderStartCycle The PPU cycle at the start of the frame being rendered.
		 * \param _pui8Dst Pointers to the start of the destination buffer.
		 * \param _sPitch The pitch of the rows in the scanline buffer.
		 **/
		template <bool _bStoreToInt = true, bool _bPhosphorDecay = true>
		void												RenderScanlineRange( const uint8_t * _pui8Pixels, uint16_t _ui16Start, uint16_t _ui16End, uint64_t _ui64RenderStartCycle, uint8_t * _pui8Dst, size_t _sPitch );

		/**
		 * Renders one phase of a range of scanlines.  With a comb filter, every scanline must finish LSN_RP_YUV before any scanline starts
		 *	LSN_RP_RGB, because combing reads the neighboring scanlines.
		 * 
		 * \param _rpPhase The phase to render.
		 * \param _pui8Pixels The input array of 9-bit PPU outputs.
		 * \param _ui16Start Index of the first scanline to render.
		 * \param _ui16End Index of the end scanline.
		 * \param _ui64RenderStartCycle The PPU cycle at the start of the frame being rendered.
		 * \param _pui8Dst Pointers to the start of the destination buffer.
		 * \param _sPitch The pitch of the rows in the scanline buffer.
		 **/
		template <bool _bStoreToInt = true, bool _bPhosphorDecay = true>
		void												RenderScanlinePhase( LSN_RENDER_PHASE _rpPhase, const uint8_t * _pui8Pixels, uint16_t _ui16Start, uint16_t _ui16End, uint64_t _ui64RenderStartCycle, uint8_t * _pui8Dst, size_t _sPitch );

		/**
		 * Renders a range of scanlines for the software filter, with or without phosphor decay (see SetSoftwarePhosphorDecay()).
		 * 
		 * \param _pui8Pixels The input array of 9-bit PPU outputs.
		 * \param _ui16Start Index of the first scanline to render.
		 * \param _ui16End Index of the end scanline.
		 * \param _ui64RenderStartCycle The PPU cycle at the start of the frame being rendered.
		 * \param _pui8Dst Pointers to the start of the destination buffer.
		 * \param _sPitch The pitch of the rows in the scanline buffer.
		 **/
		inline void											RenderScanlineRangeSoftware( const uint8_t * _pui8Pixels, uint16_t _ui16Start, uint16_t _ui16End, uint64_t _ui64RenderStartCycle, uint8_t * _pui8Dst, size_t _sPitch );

		/**
		 * Renders one phase of a range of scanlines for the software filter, with or without phosphor decay (see SetSoftwarePhosphorDecay()).
		 * 
		 * \param _rpPhase The phase to render.
		 * \param _pui8Pixels The input array of 9-bit PPU outputs.
		 * \param _ui16Start Index of the first scanline to render.
		 * \param _ui16End Index of the end scanline.
		 * \param _ui64RenderStartCycle The PPU cycle at the start of the frame being rendered.
		 * \param _pui8Dst Pointers to the start of the destination buffer.
		 * \param _sPitch The pitch of the rows in the scanline buffer.
		 **/
		inline void											RenderScanlinePhaseSoftware( LSN_RENDER_PHASE _rpPhase, const uint8_t * _pui8Pixels, uint16_t _ui16Start, uint16_t _ui16End, uint64_t _ui64RenderStartCycle, uint8_t * _pui8Dst, size_t _sPitch );

		/**
		 * Decodes a range of scanlines to Y/U/V without converting them.
		 * 
		 * \param _pui8Pixels The input array of 9-bit PPU outputs.
		 * \param _ui16Start Index of the first scanline to decode.
		 * \param _ui16End Index of the end scanline.
		 * \param _ui64RenderStartCycle The PPU cycle at the start of the frame being rendered.
		 **/
		void												DecodeScanlineRange( const uint8_t * _pui8Pixels, uint16_t _ui16Start, uint16_t _ui16End, uint64_t _ui64RenderStartCycle );

		/**
		 * Applies the 1H (delay-line) comb filter to the chroma of a decoded scanline, writing the result to m_vICombed/m_vQCombed.  Only decoded
		 *	(uncombed) scanlines are read.  The scanline above the first scanline is taken as the first scanline itself.
		 * 
		 * \param _sScanline The scanline to comb.
		 **/
		void												CombScanline1H( size_t _sScanline );

		/**
		 * Applies the 2H (3-line) comb filter to the chroma of a decoded scanline, writing the result to m_vICombed/m_vQCombed.  Only decoded
		 *	(uncombed) scanlines are read.  Missing neighbors (above the first or below the last scanline) are taken as the scanline itself.
		 * 
		 * \param _sScanline The scanline to comb.
		 **/
		void												CombScanline2H( size_t _sScanline );

		/**
		 * Generates the phase sin/cos tables.
		 * 
		 * \param _fHue The hue offset.
		 **/
		void												GenPhaseTables( float _fHue );

		/**
		 * Fills the __m128 registers with the black level and (white-black) level.
		 **/
		void												GenNormalizedSignals();

		/**
		 * Generates the chroma filter kernel.
		 * 
		 * \param _ui32Width The width of the kernel.
		 **/
		void												GenFilterKernel( uint32_t _ui32Width );

		/**
		 * Generates the Y filter kernel.
		 * 
		 * \param _ui32Width The width of the kernel.
		 **/
		void												GenFilterKernelY( uint32_t _ui32Width );

		/**
		 * Allocates the YIQ buffers for a given width and height.
		 * 
		 * \param _ui16W The width of the buffers.
		 * \param _ui16H The height of the buffers.
		 * \param _ui16Scale The width scale factor.
		 * \return Returns true if the allocations succeeded.
		 **/
		virtual bool										AllocYiqBuffers( uint16_t _ui16W, uint16_t _ui16H, uint16_t _ui16Scale );

#ifdef __AVX512F__
		/**
		 * Performs chroma convolution on 16 values at a time.
		 * 
		 * \param _pfSignals The source signals to convolve.
		 * \param _sFilterIdx The chroma filter table index.
		 * \param _sCosIdx The cosine table index.
		 * \param _sSinIdx The sine table index.
		 * \param _mCos The summed result of cosine convolution.
		 * \param _mSin The summed result of sine convolution.
		 **/
		inline void											Convolution16( float * _pfSignals, size_t _sFilterIdx, size_t _sCosIdx, size_t _sSinIdx, __m512 &_mCos, __m512 &_mSin );

		/**
		 * Performs Y convolution on 16 values at a time.
		 * 
		 * \param _pfSignals The source signals to convolve.
		 * \param _sFilterIdx The Y filter table index.
		 * \param _mSignal The summed result of signal convolution.
		 **/
		inline void											Convolution16Y( float * _pfSignals, size_t _sFilterIdx, __m512 &_mSignal );

		/**
		 * Performs chroma convolution on 16 values at a time.
		 * 
		 * \param _pfSignals The source signals to convolve.
		 * \param _sFilterIdx The chroma filter table index.
		 * \param _sCosIdx The cosine table index.
		 * \param _sSinIdx The sine table index.
		 * \param _mCos The summed result of cosine convolution.
		 * \param _mSin The summed result of sine convolution.
		 **/
		inline void											Convolution16_Fma( float * _pfSignals, size_t _sFilterIdx, size_t _sCosIdx, size_t _sSinIdx, __m512 &_mCos, __m512 &_mSin );

		/**
		 * Performs Y convolution on 16 values at a time.
		 * 
		 * \param _pfSignals The source signals to convolve.
		 * \param _sFilterIdx The Y filter table index.
		 * \param _mSignal The summed result of signal convolution.
		 **/
		inline void											Convolution16Y_Fma( float * _pfSignals, size_t _sFilterIdx, __m512 &_mSignal );
#endif	// #ifdef __AVX512F__

#ifdef __AVX__
		/**
		 * Performs chroma convolution on 8 values at a time.
		 * 
		 * \param _pfSignals The source signals to convolve.
		 * \param _sFilterIdx The chroma filter table index.
		 * \param _sCosIdx The cosine table index.
		 * \param _sSinIdx The sine table index.
		 * \param _mCos The summed result of cosine convolution.
		 * \param _mSin The summed result of sine convolution.
		 **/
		inline void											Convolution8( float * _pfSignals, size_t _sFilterIdx, size_t _sCosIdx, size_t _sSinIdx, __m256 &_mCos, __m256 &_mSin );

		/**
		 * Performs Y convolution on 8 values at a time.
		 * 
		 * \param _pfSignals The source signals to convolve.
		 * \param _sFilterIdx The Y filter table index.
		 * \param _mSignal The summed result of signal convolution.
		 **/
		inline void											Convolution8Y( float * _pfSignals, size_t _sFilterIdx, __m256 &_mSignal );

		/**
		 * Performs chroma convolution on 8 values at a time.
		 * 
		 * \param _pfSignals The source signals to convolve.
		 * \param _sFilterIdx The chroma filter table index.
		 * \param _sCosIdx The cosine table index.
		 * \param _sSinIdx The sine table index.
		 * \param _mCos The summed result of cosine convolution.
		 * \param _mSin The summed result of sine convolution.
		 **/
		inline void											Convolution8_Fma( float * _pfSignals, size_t _sFilterIdx, size_t _sCosIdx, size_t _sSinIdx, __m256 &_mCos, __m256 &_mSin );

		/**
		 * Performs Y convolution on 8 values at a time.
		 * 
		 * \param _pfSignals The source signals to convolve.
		 * \param _sFilterIdx The Y filter table index.
		 * \param _mSignal The summed result of signal convolution.
		 **/
		inline void											Convolution8Y_Fma( float * _pfSignals, size_t _sFilterIdx, __m256 &_mSignal );
#endif	// #ifdef __AVX__

#ifdef LSN_SSE4_1_OR_NEON
		/**
		 * Performs chroma convolution on 4 values at a time.
		 * 
		 * \param _pfSignals The source signals to convolve.
		 * \param _sFilterIdx The chroma filter table index.
		 * \param _sCosIdx The cosine table index.
		 * \param _sSinIdx The sine table index.
		 * \param _mCos The summed result of cosine convolution.
		 * \param _mSin The summed result of sine convolution.
		 **/
		inline void											Convolution4( float * _pfSignals, size_t _sFilterIdx, size_t _sCosIdx, size_t _sSinIdx, __m128 &_mCos, __m128 &_mSin );

		/**
		 * Performs Y convolution on 4 values at a time.
		 * 
		 * \param _pfSignals The source signals to convolve.
		 * \param _sFilterIdx The Y filter table index.
		 * \param _mSignal The summed result of signal convolution.
		 **/
		inline void											Convolution4Y( float * _pfSignals, size_t _sFilterIdx, __m128 &_mSignal );
#endif	// #ifdef LSN_SSE4_1_OR_NEON

		/**
		 * Converts a single scanline of YIQ values in m_vY/m_vI/m_vQ (or m_vY/m_vICombed/m_vQCombed) to BGRA values in the same scanline of m_vRgbBuffer.
		 * 
		 * \tparam _bCombed If true, the chroma is read from m_vICombed/m_vQCombed.
		 * \param _sScanline The scanline to convert.
		 * \param _pui8Dst Pointers to the start of the destination buffer.
		 * \param _sPitch The pitch of the rows in the scanline buffer.
		 **/
		template <bool _bStoreToInt = true, bool _bPhosphorDecay = true, bool _bCombed = false>
		void												ConvertYiqToBgra( size_t _sScanline, uint8_t * _pui8Dst, size_t _sPitch );
	};
	


	// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
	// DEFINITIONS
	// * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
	// == Functions.
	/**
	 * Converts a 9-bit PPU output index to a PAL signal.
	 * 
	 * \param _ui16Pixel The PPU output index to convert.
	 * \param _ui16Phase The phase counter.
	 * \return Returns the signal produced by the PPU output index.
	 * \param _sRowIdx The scanline index.
	 **/
	inline float CLSpiroPalFilterBase::IndexToPalSignal( uint16_t _ui16Pixel, uint16_t _ui16Phase, size_t _sRowIdx ) {
		// Decode the NES color.
		uint16_t ui16Color = (_ui16Pixel & 0x0F);								// 0..15 "cccc".
		uint16_t ui16Level = (ui16Color >= 0xE) ? 1 : (_ui16Pixel >> 4) & 3;	// 0..3  "ll".  For colors 14..15, level 1 is forced.
		uint16_t ui16Emphasis = (_ui16Pixel >> 6);								// 0..7  "eee".

#define LSN_INCOLORPHASE( COLOR )					(((COLOR) + _ui16Phase) % 12 < 6)
#define LSN_PALCOLOR( COLOR )						((_sRowIdx & 1) == 0) ? (-(COLOR - 5) % 12) : COLOR
		// When de-emphasis bits are set, some parts of the signal are attenuated:
		// Colors [14..15] are not affected by de-emphasis.
		uint16_t ui16Atten = ((ui16Color < 0xE) &&
			(((ui16Emphasis & 1) && LSN_INCOLORPHASE( LSN_PALCOLOR( 0xC ) )) ||
			((ui16Emphasis & 2) && LSN_INCOLORPHASE( LSN_PALCOLOR( 0x4 ) )) ||
			((ui16Emphasis & 4) && LSN_INCOLORPHASE( LSN_PALCOLOR( 0x8 ) )))) ? 8 : 0;

		// The square wave for this color alternates between these two voltages:
		float fLow  = m_NormalizedLevels[ui16Level+ui16Atten];
		float fHigh = (&m_NormalizedLevels[4])[ui16Level+ui16Atten];
		if LSN_UNLIKELY( ui16Color == 0 ) { return fHigh; }						// For color 0, only high level is emitted.
		if LSN_UNLIKELY( ui16Color > 12 ) { return fLow; }						// For colors 13..15, only low level is emitted.

		// alter phase on every other scanline
		return LSN_INCOLORPHASE( LSN_PALCOLOR( ui16Color ) ) ? fHigh : fLow;
#undef LSN_PALCOLOR
#undef LSN_INCOLORPHASE
	}

	/**
	 * Converts a 9-bit PPU output palette value to 8 signals.
	 * 
	 * \param _pfDst The destination for the 8 signals.
	 * \param _ui16Pixel The PPU output index to convert.
	 * \param _ui16Cycle The cycle count for the pixel (modulo 12).
	 * \param _sRowIdx The scanline index.
	 **/
	inline void CLSpiroPalFilterBase::PixelToPalSignals( float * _pfDst, uint16_t _ui16Pixel, uint16_t _ui16Cycle, size_t _sRowIdx ) {
		for ( size_t I = 0; I < m_ui16PixelToSignal; ++I ) {
			(*_pfDst++) = IndexToPalSignal( _ui16Pixel, uint16_t( _ui16Cycle + I ), _sRowIdx );
		}
	}

	/**
	 * Renders a range of scanlines.  When the comb filter is enabled, the range must be the whole frame, since combing reads the scanlines
	 *	above and below.
	 * 
	 * \param _pui8Pixels The input array of 9-bit PPU outputs.
	 * \param _ui16Start Index of the first scanline to render.
	 * \param _ui16End INdex of the end scanline.
	 * \param _ui64RenderStartCycle The PPU cycle at the start of the frame being rendered.
	 * \param _pui8Dst Pointers to the start of the destination buffer.
	 * \param _sPitch The pitch of the rows in the scanline buffer.
	 **/
	template <bool _bStoreToInt, bool _bPhosphorDecay>
	void CLSpiroPalFilterBase::RenderScanlineRange( const uint8_t * _pui8Pixels, uint16_t _ui16Start, uint16_t _ui16End, uint64_t _ui64RenderStartCycle, uint8_t * _pui8Dst, size_t _sPitch ) {
		if LSN_UNLIKELY( CombFilterEnabled() ) {
			// Combing reads the neighboring scanlines, so the whole range is decoded first.
			RenderScanlinePhase<_bStoreToInt, _bPhosphorDecay>( LSN_RP_YUV, _pui8Pixels, _ui16Start, _ui16End, _ui64RenderStartCycle, _pui8Dst, _sPitch );
			RenderScanlinePhase<_bStoreToInt, _bPhosphorDecay>( LSN_RP_RGB, _pui8Pixels, _ui16Start, _ui16End, _ui64RenderStartCycle, _pui8Dst, _sPitch );
			return;
		}
		float * pfY = reinterpret_cast<float *>(m_vY.data());
		float * pfI = reinterpret_cast<float *>(m_vI.data());
		float * pfQ = reinterpret_cast<float *>(m_vQ.data());
		size_t sYiqStride = m_ui16ScaledWidth; // * (sizeof( simd_4 ) / sizeof( float ));
		pfY += sYiqStride * _ui16Start;
		pfI += sYiqStride * _ui16Start;
		pfQ += sYiqStride * _ui16Start;
		for ( uint16_t H = _ui16Start; H < _ui16End; ++H ) {
			const uint16_t * pui6PixelRow = reinterpret_cast<const uint16_t *>(_pui8Pixels + (m_ui16Width * sizeof( uint16_t )) * H);
			ScanlineToYiq( pfY, pfI, pfQ, pui6PixelRow, uint16_t( ((_ui64RenderStartCycle + LSN_PM_PAL_DOTS_X * H) * 8) % 12 ), H );
			ConvertYiqToBgra<_bStoreToInt, _bPhosphorDecay>( H, _pui8Dst, _sPitch );
			pfY += sYiqStride;
			pfI += sYiqStride;
			pfQ += sYiqStride;
		}
	}

	/**
	 * Renders one phase of a range of scanlines.  With a comb filter, every scanline must finish LSN_RP_YUV before any scanline starts
	 *	LSN_RP_RGB, because combing reads the neighboring scanlines.
	 * 
	 * \param _rpPhase The phase to render.
	 * \param _pui8Pixels The input array of 9-bit PPU outputs.
	 * \param _ui16Start Index of the first scanline to render.
	 * \param _ui16End Index of the end scanline.
	 * \param _ui64RenderStartCycle The PPU cycle at the start of the frame being rendered.
	 * \param _pui8Dst Pointers to the start of the destination buffer.
	 * \param _sPitch The pitch of the rows in the scanline buffer.
	 **/
	template <bool _bStoreToInt, bool _bPhosphorDecay>
	void CLSpiroPalFilterBase::RenderScanlinePhase( LSN_RENDER_PHASE _rpPhase, const uint8_t * _pui8Pixels, uint16_t _ui16Start, uint16_t _ui16End, uint64_t _ui64RenderStartCycle, uint8_t * _pui8Dst, size_t _sPitch ) {
		switch ( _rpPhase ) {
			case LSN_RP_YUV : {
				DecodeScanlineRange( _pui8Pixels, _ui16Start, _ui16End, _ui64RenderStartCycle );
				break;
			}
			case LSN_RP_RGB : {
				if LSN_LIKELY( m_cfCombFilter == LSN_CF_DELAY_LINE ) {
					for ( uint16_t H = _ui16Start; H < _ui16End; ++H ) {
						CombScanline1H( H );
						ConvertYiqToBgra<_bStoreToInt, _bPhosphorDecay, true>( H, _pui8Dst, _sPitch );
					}
				}
				else if ( m_cfCombFilter == LSN_CF_3_LINE ) {
					for ( uint16_t H = _ui16Start; H < _ui16End; ++H ) {
						CombScanline2H( H );
						ConvertYiqToBgra<_bStoreToInt, _bPhosphorDecay, true>( H, _pui8Dst, _sPitch );
					}
				}
				else {
					for ( uint16_t H = _ui16Start; H < _ui16End; ++H ) {
						ConvertYiqToBgra<_bStoreToInt, _bPhosphorDecay>( H, _pui8Dst, _sPitch );
					}
				}
				break;
			}
			default : {
				RenderScanlineRange<_bStoreToInt, _bPhosphorDecay>( _pui8Pixels, _ui16Start, _ui16End, _ui64RenderStartCycle, _pui8Dst, _sPitch );
			}
		}
	}

#ifdef __AVX512F__
	/**
	 * Performs chroma convolution on 16 values at a time.
	 * 
	 * \param _pfSignals The source signals to convolve.
	 * \param _sFilterIdx The chroma filter table index.
	 * \param _sCosIdx The cosine table index.
	 * \param _sSinIdx The sine table index.
	 * \param _mCos The summed result of cosine convolution.
	 * \param _mSin The summed result of sine convolution.
	 **/
	inline void CLSpiroPalFilterBase::Convolution16( float * _pfSignals, size_t _sFilterIdx, size_t _sCosIdx, size_t _sSinIdx, __m512 &_mCos, __m512 &_mSin ) {
		// Load the signals.
		__m512 mSignals = _mm512_loadu_ps( _pfSignals );
		// Load the filter weights.
		__m512 mFilter = _mm512_load_ps( reinterpret_cast<float *>(&m_mStackedFilterTable512[_sFilterIdx] ) );
		// Load the cosine values.
		__m512 mCos = _mm512_load_ps( reinterpret_cast<float *>(&m_mStackedCosTable512[_sCosIdx] ) );

		// Multiply Signals and weights.
		__m512 mLevels = _mm512_mul_ps( mSignals, mFilter );
		// Load the sine values.
		__m512 mSin = _mm512_load_ps( reinterpret_cast<float *>(&m_mStackedSinTable512[_sSinIdx] ) );

		// Multiply levels and cosines.
		_mCos = _mm512_add_ps( _mCos, _mm512_mul_ps( mLevels, mCos ) );
		// Multiply levels and sines.
		_mSin = _mm512_add_ps( _mSin, _mm512_mul_ps( mLevels, mSin ) );
	}

	/**
	 * Performs Y convolution on 16 values at a time.
	 * 
	 * \param _pfSignals The source signals to convolve.
	 * \param _sFilterIdx The Y filter table index.
	 * \param _mSignal The summed result of signal convolution.
	 **/
	inline void CLSpiroPalFilterBase::Convolution16Y( float * _pfSignals, size_t _sFilterIdx, __m512 &_mSignal ) {
		// Load the signals.
		__m512 mSignals = _mm512_loadu_ps( _pfSignals );
		// Load the filter weights.
		__m512 mFilter = _mm512_load_ps( reinterpret_cast<float *>(&m_mStackedFilterTable512Y[_sFilterIdx] ) );

		// Accumulate the weighted signals.
		_mSignal = _mm512_add_ps( _mSignal, _mm512_mul_ps( mSignals, mFilter ) );
	}

	/**
	 * Performs chroma convolution on 16 values at a time.
	 * 
	 * \param _pfSignals The source signals to convolve.
	 * \param _sFilterIdx The chroma filter table index.
	 * \param _sCosIdx The cosine table index.
	 * \param _sSinIdx The sine table index.
	 * \param _mCos The summed result of cosine convolution.
	 * \param _mSin The summed result of sine convolution.
	 **/
	inline void CLSpiroPalFilterBase::Convolution16_Fma( float * _pfSignals, size_t _sFilterIdx, size_t _sCosIdx, size_t _sSinIdx, __m512 &_mCos, __m512 &_mSin ) {
		// Load the signals.
		__m512 mSignals = _mm512_loadu_ps( _pfSignals );
		// Load the filter weights.
		__m512 mFilter = _mm512_load_ps( reinterpret_cast<float *>(&m_mStackedFilterTable512[_sFilterIdx] ) );
		// Load the cosine values.
		__m512 mCos = _mm512_load_ps( reinterpret_cast<float *>(&m_mStackedCosTable512[_sCosIdx] ) );

		// Multiply Signals and weights.
		__m512 mLevels = _mm512_mul_ps( mSignals, mFilter );
		// Load the sine values.
		__m512 mSin = _mm512_load_ps( reinterpret_cast<float *>(&m_mStackedSinTable512[_sSinIdx] ) );

		// Multiply levels and cosines.
		_mCos = _mm512_fmadd_ps( mLevels, mCos, _mCos );
		// Multiply levels and sines.
		_mSin = _mm512_fmadd_ps( mLevels, mSin, _mSin );
	}

	/**
	 * Performs Y convolution on 16 values at a time.
	 * 
	 * \param _pfSignals The source signals to convolve.
	 * \param _sFilterIdx The Y filter table index.
	 * \param _mSignal The summed result of signal convolution.
	 **/
	inline void CLSpiroPalFilterBase::Convolution16Y_Fma( float * _pfSignals, size_t _sFilterIdx, __m512 &_mSignal ) {
		// Load the signals.
		__m512 mSignals = _mm512_loadu_ps( _pfSignals );
		// Load the filter weights.
		__m512 mFilter = _mm512_load_ps( reinterpret_cast<float *>(&m_mStackedFilterTable512Y[_sFilterIdx] ) );

		// Accumulate the weighted signals.
		_mSignal = _mm512_fmadd_ps( mSignals, mFilter, _mSignal );
	}
#endif	// #ifdef __AVX512F__

#ifdef __AVX__
	/**
	 * Performs chroma convolution on 8 values at a time.
	 * 
	 * \param _pfSignals The source signals to convolve.
	 * \param _sFilterIdx The chroma filter table index.
	 * \param _sCosIdx The cosine table index.
	 * \param _sSinIdx The sine table index.
	 * \param _mCos The summed result of cosine convolution.
	 * \param _mSin The summed result of sine convolution.
	 **/
	inline void CLSpiroPalFilterBase::Convolution8( float * _pfSignals, size_t _sFilterIdx, size_t _sCosIdx, size_t _sSinIdx, __m256 &_mCos, __m256 &_mSin ) {
		// Load the signals.
		__m256 mSignals = _mm256_loadu_ps( _pfSignals );
		// Load the filter weights.
		__m256 mFilter = _mm256_load_ps( reinterpret_cast<float *>(&m_mStackedFilterTable[_sFilterIdx] ) );
		// Load the cosine values.
		__m256 mCos = _mm256_load_ps( reinterpret_cast<float *>(&m_mStackedCosTable[_sCosIdx] ) );

		// Multiply Signals and weights.
		__m256 mLevels = _mm256_mul_ps( mSignals, mFilter );
		// Load the sine values.
		__m256 mSin = _mm256_load_ps( reinterpret_cast<float *>(&m_mStackedSinTable[_sSinIdx] ) );

		// Multiply levels and cosines.
		_mCos = _mm256_add_ps( _mCos, _mm256_mul_ps( mLevels, mCos ) );
		// Multiply levels and sines.
		_mSin = _mm256_add_ps( _mSin, _mm256_mul_ps( mLevels, mSin ) );
	}

	/**
	 * Performs Y convolution on 8 values at a time.
	 * 
	 * \param _pfSignals The source signals to convolve.
	 * \param _sFilterIdx The Y filter table index.
	 * \param _mSignal The summed result of signal convolution.
	 **/
	inline void CLSpiroPalFilterBase::Convolution8Y( float * _pfSignals, size_t _sFilterIdx, __m256 &_mSignal ) {
		// Load the signals.
		__m256 mSignals = _mm256_loadu_ps( _pfSignals );
		// Load the filter weights.
		__m256 mFilter = _mm256_load_ps( reinterpret_cast<float *>(&m_mStackedFilterTableY[_sFilterIdx] ) );

		// Accumulate the weighted signals.
		_mSignal = _mm256_add_ps( _mSignal, _mm256_mul_ps( mSignals, mFilter ) );
	}

	/**
	 * Performs chroma convolution on 8 values at a time.
	 * 
	 * \param _pfSignals The source signals to convolve.
	 * \param _sFilterIdx The chroma filter table index.
	 * \param _sCosIdx The cosine table index.
	 * \param _sSinIdx The sine table index.
	 * \param _mCos The summed result of cosine convolution.
	 * \param _mSin The summed result of sine convolution.
	 **/
	inline void CLSpiroPalFilterBase::Convolution8_Fma( float * _pfSignals, size_t _sFilterIdx, size_t _sCosIdx, size_t _sSinIdx, __m256 &_mCos, __m256 &_mSin ) {
		// Load the signals.
		__m256 mSignals = _mm256_loadu_ps( _pfSignals );
		// Load the filter weights.
		__m256 mFilter = _mm256_load_ps( reinterpret_cast<float *>(&m_mStackedFilterTable[_sFilterIdx] ) );
		// Load the cosine values.
		__m256 mCos = _mm256_load_ps( reinterpret_cast<float *>(&m_mStackedCosTable[_sCosIdx] ) );

		// Multiply Signals and weights.
		__m256 mLevels = _mm256_mul_ps( mSignals, mFilter );
		// Load the sine values.
		__m256 mSin = _mm256_load_ps( reinterpret_cast<float *>(&m_mStackedSinTable[_sSinIdx] ) );

		// Multiply levels and cosines.
		_mCos = _mm256_fmadd_ps( mLevels, mCos, _mCos );
		// Multiply levels and sines.
		_mSin = _mm256_fmadd_ps( mLevels, mSin, _mSin );
	}

	/**
	 * Performs Y convolution on 8 values at a time.
	 * 
	 * \param _pfSignals The source signals to convolve.
	 * \param _sFilterIdx The Y filter table index.
	 * \param _mSignal The summed result of signal convolution.
	 **/
	inline void CLSpiroPalFilterBase::Convolution8Y_Fma( float * _pfSignals, size_t _sFilterIdx, __m256 &_mSignal ) {
		// Load the signals.
		__m256 mSignals = _mm256_loadu_ps( _pfSignals );
		// Load the filter weights.
		__m256 mFilter = _mm256_load_ps( reinterpret_cast<float *>(&m_mStackedFilterTableY[_sFilterIdx] ) );

		// Accumulate the weighted signals.
		_mSignal = _mm256_fmadd_ps( mSignals, mFilter, _mSignal );
	}
#endif	// #ifdef __AVX__

#ifdef LSN_SSE4_1_OR_NEON
	/**
	 * Performs chroma convolution on 4 values at a time.
	 * 
	 * \param _pfSignals The source signals to convolve.
	 * \param _sFilterIdx The chroma filter table index.
	 * \param _sCosIdx The cosine table index.
	 * \param _sSinIdx The sine table index.
	 * \param _mCos The summed result of cosine convolution.
	 * \param _mSin The summed result of sine convolution.
	 **/
	inline void CLSpiroPalFilterBase::Convolution4( float * _pfSignals, size_t _sFilterIdx, size_t _sCosIdx, size_t _sSinIdx, __m128 &_mCos, __m128 &_mSin ) {
		// Load the signals.
		__m128 mSignals = _mm_loadu_ps( _pfSignals );
		// Load the filter weights.
		__m128 mFilter = _mm_load_ps( reinterpret_cast<float *>(&m_mStackedFilterTable[_sFilterIdx] ) );
		// Load the cosine values.
		__m128 mCos = _mm_load_ps( reinterpret_cast<float *>(&m_mStackedCosTable[_sCosIdx] ) );

		// Multiply Signals and weights.
		__m128 mLevels = _mm_mul_ps( mSignals, mFilter );
		// Load the sine values.
		__m128 mSin = _mm_load_ps( reinterpret_cast<float *>(&m_mStackedSinTable[_sSinIdx] ) );

		// Multiply levels and cosines.
		_mCos = _mm_add_ps( _mCos, _mm_mul_ps( mLevels, mCos ) );
		// Multiply levels and sines.
		_mSin = _mm_add_ps( _mSin, _mm_mul_ps( mLevels, mSin ) );
	}

	/**
	 * Performs Y convolution on 4 values at a time.
	 * 
	 * \param _pfSignals The source signals to convolve.
	 * \param _sFilterIdx The Y filter table index.
	 * \param _mSignal The summed result of signal convolution.
	 **/
	inline void CLSpiroPalFilterBase::Convolution4Y( float * _pfSignals, size_t _sFilterIdx, __m128 &_mSignal ) {
		// Load the signals.
		__m128 mSignals = _mm_loadu_ps( _pfSignals );
		// Load the filter weights.
		__m128 mFilter = _mm_load_ps( reinterpret_cast<float *>(&m_mStackedFilterTableY[_sFilterIdx] ) );

		// Accumulate the weighted signals.
		_mSignal = _mm_add_ps( _mSignal, _mm_mul_ps( mSignals, mFilter ) );
	}
#endif	// #ifdef LSN_SSE4_1_OR_NEON

	/**
	 * Converts a single scanline of YIQ values in m_vY/m_vI/m_vQ (or m_vY/m_vICombed/m_vQCombed) to BGRA values in the same scanline of m_vRgbBuffer.
	 * 
	 * \tparam _bCombed If true, the chroma is read from m_vICombed/m_vQCombed.
	 * \param _sScanline The scanline to convert.
	 * \param _pui8Dst Pointers to the start of the destination buffer.
	 * \param _sPitch The pitch of the rows in the scanline buffer.
	 **/
	template <bool _bStoreToInt, bool _bPhosphorDecay, bool _bCombed>
	void CLSpiroPalFilterBase::ConvertYiqToBgra( size_t _sScanline, uint8_t * _pui8Dst, size_t _sPitch ) {
		uint8_t * pui8Bgra = _pui8Dst + _sPitch * _sScanline;
		float * pfBlendBuffer = m_vBlendBuffer.data() + m_ui16ScaledWidth * 3 * _sScanline;
		// Prefetch.
		//LSN_PREFETCH_LINE( pui8Bgra + m_ui16ScaledWidth * 2 );
		LSN_PREFETCH_LINE( pfBlendBuffer + ((m_ui16ScaledWidth * 3) >> 1) );
		
		size_t sYiqStride = m_ui16ScaledWidth * _sScanline;
		float * pfY = reinterpret_cast<float *>(m_vY.data());
		float * pfI = _bCombed ? m_vICombed.data() : reinterpret_cast<float *>(m_vI.data());
		float * pfQ = _bCombed ? m_vQCombed.data() : reinterpret_cast<float *>(m_vQ.data());
		pfY += sYiqStride;
		pfI += sYiqStride;
		pfQ += sYiqStride;

		
#ifdef __AVX512F__
		if ( CUtilities::IsAvx512BWSupported() ) {
			__m512 m0 = _mm512_set1_ps( 0.0f );
			__m512 m299 = _mm512_set1_ps( (uint32_t( LSN_SRGB_RES ) - 1.0f) );
			__m512 mPhosInitDecay;
			__m512 mPhosphorDecayR;
			__m512 mPhosphorDecayG;
			__m512 mPhosphorDecayB;
			if constexpr ( _bPhosphorDecay ) {
				mPhosInitDecay = _mm512_set1_ps( m_fInitPhosphorDecay );
				mPhosphorDecayR = _mm512_set1_ps( m_fPhosphorDecayRateRed );
				mPhosphorDecayG = _mm512_set1_ps( m_fPhosphorDecayRateGreen );
				mPhosphorDecayB = _mm512_set1_ps( m_fPhosphorDecayRateBlue );
			}
			const __m512 mDemodRU = _mm512_set1_ps( m_fDemodMatrix[0] );
			const __m512 mDemodRV = _mm512_set1_ps( m_fDemodMatrix[1] );
			const __m512 mDemodGU = _mm512_set1_ps( m_fDemodMatrix[2] );
			const __m512 mDemodGV = _mm512_set1_ps( m_fDemodMatrix[3] );
			const __m512 mDemodBU = _mm512_set1_ps( m_fDemodMatrix[4] );
			const __m512 mDemodBV = _mm512_set1_ps( m_fDemodMatrix[5] );
			constexpr auto sRegSize = sizeof( __m512 ) / sizeof( float );
			for ( uint16_t I = 0; I < m_ui16ScaledWidth; I += sRegSize ) {
				// YIQ-to-YUV is just a matter of hue rotation, so it is handled in GenPhaseTables().
				__m512 mY = _mm512_load_ps( pfY );
				__m512 mU = _mm512_load_ps( pfQ );
				__m512 mV = _mm512_load_ps( pfI );
				__m512 mOldR = _mm512_load_ps( pfBlendBuffer );
				__m512 mOldG = _mm512_load_ps( pfBlendBuffer + sRegSize );
				__m512 mOldB = _mm512_load_ps( pfBlendBuffer + (sRegSize * 2) );

				// Convert YUV to RGB.
				// R = Y + (m_fDemodMatrix[0] * U) + (m_fDemodMatrix[1] * V) (standard:  R = Y + 1.139883025203 * V)
				// G = Y + (m_fDemodMatrix[2] * U) + (m_fDemodMatrix[3] * V) (standard:  G = Y - 0.394642233974 * U - 0.580621847591 * V)
				// B = Y + (m_fDemodMatrix[4] * U) + (m_fDemodMatrix[5] * V) (standard:  B = Y + 2.032061872219 * U)
				__m512 mR = _mm512_add_ps( mY, _mm512_add_ps( _mm512_mul_ps( mU, mDemodRU ), _mm512_mul_ps( mV, mDemodRV ) ) );
				__m512 mG = _mm512_add_ps( mY, _mm512_add_ps( _mm512_mul_ps( mU, mDemodGU ), _mm512_mul_ps( mV, mDemodGV ) ) );
				__m512 mB = _mm512_add_ps( mY, _mm512_add_ps( _mm512_mul_ps( mU, mDemodBU ), _mm512_mul_ps( mV, mDemodBV ) ) );

				if constexpr ( _bPhosphorDecay ) {
					mOldR = _mm512_mul_ps( mPhosphorDecayR, mOldR );
					__m512 mScaledR = _mm512_mul_ps( mPhosInitDecay, mR );
					mR = _mm512_max_ps( mOldR, mR );
					_mm512_store_ps( pfBlendBuffer, _mm512_max_ps( mScaledR, mOldR ) );
					pfBlendBuffer += sRegSize;

					mOldG = _mm512_mul_ps( mPhosphorDecayG, mOldG );
					__m512 mScaledG = _mm512_mul_ps( mPhosInitDecay, mG );
					mG = _mm512_max_ps( mOldG, mG );
					_mm512_store_ps( pfBlendBuffer, _mm512_max_ps( mScaledG, mOldG ) );
					pfBlendBuffer += sRegSize;

					mOldB = _mm512_mul_ps( mPhosphorDecayB, mOldB );
					__m512 mScaledB = _mm512_mul_ps( mPhosInitDecay, mB );
					mB = _mm512_max_ps( mOldB, mB );
					_mm512_store_ps( pfBlendBuffer, _mm512_max_ps( mScaledB, mOldB ) );
					pfBlendBuffer += sRegSize;
				}

				if constexpr ( _bStoreToInt ) {
					// Scale and clamp. clamp( RGB * LSN_SRGB_RES - 1, 0, LSN_SRGB_RES - 1 ).
					mR = _mm512_min_ps( _mm512_max_ps( _mm512_mul_ps( mR, m299 ), m0 ), m299 );
					mG = _mm512_min_ps( _mm512_max_ps( _mm512_mul_ps( mG, m299 ), m0 ), m299 );
					mB = _mm512_min_ps( _mm512_max_ps( _mm512_mul_ps( mB, m299 ), m0 ), m299 );

					// Convert to integers.
					__m512i mRi = _mm512_cvtps_epi32( mR );
					__m512i mGi = _mm512_cvtps_epi32( mG );
					__m512i mBi = _mm512_cvtps_epi32( mB );

					// Gamma.
					mRi = _mm512_i32gather_epi32( mRi, m_ui32Gamma, 4 );
					mGi = _mm512_i32gather_epi32( mGi, m_ui32GammaG, 4 );
					mBi = _mm512_i32gather_epi32( mBi, m_ui32Gamma, 4 );

					// Combine sRGB channels into packed format.
					__m512i mSrgb = _mm512_or_si512(
						_mm512_or_si512( mBi, _mm512_slli_epi32( mGi, 8 ) ),
						_mm512_slli_epi32( mRi, 16 )
					);

					_mm512_storeu_si512( pui8Bgra, mSrgb );
					pui8Bgra += 512 / 8;
				}
				else {
					static const __m512i vIndices = _mm512_set_epi32(
						60, 56, 52, 48, 44, 40, 36, 32,
						28, 24, 20, 16, 12, 8,  4,  0
					);

					_mm512_i32scatter_ps( pui8Bgra, vIndices, mR, 4 );
					_mm512_i32scatter_ps( pui8Bgra + (1 * sizeof( float )), vIndices, mG, 4 );
					_mm512_i32scatter_ps( pui8Bgra + (2 * sizeof( float )), vIndices, mB, 4 );

					_mm512_i32scatter_ps( pui8Bgra + (3 * sizeof( float )), vIndices, _mm512_set1_ps( 1.0f ), 4 );
					pui8Bgra += (64 * sizeof( float ));
				}


				pfY += sRegSize;
				pfI += sRegSize;
				pfQ += sRegSize;

			}
		}
		else
#endif	// #ifdef __AVX512F__
#ifdef __AVX2__
		if ( CUtilities::IsAvx2Supported() ) {
			__m256 m0 = _mm256_set1_ps( 0.0f );
			__m256 m299 = _mm256_set1_ps( (uint32_t( LSN_SRGB_RES ) - 1.0f) );
			__m256 mPhosInitDecay;
			__m256 mPhosphorDecayR;
			__m256 mPhosphorDecayG;
			__m256 mPhosphorDecayB;
			if constexpr ( _bPhosphorDecay ) {
				mPhosInitDecay = _mm256_set1_ps( m_fInitPhosphorDecay );
				mPhosphorDecayR = _mm256_set1_ps( m_fPhosphorDecayRateRed );
				mPhosphorDecayG = _mm256_set1_ps( m_fPhosphorDecayRateGreen );
				mPhosphorDecayB = _mm256_set1_ps( m_fPhosphorDecayRateBlue );
			}
			const __m256 mDemodRU = _mm256_set1_ps( m_fDemodMatrix[0] );
			const __m256 mDemodRV = _mm256_set1_ps( m_fDemodMatrix[1] );
			const __m256 mDemodGU = _mm256_set1_ps( m_fDemodMatrix[2] );
			const __m256 mDemodGV = _mm256_set1_ps( m_fDemodMatrix[3] );
			const __m256 mDemodBU = _mm256_set1_ps( m_fDemodMatrix[4] );
			const __m256 mDemodBV = _mm256_set1_ps( m_fDemodMatrix[5] );
			constexpr auto sRegSize = sizeof( __m256 ) / sizeof( float );
			for ( uint16_t I = 0; I < m_ui16ScaledWidth; I += sRegSize ) {
				// YIQ-to-YUV is just a matter of hue rotation, so it is handled in GenPhaseTables().
				__m256 mY = _mm256_load_ps( pfY );
				__m256 mU = _mm256_load_ps( pfQ );
				__m256 mV = _mm256_load_ps( pfI );
				__m256 mOldR = _mm256_load_ps( pfBlendBuffer );
				__m256 mOldG = _mm256_load_ps( pfBlendBuffer + sRegSize );
				__m256 mOldB = _mm256_load_ps( pfBlendBuffer + (sRegSize * 2) );

				// Convert YUV to RGB.
				// R = Y + (m_fDemodMatrix[0] * U) + (m_fDemodMatrix[1] * V) (standard:  R = Y + 1.139883025203 * V)
				// G = Y + (m_fDemodMatrix[2] * U) + (m_fDemodMatrix[3] * V) (standard:  G = Y - 0.394642233974 * U - 0.580621847591 * V)
				// B = Y + (m_fDemodMatrix[4] * U) + (m_fDemodMatrix[5] * V) (standard:  B = Y + 2.032061872219 * U)
				__m256 mR = _mm256_add_ps( mY, _mm256_add_ps( _mm256_mul_ps( mU, mDemodRU ), _mm256_mul_ps( mV, mDemodRV ) ) );
				__m256 mG = _mm256_add_ps( mY, _mm256_add_ps( _mm256_mul_ps( mU, mDemodGU ), _mm256_mul_ps( mV, mDemodGV ) ) );
				__m256 mB = _mm256_add_ps( mY, _mm256_add_ps( _mm256_mul_ps( mU, mDemodBU ), _mm256_mul_ps( mV, mDemodBV ) ) );

				if constexpr ( _bPhosphorDecay ) {
					mOldR = _mm256_mul_ps( mPhosphorDecayR, mOldR );
					__m256 mScaledR = _mm256_mul_ps( mPhosInitDecay, mR );
					mR = _mm256_max_ps( mOldR, mR );
					_mm256_store_ps( pfBlendBuffer, _mm256_max_ps( mScaledR, mOldR ) );
					pfBlendBuffer += sRegSize;

					mOldG = _mm256_mul_ps( mPhosphorDecayG, mOldG );
					__m256 mScaledG = _mm256_mul_ps( mPhosInitDecay, mG );
					mG = _mm256_max_ps( mOldG, mG );
					_mm256_store_ps( pfBlendBuffer, _mm256_max_ps( mScaledG, mOldG ) );
					pfBlendBuffer += sRegSize;

					mOldB = _mm256_mul_ps( mPhosphorDecayB, mOldB );
					__m256 mScaledB = _mm256_mul_ps( mPhosInitDecay, mB );
					mB = _mm256_max_ps( mOldB, mB );
					_mm256_store_ps( pfBlendBuffer, _mm256_max_ps( mScaledB, mOldB ) );
					pfBlendBuffer += sRegSize;
				}

				if constexpr ( _bStoreToInt ) {
					// Scale and clamp. clamp( RGB * LSN_SRGB_RES - 1, 0, LSN_SRGB_RES - 1 ).
					mR = _mm256_min_ps( _mm256_max_ps( _mm256_mul_ps( mR, m299 ), m0 ), m299 );
					mG = _mm256_min_ps( _mm256_max_ps( _mm256_mul_ps( mG, m299 ), m0 ), m299 );
					mB = _mm256_min_ps( _mm256_max_ps( _mm256_mul_ps( mB, m299 ), m0 ), m299 );

					// Convert to integers.
					__m256i mRi = _mm256_cvtps_epi32( mR );
					__m256i mGi = _mm256_cvtps_epi32( mG );
					__m256i mBi = _mm256_cvtps_epi32( mB );

					// Gamma.
					mRi = _mm256_i32gather_epi32( reinterpret_cast<const int *>(m_ui32Gamma), mRi, 4 );
					mGi = _mm256_i32gather_epi32( reinterpret_cast<const int *>(m_ui32GammaG), mGi, 4 );
					mBi = _mm256_i32gather_epi32( reinterpret_cast<const int *>(m_ui32Gamma), mBi, 4 );

					// Combine sRGB channels into packed format.
					__m256i mSrgb = _mm256_or_si256(
						_mm256_or_si256( mBi, _mm256_slli_epi32( mGi, 8 ) ),
						_mm256_slli_epi32( mRi, 16 )
					);

					_mm256_storeu_si256( reinterpret_cast<__m256i *>(pui8Bgra), mSrgb );
					pui8Bgra += 256 / 8;
				}
				else {
					__m256 mA = _mm256_set1_ps( 1.0f );

					__m256 mT0 = _mm256_unpacklo_ps( mR, mG );
					__m256 mT1 = _mm256_unpackhi_ps( mR, mG );
					__m256 mT2 = _mm256_unpacklo_ps( mB, mA );
					__m256 mT3 = _mm256_unpackhi_ps( mB, mA );

					__m256 mRow0 = _mm256_shuffle_ps( mT0, mT2, _MM_SHUFFLE( 1, 0, 1, 0 ) );
					__m256 mRow1 = _mm256_shuffle_ps( mT0, mT2, _MM_SHUFFLE( 3, 2, 3, 2 ) );
					__m256 mRow2 = _mm256_shuffle_ps( mT1, mT3, _MM_SHUFFLE( 1, 0, 1, 0 ) );
					__m256 mRow3 = _mm256_shuffle_ps( mT1, mT3, _MM_SHUFFLE( 3, 2, 3, 2 ) );

					float * pfDest = reinterpret_cast<float *>(pui8Bgra);

					_mm256_storeu_ps( pfDest + 0, _mm256_permute2f128_ps( mRow0, mRow1, 0x20 ) );
					_mm256_storeu_ps( pfDest + 8, _mm256_permute2f128_ps( mRow2, mRow3, 0x20 ) );
					_mm256_storeu_ps( pfDest + 16, _mm256_permute2f128_ps( mRow0, mRow1, 0x31 ) );
					_mm256_storeu_ps( pfDest + 24, _mm256_permute2f128_ps( mRow2, mRow3, 0x31 ) );

					pui8Bgra += (32 * sizeof( float ));
				}


				pfY += sRegSize;
				pfI += sRegSize;
				pfQ += sRegSize;

			}
		}
		else
#endif	// #ifdef __AVX__
#ifdef LSN_SSE4_1_OR_NEON
		if LSN_LIKELY( CUtilities::IsSse4OrNeonSupported() ) {
			__m128 m0 = _mm_set1_ps( 0.0f );
			__m128 m299 = _mm_set1_ps( (uint32_t( LSN_SRGB_RES ) - 1.0f) );
			__m128 mPhosInitDecay;
			__m128 mPhosphorDecayR;
			__m128 mPhosphorDecayG;
			__m128 mPhosphorDecayB;
			if constexpr ( _bPhosphorDecay ) {
				mPhosInitDecay = _mm_set1_ps( m_fInitPhosphorDecay );
				mPhosphorDecayR = _mm_set1_ps( m_fPhosphorDecayRateRed );
				mPhosphorDecayG = _mm_set1_ps( m_fPhosphorDecayRateGreen );
				mPhosphorDecayB = _mm_set1_ps( m_fPhosphorDecayRateBlue );
			}
			const __m128 mDemodRU = _mm_set1_ps( m_fDemodMatrix[0] );
			const __m128 mDemodRV = _mm_set1_ps( m_fDemodMatrix[1] );
			const __m128 mDemodGU = _mm_set1_ps( m_fDemodMatrix[2] );
			const __m128 mDemodGV = _mm_set1_ps( m_fDemodMatrix[3] );
			const __m128 mDemodBU = _mm_set1_ps( m_fDemodMatrix[4] );
			const __m128 mDemodBV = _mm_set1_ps( m_fDemodMatrix[5] );
			constexpr auto sRegSize = sizeof( __m128 ) / sizeof( float );
			for ( uint16_t I = 0; I < m_ui16ScaledWidth; I += sRegSize ) {
				// YIQ-to-YUV is just a matter of hue rotation, so it is handled in GenPhaseTables().
				__m128 mY = _mm_load_ps( pfY );
				__m128 mU = _mm_load_ps( pfQ );
				__m128 mV = _mm_load_ps( pfI );
				__m128 mOldR = _mm_load_ps( pfBlendBuffer );
				__m128 mOldG = _mm_load_ps( pfBlendBuffer + sRegSize );
				__m128 mOldB = _mm_load_ps( pfBlendBuffer + (sRegSize * 2) );

				// Convert YUV to RGB.
				// R = Y + (m_fDemodMatrix[0] * U) + (m_fDemodMatrix[1] * V) (standard:  R = Y + 1.139883025203 * V)
				// G = Y + (m_fDemodMatrix[2] * U) + (m_fDemodMatrix[3] * V) (standard:  G = Y - 0.394642233974 * U - 0.580621847591 * V)
				// B = Y + (m_fDemodMatrix[4] * U) + (m_fDemodMatrix[5] * V) (standard:  B = Y + 2.032061872219 * U)
				__m128 mR = _mm_add_ps( mY, _mm_add_ps( _mm_mul_ps( mU, mDemodRU ), _mm_mul_ps( mV, mDemodRV ) ) );
				__m128 mG = _mm_add_ps( mY, _mm_add_ps( _mm_mul_ps( mU, mDemodGU ), _mm_mul_ps( mV, mDemodGV ) ) );
				__m128 mB = _mm_add_ps( mY, _mm_add_ps( _mm_mul_ps( mU, mDemodBU ), _mm_mul_ps( mV, mDemodBV ) ) );

				if constexpr ( _bPhosphorDecay ) {
					mOldR = _mm_mul_ps( mPhosphorDecayR, mOldR );
					__m128 mScaledR = _mm_mul_ps( mPhosInitDecay, mR );
					mR = _mm_max_ps( mOldR, mR );
					_mm_store_ps( pfBlendBuffer, _mm_max_ps( mScaledR, mOldR ) );
					pfBlendBuffer += sRegSize;

					mOldG = _mm_mul_ps( mPhosphorDecayG, mOldG );
					__m128 mScaledG = _mm_mul_ps( mPhosInitDecay, mG );
					mG = _mm_max_ps( mOldG, mG );
					_mm_store_ps( pfBlendBuffer, _mm_max_ps( mScaledG, mOldG ) );
					pfBlendBuffer += sRegSize;

					mOldB = _mm_mul_ps( mPhosphorDecayB, mOldB );
					__m128 mScaledB = _mm_mul_ps( mPhosInitDecay, mB );
					mB = _mm_max_ps( mOldB, mB );
					_mm_store_ps( pfBlendBuffer, _mm_max_ps( mScaledB, mOldB ) );
					pfBlendBuffer += sRegSize;
				}

				if constexpr ( _bStoreToInt ) {
					// Scale and clamp. clamp( RGB * LSN_SRGB_RES - 1, 0, LSN_SRGB_RES - 1 ).
					mR = _mm_min_ps( _mm_max_ps( _mm_mul_ps( mR, m299 ), m0 ), m299 );
					mG = _mm_min_ps( _mm_max_ps( _mm_mul_ps( mG, m299 ), m0 ), m299 );
					mB = _mm_min_ps( _mm_max_ps( _mm_mul_ps( mB, m299 ), m0 ), m299 );

					// Convert to integers.
					__m128i mRi = _mm_cvtps_epi32( mR );
					__m128i mGi = _mm_cvtps_epi32( mG );
					__m128i mBi = _mm_cvtps_epi32( mB );

					// Pack 32-bit integers to 16-bit.  BGRA order for Windows.
					__m128i mBgi = _mm_packus_epi32( mBi, mGi );
					__m128i mRai = _mm_packus_epi32( mRi, mGi );

					LSN_ALIGN( 32 )
					uint16_t ui16Tmp0[8];
					LSN_ALIGN( 32 )
					uint16_t ui16Tmp1[8];
					_mm_store_si128( reinterpret_cast<__m128i *>(ui16Tmp0), mBgi );
					_mm_store_si128( reinterpret_cast<__m128i *>(ui16Tmp1), mRai );
					(*pui8Bgra++) = m_ui8Gamma[ui16Tmp0[0]];		// B0;
					(*pui8Bgra++) = m_ui8GammaG[ui16Tmp0[0+4]];		// G0;
					(*pui8Bgra++) = m_ui8Gamma[ui16Tmp1[0]];		// R0;
					(*pui8Bgra++) = 255;							// A0;

					(*pui8Bgra++) = m_ui8Gamma[ui16Tmp0[1]];		// B1;
					(*pui8Bgra++) = m_ui8GammaG[ui16Tmp0[1+4]];		// G1;
					(*pui8Bgra++) = m_ui8Gamma[ui16Tmp1[1]];		// R1;
					(*pui8Bgra++) = 255;							// A1;

					(*pui8Bgra++) = m_ui8Gamma[ui16Tmp0[2]];		// B2;
					(*pui8Bgra++) = m_ui8GammaG[ui16Tmp0[2+4]];		// G2;
					(*pui8Bgra++) = m_ui8Gamma[ui16Tmp1[2]];		// R2;
					(*pui8Bgra++) = 255;							// A2;

					(*pui8Bgra++) = m_ui8Gamma[ui16Tmp0[3]];		// B3;
					(*pui8Bgra++) = m_ui8GammaG[ui16Tmp0[3+4]];		// G3;
					(*pui8Bgra++) = m_ui8Gamma[ui16Tmp1[3]];		// R3;
					(*pui8Bgra++) = 255;							// A3;
				}
				else {
					__m128 mA = _mm_set1_ps( 1.0f );

					__m128 mT0 = _mm_unpacklo_ps( mR, mG );
					__m128 mT1 = _mm_unpackhi_ps( mR, mG );
					__m128 mT2 = _mm_unpacklo_ps( mB, mA );
					__m128 mT3 = _mm_unpackhi_ps( mB, mA );

					__m128 mP0 = _mm_shuffle_ps( mT0, mT2, _MM_SHUFFLE( 1, 0, 1, 0 ) );
					__m128 mP1 = _mm_shuffle_ps( mT0, mT2, _MM_SHUFFLE( 3, 2, 3, 2 ) );
					__m128 mP2 = _mm_shuffle_ps( mT1, mT3, _MM_SHUFFLE( 1, 0, 1, 0 ) );
					__m128 mP3 = _mm_shuffle_ps( mT1, mT3, _MM_SHUFFLE( 3, 2, 3, 2 ) );

					float * pfDest = reinterpret_cast<float *>(pui8Bgra);

					_mm_storeu_ps( pfDest + 0, mP0 );
					_mm_storeu_ps( pfDest + 4, mP1 );
					_mm_storeu_ps( pfDest + 8, mP2 );
					_mm_storeu_ps( pfDest + 12, mP3 );

					pui8Bgra += (16 * sizeof( float ));
				}

				pfY += sRegSize;
				pfI += sRegSize;
				pfQ += sRegSize;
			}
		}
		else
#endif	// #ifdef LSN_SSE4_1_OR_NEON
		{
			for ( uint16_t I = 0; I < m_ui16ScaledWidth; ++I ) {
				// Convert YUV to RGB.
				// R = Y + (m_fDemodMatrix[0] * U) + (m_fDemodMatrix[1] * V) (standard:  R = Y + 1.139883025203 * V)
				// G = Y + (m_fDemodMatrix[2] * U) + (m_fDemodMatrix[3] * V) (standard:  G = Y - 0.394642233974 * U - 0.580621847591 * V)
				// B = Y + (m_fDemodMatrix[4] * U) + (m_fDemodMatrix[5] * V) (standard:  B = Y + 2.032061872219 * U)
				float fR = (*pfY) + (m_fDemodMatrix[0] * (*pfQ)) + (m_fDemodMatrix[1] * (*pfI));
				float fG = (*pfY) + (m_fDemodMatrix[2] * (*pfQ)) + (m_fDemodMatrix[3] * (*pfI));
				float fB = (*pfY) + (m_fDemodMatrix[4] * (*pfQ)) + (m_fDemodMatrix[5] * (*pfI));

				// Scale and clamp. clamp( RGB * LSN_SRGB_RES - 1, 0, LSN_SRGB_RES - 1 ).
				fR = std::clamp( fR * (uint32_t( LSN_SRGB_RES ) - 1.0f), 0.0f, (uint32_t( LSN_SRGB_RES ) - 1.0f) );
				fG = std::clamp( fG * (uint32_t( LSN_SRGB_RES ) - 1.0f), 0.0f, (uint32_t( LSN_SRGB_RES ) - 1.0f) );
				fB = std::clamp( fB * (uint32_t( LSN_SRGB_RES ) - 1.0f), 0.0f, (uint32_t( LSN_SRGB_RES ) - 1.0f) );

				if constexpr ( _bPhosphorDecay ) {
					fR += m_fPhosphorDecayRateGreen * (*pfBlendBuffer);
					(*pfBlendBuffer++) = fR;
					fG += m_fPhosphorDecayRateGreen * (*pfBlendBuffer);
					(*pfBlendBuffer++) = fG;
					fB += m_fPhosphorDecayRateGreen * (*pfBlendBuffer);
					(*pfBlendBuffer++) = fB;
				}

				if constexpr ( _bStoreToInt ) {
					// Convert to integers.
					uint16_t ui16Ri = static_cast<uint16_t>(std::round( fR ));
					uint16_t ui16Gi = static_cast<uint16_t>(std::round( fG ));
					uint16_t ui16Bi = static_cast<uint16_t>(std::round( fB ));

					(*pui8Bgra++) = m_ui8Gamma[ui16Bi];			// B0;
					(*pui8Bgra++) = m_ui8GammaG[ui16Gi];		// G0;
					(*pui8Bgra++) = m_ui8Gamma[ui16Ri];			// R0;
					(*pui8Bgra++) = 255;						// A0;
				}
				else {
					reinterpret_cast<float *>(pui8Bgra)[0] = fR;
					reinterpret_cast<float *>(pui8Bgra)[1] = fG;
					reinterpret_cast<float *>(pui8Bgra)[2] = fB;
					reinterpret_cast<float *>(pui8Bgra)[3] = 1.0f;

					pui8Bgra += (4 * sizeof( float ));
				}
				++pfY;
				++pfI;
				++pfQ;
			}
		}
	}

	/**
	 * Renders a range of scanlines for the software filter, with or without phosphor decay (see SetSoftwarePhosphorDecay()).
	 * 
	 * \param _pui8Pixels The input array of 9-bit PPU outputs.
	 * \param _ui16Start Index of the first scanline to render.
	 * \param _ui16End Index of the end scanline.
	 * \param _ui64RenderStartCycle The PPU cycle at the start of the frame being rendered.
	 * \param _pui8Dst Pointers to the start of the destination buffer.
	 * \param _sPitch The pitch of the rows in the scanline buffer.
	 **/
	inline void CLSpiroPalFilterBase::RenderScanlineRangeSoftware( const uint8_t * _pui8Pixels, uint16_t _ui16Start, uint16_t _ui16End, uint64_t _ui64RenderStartCycle, uint8_t * _pui8Dst, size_t _sPitch ) {
		if ( m_bSoftwarePhosphorDecay ) { RenderScanlineRange<true, true>( _pui8Pixels, _ui16Start, _ui16End, _ui64RenderStartCycle, _pui8Dst, _sPitch ); }
		else { RenderScanlineRange<true, false>( _pui8Pixels, _ui16Start, _ui16End, _ui64RenderStartCycle, _pui8Dst, _sPitch ); }
	}

	/**
	 * Renders one phase of a range of scanlines for the software filter, with or without phosphor decay (see SetSoftwarePhosphorDecay()).
	 * 
	 * \param _rpPhase The phase to render.
	 * \param _pui8Pixels The input array of 9-bit PPU outputs.
	 * \param _ui16Start Index of the first scanline to render.
	 * \param _ui16End Index of the end scanline.
	 * \param _ui64RenderStartCycle The PPU cycle at the start of the frame being rendered.
	 * \param _pui8Dst Pointers to the start of the destination buffer.
	 * \param _sPitch The pitch of the rows in the scanline buffer.
	 **/
	inline void CLSpiroPalFilterBase::RenderScanlinePhaseSoftware( LSN_RENDER_PHASE _rpPhase, const uint8_t * _pui8Pixels, uint16_t _ui16Start, uint16_t _ui16End, uint64_t _ui64RenderStartCycle, uint8_t * _pui8Dst, size_t _sPitch ) {
		if ( m_bSoftwarePhosphorDecay ) { RenderScanlinePhase<true, true>( _rpPhase, _pui8Pixels, _ui16Start, _ui16End, _ui64RenderStartCycle, _pui8Dst, _sPitch ); }
		else { RenderScanlinePhase<true, false>( _rpPhase, _pui8Pixels, _ui16Start, _ui16End, _ui64RenderStartCycle, _pui8Dst, _sPitch ); }
	}

}	// namespace lsn

#pragma warning( pop )
