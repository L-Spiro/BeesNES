libpng 1.6.59 in BeesNES
========================

Source: https://github.com/pnggroup/libpng (tag v1.6.59).
License: the PNG Reference Library License version 2 (see LICENSE in this folder,
also copied to "libpng 1.6.59 license.txt" in the root of the repository).

BeesNES uses libpng to save screenshots (see Src/Display/LSNScreenshot.cpp).

Files taken unchanged from libpng 1.6.59:
	png.c, pngerror.c, pngget.c, pngmem.c, pngpread.c, pngread.c, pngrio.c,
	pngrtran.c, pngrutil.c, pngset.c, pngtrans.c, pngwio.c, pngwrite.c,
	pngwtran.c, pngwutil.c, png.h, pngconf.h, pngdebug.h, pnginfo.h, pngpriv.h,
	pngstruct.h, LICENSE.

ALTERED file (as required by the license, it is marked as altered):
	pnglibconf.h:  scripts/pnglibconf.h.prebuilt from libpng 1.6.59 with one
		addition at the end, which turns off the ARM NEON code (the arm/ folder
		is not part of the BeesNES build).

Files that are part of BeesNES, not of libpng:
	zlib.h:  maps the zlib API used by libpng onto MiniZ (Src/MiniZ), which
		BeesNES uses in place of zlib.
	README.BeesNES.txt:  this file.

Not included:  the optional SIMD code (arm/, intel/, mips/, powerpc/,
loongarch/, riscv/), the tests, the contrib/ folder, and the build scripts.
