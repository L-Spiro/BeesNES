/**
 * Copyright L. Spiro 2022
 *
 * Written by: Shawn (L. Spiro) Wilcoxen
 *
 * Description: Localization.
 */

#pragma once

#ifdef LSN_EN_US
#include "LSNLocalization_en_us.h"
#endif	// #ifdef LSN_EN_US

#define LSN_STR_X( ... )				# __VA_ARGS__
#define LSN_STR( ... )					LSN_STR_X( __VA_ARGS__ )
#define LSN_LSTR_X( ... )				L ## # __VA_ARGS__
#define LSN_LSTR( ... )					LSN_LSTR_X( __VA_ARGS__ )
#define LSN_U8STR_X( ... )				u8 ## # __VA_ARGS__
#define LSN_U8STR( ... )				LSN_U8STR_X( __VA_ARGS__ )
#define LSN_U16STR_X( ... )				u ## # __VA_ARGS__
#define LSN_U16STR( ... )				LSN_U16STR_X( __VA_ARGS__ )
