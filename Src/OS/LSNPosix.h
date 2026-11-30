/**
 * Copyright L. Spiro 2026
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: POSIX (macOS and Linux) equivalents of the Microsoft C run-time functions used by the emulator.
 */


#pragma once

#if !defined( _WIN32 ) && !defined( _WIN64 )

#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <cwctype>
#include <sys/types.h>

/**
 * Allocates aligned memory (free it with _aligned_free()).
 *
 * \param _sSize The number of bytes to allocate.
 * \param _sAlign The alignment, a power of 2.
 * \return Returns the allocated memory or nullptr.
 */
inline void *									_aligned_malloc( size_t _sSize, size_t _sAlign ) {
	void * pvRet = nullptr;
	if ( ::posix_memalign( &pvRet, _sAlign < sizeof( void * ) ? sizeof( void * ) : _sAlign, _sSize ? _sSize : 1 ) ) { return nullptr; }
	return pvRet;
}

/**
 * Frees memory allocated by _aligned_malloc().
 *
 * \param _pvPtr The memory to free.
 */
inline void										_aligned_free( void * _pvPtr ) { ::free( _pvPtr ); }

/**
 * Compares 2 wide strings without case.
 *
 * \param _pwcLeft The left string.
 * \param _pwcRight The right string.
 * \return Returns < 0, 0, or > 0, as wcscmp() does.
 */
inline int										_wcsicmp( const wchar_t * _pwcLeft, const wchar_t * _pwcRight ) {
	while ( (*_pwcLeft) && std::towlower( (*_pwcLeft) ) == std::towlower( (*_pwcRight) ) ) {
		++_pwcLeft;
		++_pwcRight;
	}
	return int( std::towlower( (*_pwcLeft) ) ) - int( std::towlower( (*_pwcRight) ) );
}

/**
 * Seeks within a file with a 64-bit offset.
 *
 * \param _pfFile The file.
 * \param _i64Offset The offset.
 * \param _iOrigin SEEK_SET, SEEK_CUR, or SEEK_END.
 * \return Returns 0 on success.
 */
inline int										_fseeki64( FILE * _pfFile, int64_t _i64Offset, int _iOrigin ) { return ::fseeko( _pfFile, off_t( _i64Offset ), _iOrigin ); }

/**
 * Gets the position within a file as a 64-bit offset.
 *
 * \param _pfFile The file.
 * \return Returns the position, or -1 on error.
 */
inline int64_t									_ftelli64( FILE * _pfFile ) { return int64_t( ::ftello( _pfFile ) ); }

#endif	// #if !defined( _WIN32 ) && !defined( _WIN64 )
