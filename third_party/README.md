# Bundled source dependencies

## zlib 1.2.12

- Source: https://zlib.net/fossils/zlib-1.2.12.tar.gz
- Archive SHA-256: `91844808532e5ce316b3c010929493c0244f3d37593afd6de04f71821d5136d9`
- Imported files: upstream top-level `.c`/`.h` files, `README`, and `ChangeLog`, without modifications.
- License: zlib license, included in [zlib.h](zlib-1.2.12/zlib.h).

The Visual Studio 2026 solution builds these sources with the application's matching platform and runtime library (`/MT` for Release, `/MTd` for Debug). It does not link the older prebuilt libraries retained for the legacy upstream build scripts.

## win32-darkmodelib

- Source: https://github.com/ozone10/win32-darkmodelib
- Commit: `e8ec95ba631462f01e238e63f7d06c1e6829a7a1`
- License: Mozilla Public License 2.0 ([LICENSE.md](win32-darkmodelib/LICENSE.md)) with portions under MIT ([LICENSE-MIT.md](win32-darkmodelib/LICENSE-MIT.md)).

Built as a static library via `Bz/darkmodelib.vcxproj` with C++20 and the application's matching platform and runtime library (`/MT` for Release, `/MTd` for Debug).
