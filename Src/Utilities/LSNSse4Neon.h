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
 * Adds 4 int32 values.
 *
 * \param _mA The left operand.
 * \param _mB The right operand.
 * \return Returns _mA + _mB.
 */
static inline __m128i								_mm_add_epi32( __m128i _mA, __m128i _mB ) { return vaddq_s32( _mA, _mB ); }

/**
 * Subtracts 4 int32 values.
 *
 * \param _mA The left operand.
 * \param _mB The right operand.
 * \return Returns _mA - _mB.
 */
static inline __m128i								_mm_sub_epi32( __m128i _mA, __m128i _mB ) { return vsubq_s32( _mA, _mB ); }

/**
 * Multiplies 4 int32 values, keeping the low 32 bits.
 *
 * \param _mA The left operand.
 * \param _mB The right operand.
 * \return Returns _mA * _mB.
 */
static inline __m128i								_mm_mullo_epi32( __m128i _mA, __m128i _mB ) { return vmulq_s32( _mA, _mB ); }

/**
 * Shifts 4 int32 values right arithmetically.
 *
 * \param _mA The values.
 * \param _iBits The shift (0-31).
 * \return Returns _mA >> _iBits.
 */
static inline __m128i								_mm_srai_epi32( __m128i _mA, int _iBits ) { return vshlq_s32( _mA, vdupq_n_s32( -_iBits ) ); }

/**
 * Shifts 4 int32 values right logically.
 *
 * \param _mA The values.
 * \param _iBits The shift (0-31).
 * \return Returns _mA >> _iBits.
 */
static inline __m128i								_mm_srli_epi32( __m128i _mA, int _iBits ) {
	return vreinterpretq_s32_u32( vshlq_u32( vreinterpretq_u32_s32( _mA ), vdupq_n_s32( -_iBits ) ) );
}

/**
 * Shifts 4 int32 values left.
 *
 * \param _mA The values.
 * \param _iBits The shift (0-31).
 * \return Returns _mA << _iBits.
 */
static inline __m128i								_mm_slli_epi32( __m128i _mA, int _iBits ) { return vshlq_s32( _mA, vdupq_n_s32( _iBits ) ); }

/**
 * Bitwise AND.
 *
 * \param _mA The left operand.
 * \param _mB The right operand.
 * \return Returns _mA & _mB.
 */
static inline __m128i								_mm_and_si128( __m128i _mA, __m128i _mB ) { return vandq_s32( _mA, _mB ); }

/**
 * Bitwise OR.
 *
 * \param _mA The left operand.
 * \param _mB The right operand.
 * \return Returns _mA | _mB.
 */
static inline __m128i								_mm_or_si128( __m128i _mA, __m128i _mB ) { return vorrq_s32( _mA, _mB ); }

/**
 * Gets the per-lane maximum of 4 int32 values.
 *
 * \param _mA The left operand.
 * \param _mB The right operand.
 * \return Returns max( _mA, _mB ).
 */
static inline __m128i								_mm_max_epi32( __m128i _mA, __m128i _mB ) { return vmaxq_s32( _mA, _mB ); }

/**
 * Gets the per-lane minimum of 4 int32 values.
 *
 * \param _mA The left operand.
 * \param _mB The right operand.
 * \return Returns min( _mA, _mB ).
 */
static inline __m128i								_mm_min_epi32( __m128i _mA, __m128i _mB ) { return vminq_s32( _mA, _mB ); }

/**
 * Sets all 4 int32 lanes to a value.
 *
 * \param _iVal The value.
 * \return Returns the vector.
 */
static inline __m128i								_mm_set1_epi32( int _iVal ) { return vdupq_n_s32( _iVal ); }

/**
 * Gets a vector of 0's.
 *
 * \return Returns 0's.
 */
static inline __m128i								_mm_setzero_si128() { return vdupq_n_s32( 0 ); }

/**
 * Sets 4 int32 lanes, lowest first.
 *
 * \param _i0 Lane 0.
 * \param _i1 Lane 1.
 * \param _i2 Lane 2.
 * \param _i3 Lane 3.
 * \return Returns the vector.
 */
static inline __m128i								_mm_setr_epi32( int _i0, int _i1, int _i2, int _i3 ) {
	const int32_t i32Tmp[4] = { _i0, _i1, _i2, _i3 };
	return vld1q_s32( i32Tmp );
}

/**
 * Loads 128 bits (no alignment needed).
 *
 * \param _pmSrc The source.
 * \return Returns the loaded value.
 */
static inline __m128i								_mm_loadu_si128( const __m128i * _pmSrc ) { return vld1q_s32( reinterpret_cast<const int32_t *>(_pmSrc) ); }

/**
 * Stores 128 bits (no alignment needed).
 *
 * \param _pmDst The destination.
 * \param _mVal The value to store.
 */
static inline void									_mm_storeu_si128( __m128i * _pmDst, __m128i _mVal ) { vst1q_s32( reinterpret_cast<int32_t *>(_pmDst), _mVal ); }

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
