# Bundled source dependencies

## zlib 1.4

- Source: https://zlib.net/zlib-1.4.tar.gz
- Archive SHA-256: `02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584`
- Imported files: upstream top-level `.c`/`.h` files, `LICENSE`, `README`, and `ChangeLog`, without modifications.
- License: zlib license, included in [zlib.h](zlib-1.4/zlib.h).

The Visual Studio 2026 solution builds these sources with the application's matching platform and runtime library (`/MT` for Release, `/MTd` for Debug). The legacy CMake project also uses these sources.

## win32-darkmodelib

- Source: https://github.com/nanaka5437/win32-darkmodelib (Git submodule at `third_party/win32-darkmodelib`)
- License: Mozilla Public License 2.0 ([LICENSE.md](win32-darkmodelib/LICENSE.md)) with portions under MIT ([LICENSE-MIT.md](win32-darkmodelib/LICENSE-MIT.md)).

Built as a static library via `Bz/darkmodelib.vcxproj` with C++20 and the application's matching platform and runtime library (`/MT` for Release, `/MTd` for Debug).
