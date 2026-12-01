/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The 4-lane decoder of L. Spiro's NTSC and PAL filters (signals to Y/I/Q), for NEON (arm64).  The chroma is demodulated
 *	once per signal instead of once per filter tap, and each dot product keeps 4 independent sums so the FMA units stay busy.
 */


#pragma once

#include "../Utilities/LSNSse4Neon.h"
#include "../Utilities/LSNUtilities.h"

#include <vector>

// arm64 always uses this decoder.  Define LSN_FAST_CONVOLVE to use it on SSE 4.1 too.
#if defined( LSN_SSE4_NEON ) || (defined( LSN_FAST_CONVOLVE ) && defined( __SSE4_1__ ))
#define LSN_LSPIRO_CONVOLVE4

namespace lsn {

	/**
	 * Class CLSpiroConvolve4
	 * \brief The 4-lane decoder of L. Spiro's NTSC and PAL filters.
	 *
	 * Description: The 4-lane decoder of L. Spiro's NTSC and PAL filters (signals to Y/I/Q), for NEON (arm64).  The chroma is demodulated
	 *	once per signal instead of once per filter tap, and each dot product keeps 4 independent sums so the FMA units stay busy.
	 */
	class CLSpiroConvolve4 {
	public :
		// == Types.
		/** The decoding parameters of a scanline. */
		struct LSN_PARMS {
			const float *									pfLuma;								/**< The signals from which Y is filtered (index 0 is the first signal of the scanline). */
			const float *									pfChroma;							/**< The signals from which I and Q are demodulated (index 0 is the first signal of the scanline). */
			const float *									pfFilterY;							/**< The Y kernel. */
			const float *									pfFilter;							/**< The chroma kernel. */
			const float *									pfCos;								/**< The 12-entry cosine table. */
			const float *									pfSin;								/**< The 12-entry sine table. */
			uint32_t										ui32KernelY;						/**< The Y kernel size. */
			uint32_t										ui32Kernel;							/**< The chroma kernel size. */
			int32_t											i32CosOffset;						/**< Signal J uses cosine (i32CosOffset + J) % 12. */
			int32_t											i32SinOffset;						/**< Signal J uses sine (i32SinOffset + J) % 12. */
			int32_t											i32PixelToSignal;					/**< Signals per input pixel. */
			uint16_t										ui16Width;							/**< The number of output pixels. */
			uint16_t										ui16WidthScale;						/**< Output pixels per input pixel. */
			float											fContrast;							/**< Y' = Y * Contrast + Brightness. */
			float											fBrightness;						/**< Y' = Y * Contrast + Brightness. */
		};


		// == Functions.
		/**
		 * Decodes a scanline (the same windows and results as the per-pixel decoders, up to floating-point rounding).
		 *
		 * \param _pfDstY Receives the Y values.
		 * \param _pfDstI Receives the I values.
		 * \param _pfDstQ Receives the Q values.
		 * \param _pParms The parameters.
		 */
		static void											Decode( float * _pfDstY, float * _pfDstI, float * _pfDstQ, const LSN_PARMS &_pParms ) {
			const int32_t i32HalfLeft = int32_t( _pParms.ui32Kernel / 2 ), i32HalfRight = int32_t( (_pParms.ui32Kernel + 1) / 2 );
			const int32_t i32HalfLeftY = int32_t( _pParms.ui32KernelY / 2 );
			const int32_t i32CenterDen = 2 * int32_t( _pParms.ui16WidthScale );
			const bool bOdd = (_pParms.ui32Kernel & 1) != 0, bOddY = (_pParms.ui32KernelY & 1) != 0;
			if LSN_UNLIKELY( !_pParms.ui16Width ) { return; }

			int32_t i32First, i32Last, i32Dummy;
			Centers( 0, _pParms.i32PixelToSignal, _pParms.ui16WidthScale, i32CenterDen, bOdd, bOddY, i32First, i32Dummy );
			Centers( _pParms.ui16Width - 1, _pParms.i32PixelToSignal, _pParms.ui16WidthScale, i32CenterDen, bOdd, bOddY, i32Last, i32Dummy );
			i32First -= i32HalfLeft;
			i32Last += i32HalfRight;
			const uint32_t ui32KernelY4 = (_pParms.ui32KernelY + 3) & ~3U, ui32Kernel4 = (_pParms.ui32Kernel + 3) & ~3U;
			const size_t sLen = size_t( i32Last - i32First ) + 4;
			thread_local std::vector<float> vDemod, vKernels;
			if ( vDemod.size() < sLen * 2 ) { vDemod.resize( sLen * 2 ); }
			if ( vKernels.size() < size_t( ui32KernelY4 + ui32Kernel4 ) ) { vKernels.resize( ui32KernelY4 + ui32Kernel4 ); }
			float * pfI = vDemod.data();
			float * pfQ = pfI + sLen;
			float * pfKernelY = vKernels.data();
			float * pfKernel = pfKernelY + ui32KernelY4;
			for ( uint32_t J = 0; J < ui32KernelY4; ++J ) { pfKernelY[J] = J < _pParms.ui32KernelY ? _pParms.pfFilterY[J] : 0.0f; }
			for ( uint32_t J = 0; J < ui32Kernel4; ++J ) { pfKernel[J] = J < _pParms.ui32Kernel ? _pParms.pfFilter[J] : 0.0f; }
			for ( size_t J = sLen - 4; J < sLen; ++J ) { pfI[J] = pfQ[J] = 0.0f; }
			for ( int32_t J = i32First; J < i32Last; ++J ) {
				const float fSig = _pParms.pfChroma[J];
				pfI[J-i32First] = fSig * _pParms.pfCos[(_pParms.i32CosOffset+J)%12];
				pfQ[J-i32First] = fSig * _pParms.pfSin[(_pParms.i32SinOffset+J)%12];
			}

			for ( uint16_t I = 0; I < _pParms.ui16Width; ++I ) {
				int32_t i32Center, i32CenterY;
				Centers( I, _pParms.i32PixelToSignal, _pParms.ui16WidthScale, i32CenterDen, bOdd, bOddY, i32Center, i32CenterY );
				const size_t sOff = size_t( i32Center - i32HalfLeft - i32First );
				_pfDstY[I] = Dot( _pParms.pfLuma + (i32CenterY - i32HalfLeftY), pfKernelY, ui32KernelY4 ) * _pParms.fContrast + _pParms.fBrightness;
				Dot2( pfI + sOff, pfQ + sOff, pfKernel, ui32Kernel4, _pfDstI[I], _pfDstQ[I] );
			}
		}


	protected :
		// == Functions.
		/**
		 * Gets the center signal of an output pixel (as the per-pixel decoders).
		 *
		 * \param _i32Pixel The output pixel.
		 * \param _i32PixelToSignal Signals per input pixel.
		 * \param _i32Scale Output pixels per input pixel.
		 * \param _i32CenterDen 2 * _i32Scale.
		 * \param _bOdd True if the chroma kernel is odd.
		 * \param _bOddY True if the Y kernel is odd.
		 * \param _i32Center Receives the chroma center.
		 * \param _i32CenterY Receives the Y center.
		 */
		static LSN_FORCEINLINE void							Centers( int32_t _i32Pixel, int32_t _i32PixelToSignal, int32_t _i32Scale, int32_t _i32CenterDen,
			bool _bOdd, bool _bOddY, int32_t &_i32Center, int32_t &_i32CenterY ) {
			const int32_t i32CenterNum = (2 * _i32Pixel + 1) * _i32PixelToSignal;
			const int32_t i32Even = int32_t( int16_t( (i32CenterNum + _i32Scale) / _i32CenterDen ) );
			const int32_t i32Odd = int32_t( int16_t( i32CenterNum / _i32CenterDen ) );
			_i32Center = _bOdd ? i32Odd : i32Even;
			_i32CenterY = _bOddY ? i32Odd : i32Even;
		}

		/**
		 * Multiplies and adds 4 lanes (fused on NEON and FMA hardware).
		 *
		 * \param _mA The left multiplicand.
		 * \param _mB The right multiplicand.
		 * \param _mC The addend.
		 * \return Returns _mA * _mB + _mC.
		 */
		static LSN_FORCEINLINE __m128						Fma( __m128 _mA, __m128 _mB, __m128 _mC ) {
#if defined( LSN_SSE4_NEON )
			return vfmaq_f32( _mC, _mA, _mB );
#elif defined( __FMA__ )
			return _mm_fmadd_ps( _mA, _mB, _mC );
#else
			return _mm_add_ps( _mm_mul_ps( _mA, _mB ), _mC );
#endif	// #if defined( LSN_SSE4_NEON )
		}

		/**
		 * Gets the dot product of 2 arrays.
		 *
		 * \param _pfA The first array.
		 * \param _pfB The second array.
		 * \param _ui32Len The number of values (a multiple of 4).
		 * \return Returns the dot product.
		 */
		static LSN_FORCEINLINE float						Dot( const float * _pfA, const float * _pfB, uint32_t _ui32Len ) {
			__m128 mSum0 = _mm_setzero_ps(), mSum1 = _mm_setzero_ps(), mSum2 = _mm_setzero_ps(), mSum3 = _mm_setzero_ps();
			uint32_t J = 0;
			for ( ; J + 16 <= _ui32Len; J += 16 ) {
				mSum0 = Fma( _mm_loadu_ps( _pfA + J ), _mm_loadu_ps( _pfB + J ), mSum0 );
				mSum1 = Fma( _mm_loadu_ps( _pfA + J + 4 ), _mm_loadu_ps( _pfB + J + 4 ), mSum1 );
				mSum2 = Fma( _mm_loadu_ps( _pfA + J + 8 ), _mm_loadu_ps( _pfB + J + 8 ), mSum2 );
				mSum3 = Fma( _mm_loadu_ps( _pfA + J + 12 ), _mm_loadu_ps( _pfB + J + 12 ), mSum3 );
			}
			for ( ; J + 4 <= _ui32Len; J += 4 ) {
				mSum0 = Fma( _mm_loadu_ps( _pfA + J ), _mm_loadu_ps( _pfB + J ), mSum0 );
			}
			return CUtilities::HorizontalSum( _mm_add_ps( _mm_add_ps( mSum0, mSum1 ), _mm_add_ps( mSum2, mSum3 ) ) );
		}

		/**
		 * Gets the dot products of 2 arrays with a shared third array.
		 *
		 * \param _pfA The first array.
		 * \param _pfB The second array.
		 * \param _pfK The shared array (the kernel).
		 * \param _ui32Len The number of values (a multiple of 4).
		 * \param _fA Receives _pfA . _pfK.
		 * \param _fB Receives _pfB . _pfK.
		 */
		static LSN_FORCEINLINE void							Dot2( const float * _pfA, const float * _pfB, const float * _pfK, uint32_t _ui32Len, float &_fA, float &_fB ) {
			__m128 mA0 = _mm_setzero_ps(), mA1 = _mm_setzero_ps(), mB0 = _mm_setzero_ps(), mB1 = _mm_setzero_ps();
			uint32_t J = 0;
			for ( ; J + 8 <= _ui32Len; J += 8 ) {
				const __m128 mK0 = _mm_loadu_ps( _pfK + J ), mK1 = _mm_loadu_ps( _pfK + J + 4 );
				mA0 = Fma( _mm_loadu_ps( _pfA + J ), mK0, mA0 );
				mB0 = Fma( _mm_loadu_ps( _pfB + J ), mK0, mB0 );
				mA1 = Fma( _mm_loadu_ps( _pfA + J + 4 ), mK1, mA1 );
				mB1 = Fma( _mm_loadu_ps( _pfB + J + 4 ), mK1, mB1 );
			}
			for ( ; J + 4 <= _ui32Len; J += 4 ) {
				const __m128 mK0 = _mm_loadu_ps( _pfK + J );
				mA0 = Fma( _mm_loadu_ps( _pfA + J ), mK0, mA0 );
				mB0 = Fma( _mm_loadu_ps( _pfB + J ), mK0, mB0 );
			}
			_fA = CUtilities::HorizontalSum( _mm_add_ps( mA0, mA1 ) );
			_fB = CUtilities::HorizontalSum( _mm_add_ps( mB0, mB1 ) );
		}
	};

}	// namespace lsn

#endif	// #if defined( LSN_SSE4_NEON ) || (defined( LSN_FAST_CONVOLVE ) && defined( __SSE4_1__ ))
