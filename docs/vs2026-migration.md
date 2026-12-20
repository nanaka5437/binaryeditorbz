# Visual Studio 2026 build migration

Goal: build the existing Windows application and English resource DLL with VS 2026 (v145), for Win32/x64 and Debug/Release.

Behavior to preserve: file editing, analysis, resources, settings formats and executable names. No feature changes are intended.

Reproduction: VS 2026 MSBuild on `Bz/Bz.sln`, Release/x64, fails with MSB8020 because the projects select the missing VS 2010 v100 toolset.

Plan:
1. Replace obsolete VC60/VS2010 build settings with v145 and the installed Windows 10/11 SDK.
2. Prepare the bundled WTL archive and apply its existing scroll patch automatically.
3. Resolve compiler/linker errors, then build Debug/Release for both platforms.
4. Review the diff and document the exact commands and remaining limits.

Proof command: VS 2026 `MSBuild.exe Bz\Bz.sln /m /p:Configuration=Release /p:Platform=x64` (repeat for Debug and Win32).

Decisions:
- Keep bundled WTL 9.1 and zlib 1.2.12 for this compatibility change. Build zlib from official source for each platform/configuration to fix LNK4098 (Release CRT versus Debug CRT) and missing prebuilt PDB warnings.
- Remove the stale zlib 1.2.8 headers from `Bz/`; use the matching vendored 1.2.12 headers in both MSBuild and the legacy CMake file.
- Use explicit Shift-JIS source/execution encoding to preserve existing Japanese text regardless of the system locale.
- Keep tracked generated parser files as build inputs; regenerate them with the bundled tools when `.re`/`.lemon` files change. Run each parser before its scanner, for all four configurations, with quoted paths.
- Suppress re2c's generation timestamp and use relative lemon input paths, so regenerated sources are reproducible and debug locations do not refer to the upstream author's machine.
- Normalize re2c output to LF without decoding its Shift-JIS bytes. This prevents a clean checkout with `core.autocrlf=input` from showing generated scanners as modified after a build.
- Remove the unbundled Visual Leak Detector include from Debug builds; the normal Visual Studio debugger and debug CRT remain available.
- Remove obsolete ReleaseUPX and Template configurations; the supported configurations are Debug and Release.
- Separate intermediate directories by project, platform and configuration to prevent resource/application output collisions.

Rollback: revert the migration commit; the original upstream history remains available.

## Validation (2026-12-20)

Environment: Visual Studio Community 2026 18.13.1, MSVC v145 (14.52.37025).

VS 2026 `MSBuild.exe Bz\Bz.sln /m /p:Configuration=<configuration> /p:Platform=<platform> /p:MultiProcessorCompilation=true`:

| Platform | Configuration | Result |
| --- | --- | --- |
| x64 | Release | Exit 0; application, resource DLL and zlib built |
| x64 | Debug | Exit 0; application, resource DLL and zlib built |
| Win32 | Release | Exit 0; application, resource DLL and zlib built |
| Win32 | Debug | Exit 0; application, resource DLL and zlib built |

All four final build logs have zero errors and zero linker warnings. Existing compiler warnings remain, including signed/unsigned comparisons, narrowing conversions, unused variables and deprecated functions. They have not been hidden or treated as fixed by this migration.

A fresh local clone also built Release/x64 successfully, including first-time WTL extraction and parser generation.

`tests/zlib-smoke.c` was compiled and executed against each of the four newly built static libraries. All four tests passed the header/library version check and a 4096-byte compression/decompression round trip. To repeat one test from the matching VS 2026 native tools command prompt, create `work/` and run:

```bat
cl /nologo /MT /Ithird_party\zlib-1.2.12 tests\zlib-smoke.c Bz\bin\x64\Release\zlib.lib /Fowork\zlib-smoke.obj /Fework\zlib-smoke.exe
work\zlib-smoke.exe
```

For Debug use `/MTd` and `Bz\bin\x64\Debug\zlib.lib`; for Win32 use the x86 tools prompt and the corresponding `Win32` library path. Test executables and objects belong outside the source directories.

Follow-up: native GUI testing exposed the missing Common Controls activation manifest in the new output directories. It is now embedded into the application for every platform/configuration, with a regression check. See [GUI validation](gui-validation.md) for the reproduced startup failure, fix and successful open/edit/save tests.

Limits: macOS, installers, legacy CMake/CI paths and the old example/test solutions have not been validated.
