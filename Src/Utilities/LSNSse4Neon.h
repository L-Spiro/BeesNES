/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Maps the SSE 4.1 intrinsics used by the software filters to ARM NEON, so the SSE 4.1 paths also run on arm64
 *	(Apple Silicon, ARM Linux).  Defines LSN_SSE4_1_OR_NEON when either SSE 4.1 or the NEON mapping is available.
 */


#pragma once

#if defined( __SSE4_1__ )
#define LSN_SSE4_1_OR_NEON
#elif ( defined( __aarch64__ ) || defined( __arm64__ ) ) && !defined( _MSC_VER )
#define LSN_SSE4_1_OR_NEON
#define LSN_SSE4_NEON

#include <arm_neon.h>
#include <cstdint>

/** A 4-float vector (SSE __m128). */
typedef float32x4_t									__m128;
/** A 128-bit integer vector (SSE __m128i). */
typedef int32x4_t									__m128i;

#ifndef _MM_SHUFFLE
#define _MM_SHUFFLE( Z, Y, X, W )					(((Z) << 6) | ((Y) << 4) | ((X) << 2) | (W))
#endif	// #ifndef _MM_SHUFFLE

/**
 * Adds 4 floats.
 *
 * \param _mA The left operand.
 * \param _mB The right operand.
 * \return Returns _mA + _mB.
 */
static inline __m128								_mm_add_ps( __m128 _mA, __m128 _mB ) { return vaddq_f32( _mA, _mB ); }

/**
 * Subtracts 4 floats.
 *
 * \param _mA The left operand.
 * \param _mB The right operand.
 * \return Returns _mA - _mB.
 */
static inline __m128								_mm_sub_ps( __m128 _mA, __m128 _mB ) { return vsubq_f32( _mA, _mB ); }

/**
 * Multiplies 4 floats.
 *
 * \param _mA The left operand.
 * \param _mB The right operand.
 * \return Returns _mA * _mB.
 */
static inline __m128								_mm_mul_ps( __m128 _mA, __m128 _mB ) { return vmulq_f32( _mA, _mB ); }

/**
 * Gets the per-lane minimum of 4 floats.
 *
 * \param _mA The left operand.
 * \param _mB The right operand.
 * \return Returns min( _mA, _mB ).
 */
static inline __m128								_mm_min_ps( __m128 _mA, __m128 _mB ) { return vminq_f32( _mA, _mB ); }

/**
 * Gets the per-lane maximum of 4 floats.
 *
 * \param _mA The left operand.
 * \param _mB The right operand.
 * \return Returns max( _mA, _mB ).
 */
static inline __m128								_mm_max_ps( __m128 _mA, __m128 _mB ) { return vmaxq_f32( _mA, _mB ); }

/**
 * Loads 4 aligned floats.
 *
 * \param _pfSrc The source.
 * \return Returns the loaded vector.
 */
static inline __m128								_mm_load_ps( const float * _pfSrc ) { return vld1q_f32( _pfSrc ); }

/**
 * Loads 4 unaligned floats.
 *
 * \param _pfSrc The source.
 * \return Returns the loaded vector.
 */
static inline __m128								_mm_loadu_ps( const float * _pfSrc ) { return vld1q_f32( _pfSrc ); }

/**
 * Stores 4 aligned floats.
 *
 * \param _pfDst The destination.
 * \param _mVal The value to store.
 */
static inline void									_mm_store_ps( float * _pfDst, __m128 _mVal ) { vst1q_f32( _pfDst, _mVal ); }

/**
 * Stores 4 unaligned floats.
 *
 * \param _pfDst The destination.
 * \param _mVal The value to store.
 */
static inline void									_mm_storeu_ps( float * _pfDst, __m128 _mVal ) { vst1q_f32( _pfDst, _mVal ); }

/**
 * Sets all 4 lanes to a value.
 *
 * \param _fVal The value.
 * \return Returns the vector.
 */
static inline __m128								_mm_set1_ps( float _fVal ) { return vdupq_n_f32( _fVal ); }

/**
 * Gets a vector of zeros.
 *
 * \return Returns the vector.
 */
static inline __m128								_mm_setzero_ps() { return vdupq_n_f32( 0.0f ); }

/**
 * Interleaves the low halves: a0 b0 a1 b1.
 *
 * \param _mA The first vector.
 * \param _mB The second vector.
 * \return Returns the interleaved vector.
 */
static inline __m128								_mm_unpacklo_ps( __m128 _mA, __m128 _mB ) { return vzip1q_f32( _mA, _mB ); }

/**
 * Interleaves the high halves: a2 b2 a3 b3.
 *
 * \param _mA The first vector.
 * \param _mB The second vector.
 * \return Returns the interleaved vector.
 */
static inline __m128								_mm_unpackhi_ps( __m128 _mA, __m128 _mB ) { return vzip2q_f32( _mA, _mB ); }

/**
 * Converts 4 floats to int32 with round-to-nearest-even (the SSE default).
 *
 * \param _mVal The values to convert.
 * \return Returns the converted values.
 */
static inline __m128i								_mm_cvtps_epi32( __m128 _mVal ) { return vcvtnq_s32_f32( _mVal ); }

/**
 * Packs 8 int32 values to uint16 with unsigned saturation.
 *
 * \param _mA The low 4 values.
 * \param _mB The high 4 values.
 * \return Returns the packed values.
 */
static inline __m128i								_mm_packus_epi32( __m128i _mA, __m128i _mB ) {
	return vreinterpretq_s32_u16( vcombine_u16( vqmovun_s32( _mA ), vqmovun_s32( _mB ) ) );
}

/**
 * Stores 128 bits.
 *
 * \param _pmDst The destination.
 * \param _mVal The value to store.
 */
static inline void									_mm_store_si128( __m128i * _pmDst, __m128i _mVal ) { vst1q_s32( reinterpret_cast<int32_t *>(_pmDst), _mVal ); }

/**
 * Shuffles 2 vectors as _mm_shuffle_ps() does (lanes 0-1 from _mA, lanes 2-3 from _mB).
 *
 * \param _mA The first vector.
 * \param _mB The second vector.
 * \return Returns the shuffled vector.
 */
template <int _iImm>
static inline __m128								LsnNeonShufflePs( __m128 _mA, __m128 _mB ) {
	if constexpr ( _iImm == 0x44 ) { return vcombine_f32( vget_low_f32( _mA ), vget_low_f32( _mB ) ); }
	else if constexpr ( _iImm == 0xEE ) { return vcombine_f32( vget_high_f32( _mA ), vget_high_f32( _mB ) ); }
	else {
		__m128 mRet = vdupq_n_f32( vgetq_lane_f32( _mA, _iImm & 3 ) );
		mRet = vsetq_lane_f32( vgetq_lane_f32( _mA, (_iImm >> 2) & 3 ), mRet, 1 );
		mRet = vsetq_lane_f32( vgetq_lane_f32( _mB, (_iImm >> 4) & 3 ), mRet, 2 );
		return vsetq_lane_f32( vgetq_lane_f32( _mB, (_iImm >> 6) & 3 ), mRet, 3 );
	}
}

#define _mm_shuffle_ps( A, B, IMM )					LsnNeonShufflePs<(IMM)>( (A), (B) )

#endif	// #if defined( __SSE4_1__ )
