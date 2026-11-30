/**
 * Copyright L. Spiro 2024
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: SIMD types.
 */


#pragma once

#if defined( __i386__ ) || defined( __x86_64__ ) || defined( _M_IX86 ) || defined( _M_X64 )
#include <immintrin.h>
#endif	// #if defined( __i386__ ) || defined( __x86_64__ ) || defined( _M_IX86 ) || defined( _M_X64 )


#define LSN_ST_RAW					0
#define LSN_ST_NEON					1
#define LSN_ST_SSE4_1				2
#define LSN_ST_AVX					3
#define LSN_ST_AVX512				4
