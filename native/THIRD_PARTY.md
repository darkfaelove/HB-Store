# HB Store VitaSDK alpha: notices and source

HB Store is a GPL-3.0-or-later fork of Muhammad Ibrahim's
BetterHomebrewBrowser. The original LICENSE, source headers and credits remain.
This port's source is in the `native` directory of the HB-Store repository.

The VitaSDK build statically links these open-source components. Their
corresponding source, modifications, authors and licenses are available from:

- VitaSDK newlib and import libraries: https://github.com/vitasdk/newlib and
  https://github.com/vitasdk/vita-headers (BSD/MIT-style notices by component).
- vita2dlib: https://github.com/xerpi/libvita2d (MIT).
- taiHEN user stubs: https://github.com/yifanlu/taiHEN (MIT).
- curl: https://curl.se/docs/copyright.html (curl license).
- Mbed TLS 3.6.5: https://github.com/Mbed-TLS/mbedtls/tree/mbedtls-3.6.5
  (Apache-2.0 OR GPL-2.0-or-later). No TLS implementation is copied out of
  Sony's HTTP modules or tls_fixer's replacement Sony module.
- Jansson: https://github.com/akheron/jansson (MIT).
- zlib: https://zlib.net/zlib_license.html (zlib).
- zstd: https://github.com/facebook/zstd (BSD-3-Clause OR GPL-2.0).
- libpng: http://www.libpng.org/pub/png/src/libpng-LICENSE.txt (libpng).
- libjpeg-turbo: https://github.com/libjpeg-turbo/libjpeg-turbo
  (IJG, BSD and zlib licenses by file).
- FreeType: https://freetype.org/license.html (FTL OR GPL-2.0-or-later).
- GNU C++ runtime: https://gcc.gnu.org/onlinedocs/libstdc++/manual/license.html
  (GPL-3.0 with GCC Runtime Library Exception).

Build recipes and platform patches:
https://github.com/vitasdk/packages

The system PGF font and CA certificate bundle are read from the user's own
Vita and are not redistributed in this VPK. tls_fixer is optional for updating
the system CA bundle; the private Shell helper does not depend on its HTTP
module hooks. Complete dependency license texts are packaged under `licenses/`.
