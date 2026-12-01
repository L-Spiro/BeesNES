#pragma once

#ifdef LSN_VULKAN1

#include "../../LSNLSpiroNes.h"

#ifdef LSN_WINDOWS
#include "../../OS/LSNWindows.h"
#include "LSNVulkanPlatform.h"
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_win32.h>
#else
#include <climits>
#include <cstdint>
#include <dlfcn.h>
#include <vulkan/vulkan.h>
#ifdef LSN_APPLE
#include <vulkan/vulkan_metal.h>
#endif

#ifndef TRUE
#define TRUE									1
#endif
#ifndef FALSE
#define FALSE									0
#endif

namespace lsw {

	typedef int32_t								LONG;
	typedef uint32_t							DWORD;
	typedef int									BOOL;
	typedef void *								HWND;

	struct LSW_RECT {
		LSW_RECT() {}
		LSW_RECT( LONG _lLeft, LONG _lTop, LONG _lRight, LONG _lBottom ) :
			left( _lLeft ),
			top( _lTop ),
			right( _lRight ),
			bottom( _lBottom ) {
		}

		LONG									Width() const { return right - left; }
		LONG									Height() const { return bottom - top; }
		LSW_RECT &								Zero() { left = right = top = bottom = 0; return (*this); }

		LONG									left = 0;
		LONG									top = 0;
		LONG									right = 0;
		LONG									bottom = 0;
	};

	struct LSW_HMODULE {
		LSW_HMODULE() {}
		LSW_HMODULE( const LSW_HMODULE & ) = delete;
		LSW_HMODULE( LSW_HMODULE &&_hOther ) noexcept : hHandle( _hOther.hHandle ) { _hOther.hHandle = nullptr; }
		~LSW_HMODULE() { Reset(); }

		LSW_HMODULE &							operator = ( const LSW_HMODULE & ) = delete;
		LSW_HMODULE &							operator = ( LSW_HMODULE &&_hOther ) noexcept {
			if ( this != &_hOther ) {
				Reset();
				hHandle = _hOther.hHandle;
				_hOther.hHandle = nullptr;
			}
			return (*this);
		}

		bool									LoadLibrary( const char * _pcPath ) {
			Reset();
			hHandle = ::dlopen( _pcPath, RTLD_NOW | RTLD_LOCAL );
			return hHandle != nullptr;
		}

		void *									GetProc( const char * _pcName ) const { return hHandle ? ::dlsym( hHandle, _pcName ) : nullptr; }

		inline void								Reset() {
			if ( hHandle ) {
				::dlclose( hHandle );
				hHandle = nullptr;
			}
		}

		inline bool								Valid() const { return hHandle != nullptr; }

		void *									hHandle = nullptr;
	};

	class CWidget;

}

namespace lsn {

	using lsw::LONG;
	using lsw::DWORD;
	using lsw::BOOL;
	using lsw::HWND;

}

#endif

#endif
