/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: The zlib.h included by libpng (pngstruct.h includes "zlib.h", which finds this file first).  BeesNES has no zlib; MiniZ
 *	provides the zlib API instead.  This file is part of BeesNES, not of libpng.
 *
 *	Two differences are bridged here:
 *	1. MiniZ's allocator callback takes size_t counts while zlib's takes uInt counts, so libpng's png_zalloc() cannot be stored in a
 *		mz_stream.  libpng gets its own z_stream (the same layout as mz_stream, with zlib's callback types), and MiniZ always uses its
 *		own allocator (libpng's only calls malloc() anyway).
 *	2. MiniZ has the functions of zlib 1.2.3 (it has no inflateReset2() or inflateValidate(), which libpng uses only with zlib 1.2.4 or
 *		later), so ZLIB_VERNUM is set to that version.
 *	3. MiniZ only accepts a window of 15 bits (32 kilobytes).  libpng asks for a smaller window for small images; a 32-kilobyte window
 *		is used instead.  The streams stay valid:  libpng only marks a smaller window in the zlib header when all of the data fits in it, so
 *		no match can reach farther back.
 */

#ifndef LSN_LIBPNG_ZLIB_H
#define LSN_LIBPNG_ZLIB_H

#include "../MiniZ/miniz.h"

#undef ZLIB_VERNUM
#define ZLIB_VERNUM															0x1230

/** zlib's allocator callback. */
typedef voidpf (*lsn_png_alloc_func)( voidpf _pvOpaque, uInt _uiItems, uInt _uiSize );

/** zlib's free callback. */
typedef void (*lsn_png_free_func)( voidpf _pvOpaque, voidpf _pvAddress );

/** The z_stream of libpng:  mz_stream with zlib's callback types. */
typedef struct lsn_png_z_stream_s {
	const unsigned char *												next_in;									/**< The next byte to read. */
	unsigned int														avail_in;									/**< The number of bytes available at next_in. */
	mz_ulong															total_in;									/**< The total number of bytes read so far. */
	unsigned char *														next_out;									/**< The next byte to write. */
	unsigned int														avail_out;									/**< The number of bytes that can be written at next_out. */
	mz_ulong															total_out;									/**< The total number of bytes written so far. */
	char *																msg;										/**< The last error message. */
	struct mz_internal_state *											state;										/**< The internal state. */
	lsn_png_alloc_func													zalloc;										/**< Unused (MiniZ allocates with its own allocator). */
	lsn_png_free_func													zfree;										/**< Unused (MiniZ frees with its own allocator). */
	void *																opaque;										/**< The user pointer of the callbacks. */
	int																	data_type;									/**< Unused. */
	mz_ulong															adler;										/**< The Adler-32 of the uncompressed data. */
	mz_ulong															reserved;									/**< Unused. */
} lsn_png_z_stream;

/**
 * Gets a libpng z_stream as a mz_stream.
 *
 * \param _pzsStream The stream.
 * \return Returns the stream as a mz_stream.
 */
static inline mz_streamp												lsn_png_stream( lsn_png_z_stream * _pzsStream ) {
	return (mz_streamp)(void *)_pzsStream;
}

/**
 * Gets the window size that MiniZ accepts for a window size requested by libpng.
 *
 * \param _iWindowBits The requested window size in bits (negative for raw deflate data).
 * \return Returns -MZ_DEFAULT_WINDOW_BITS for raw deflate data, otherwise MZ_DEFAULT_WINDOW_BITS.
 */
static inline int														lsn_png_window_bits( int _iWindowBits ) {
	return _iWindowBits < 0 ? -MZ_DEFAULT_WINDOW_BITS : MZ_DEFAULT_WINDOW_BITS;
}

/**
 * Gets a libpng z_stream as a mz_stream that is about to be initialized, removing libpng's callbacks so that MiniZ uses its own.
 *
 * \param _pzsStream The stream.
 * \return Returns the stream as a mz_stream.
 */
static inline mz_streamp												lsn_png_init_stream( lsn_png_z_stream * _pzsStream ) {
	_pzsStream->zalloc = NULL;
	_pzsStream->zfree = NULL;
	return lsn_png_stream( _pzsStream );
}

#undef z_stream
#undef deflateInit2
#undef deflateReset
#undef deflate
#undef deflateEnd
#undef deflateBound
#undef inflateInit
#undef inflateInit2
#undef inflateReset
#undef inflate
#undef inflateEnd

#define z_stream															lsn_png_z_stream
#define deflateInit2( S, L, M, W, ML, ST )									mz_deflateInit2( lsn_png_init_stream( S ), L, M, lsn_png_window_bits( W ), ML, ST )
#define deflateReset( S )													mz_deflateReset( lsn_png_stream( S ) )
#define deflate( S, F )														mz_deflate( lsn_png_stream( S ), F )
#define deflateEnd( S )														mz_deflateEnd( lsn_png_stream( S ) )
#define deflateBound( S, L )												mz_deflateBound( lsn_png_stream( S ), L )
#define inflateInit( S )													mz_inflateInit( lsn_png_init_stream( S ) )
#define inflateInit2( S, W )												mz_inflateInit2( lsn_png_init_stream( S ), lsn_png_window_bits( W ) )
#define inflateReset( S )													mz_inflateReset( lsn_png_stream( S ) )
#define inflate( S, F )														mz_inflate( lsn_png_stream( S ), F )
#define inflateEnd( S )														mz_inflateEnd( lsn_png_stream( S ) )

#endif	/* LSN_LIBPNG_ZLIB_H */
