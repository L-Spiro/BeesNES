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
#elif defined( __linux__ )
typedef struct _XDisplay						Display;
typedef unsigned long							XID;
typedef XID										Window;
typedef unsigned long							VisualID;
#include <vulkan/vulkan_xlib.h>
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

		/**
		 * Gets the width of the rectangle.
		 *
		 * \return Returns right - left.
		 */
		LONG									Width() const { return right - left; }
		/**
		 * Gets the height of the rectangle.
		 *
		 * \return Returns bottom - top.
		 */
		LONG									Height() const { return bottom - top; }
		/**
		 * Sets every edge of the rectangle to 0.
		 *
		 * \return Returns a reference to this rectangle.
		 */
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
		/**
		 * Takes ownership of the library of another object, closing this object's library first.
		 *
		 * \param _hOther The object to move.
		 * \return Returns a reference to this object.
		 */
		LSW_HMODULE &							operator = ( LSW_HMODULE &&_hOther ) noexcept {
			if ( this != &_hOther ) {
				Reset();
				hHandle = _hOther.hHandle;
				_hOther.hHandle = nullptr;
			}
			return (*this);
		}

		/**
		 * Opens a shared library, closing any library already open.
		 *
		 * \param _pcPath The path or name of the library.
		 * \return Returns true if the library was opened.
		 */
		bool									LoadLibrary( const char * _pcPath ) {
			Reset();
			hHandle = ::dlopen( _pcPath, RTLD_NOW | RTLD_LOCAL );
			return hHandle != nullptr;
		}

		/**
		 * Gets the address of a symbol in the library.
		 *
		 * \param _pcName The name of the symbol.
		 * \return Returns the address, or nullptr if no library is open or the symbol is not found.
		 */
		void *									GetProc( const char * _pcName ) const { return hHandle ? ::dlsym( hHandle, _pcName ) : nullptr; }

		/**
		 * Closes the library.
		 */
		inline void								Reset() {
			if ( hHandle ) {
				::dlclose( hHandle );
				hHandle = nullptr;
			}
		}

		/**
		 * Determines whether a library is open.
		 *
		 * \return Returns true if a library is open.
		 */
		inline bool								Valid() const { return hHandle != nullptr; }

		void *									hHandle = nullptr;
	};

	class CWidget;

#if defined( __linux__ ) && !defined( LSN_APPLE )
	/**
	 * Struct LSW_XLIB_TARGET
	 * \brief The X11 window into which Vulkan presents (the "HWND" of the Linux build).
	 *
	 * Description: The X11 window into which Vulkan presents (the "HWND" of the Linux build).  The display should be a connection used
	 *	only by Vulkan, since Vulkan presents from the render thread.
	 */
	struct LSW_XLIB_TARGET {
		Display *								pdDisplay = nullptr;									/**< The display connection. */
		Window									wWindow = 0;											/**< The window. */
	};
#endif

}

namespace lsn {

	using lsw::LONG;
	using lsw::DWORD;
	using lsw::BOOL;
	using lsw::HWND;

}

#endif

#endif
