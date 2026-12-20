# Windows GUI validation (2026-12-20)

The actual VS 2026 binaries were launched and operated through their native Windows UI. Tests used disposable files; no existing user documents were edited.

## Startup regression and fix

The first x64 Debug launch stopped with `Debug Assertion Failed`, expression `bRet`, in WTL `atlapp.h:631`. This is the result of `InitCommonControlsEx` called from `BZ.cpp`.

The VS 2026 output directories lacked the original Common Controls v6 activation context. The legacy installers deploy `Bz.exe.manifest` or `Bz64.exe.manifest` beside the program; the new MSBuild outputs did not deploy or embed them. The previous projects also disabled generated manifests, so changing the output layout exposed this dependency.

An independent read-only review checked the diagnosis. Embedding the existing architecture-matched manifest into a copy of the same failing Debug executable allowed it to start without suppressing assertions. The durable fix enables manifest generation/embedding for the application and supplies the existing Win32/x64 manifests as build inputs. Their DPI awareness declarations are preserved.

## Verification

All four configurations built successfully after the fix. `tests/Test-ApplicationManifest.ps1` extracted resource `#1` from each executable using the Windows SDK manifest tool and verified Common Controls v6, the matching processor architecture, and DPI awareness.

```powershell
.\tests\Test-ApplicationManifest.ps1 -MtPath 'C:\Program Files (x86)\Windows Kits\10\bin\10.0.28000.0\x64\mt.exe'
```

All four tests reported `PASS`.

Manual GUI tests after the fix:

| Binary | Actions | File verification after close |
| --- | --- | --- |
| x64 Debug | Open 256-byte `00..FF` fixture; enter `FF` at offset 0; save; exit | Exactly 256 bytes; only byte 0 changed to `FF` |
| Win32 Release | Reopen Japanese/space-named file previously saved by x64; confirm `DE` at byte 0; edit byte 1 to `5A`; save; exit | Exactly `DE 5A 02 03 ... FF`; all other bytes unchanged |
| Win32 Debug | Open zero-byte file; enter hex `A5`; save; exit | Exactly one byte, `A5` |
| x64 Release | Reopen that one-byte file and observe `A5`; change it to `C3`; save; exit | Exactly one byte, `C3` |

Additional tests before the manifest fix (same editor/save logic):

- Open a 256-byte fixture, paste ASCII `DEADBEEF`, and overwrite-save it. All 256 bytes matched the expected result: the first eight changed and the remaining 248 were unchanged.
- Open a Japanese/space-named fixture, enter hex `DE`, undo to `00`, and redo to `DE`.
- Save As to a different Japanese/space-named file. The output was exactly `DE 01 02 ... FF`; the source remained `00 01 02 ... FF`.

File comparisons were performed after closing/switching away from the document because the editor retains an exclusive file handle while it is open.

## Limits

This is a basic open/edit/save validation. Large files, raw disks, read-only protection, failure recovery on full disks, installers, printing, all search/analysis features, and macOS were not tested. Existing compiler warnings remain. Screenshots of the failed startup, corrected startup and saved GUI states were recorded in the task's output report.

Follow-up: large-file, search, clipboard and read-only checks are recorded in [large-file validation](large-file-validation.md), including two further corrected bugs.
