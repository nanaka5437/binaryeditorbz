# Large-file and main-feature validation (2026-12-20)

## Reproduced bugs and fixes

1. A `> 100000020` jump in a 4GiB+64KiB document incorrectly moved to `FFFFFFFF`. Windows `long`, `DWORD` and `strtoul` were still 32bit in the expression/jump path. The parser now checks signed 64bit arithmetic; destination resolution checks relative underflow/overflow, display-base subtraction and file bounds. Default hex, `%` decimal, `0x`, negative relative offsets and left-to-right evaluation remain supported. Existing byte/word/dword value entry deliberately uses the low 32 bits. Invalid syntax, arithmetic overflow and division by zero are rejected.
2. Searching a 46-byte file ending in `FE FF` reported no match for `# FE FF`. The old search required an extra lookahead byte even at the final candidate, which `CacheForce` correctly rejected. The old start check also excluded the final single byte and underflowed on an empty file. A shared bounded Quick Search implementation now checks the last candidate before requiring lookahead. UTF16 lookahead reads a full 16bit symbol, correcting the old byte indexing. Old duplicate loops and skip-table helpers were removed; existing ASCII-only case folding and “next starts after caret” behavior are retained.

An independent read-only reviewer challenged both diagnoses and reviewed the resulting fixes. Assertions and tests were not weakened.

## Real GUI tests

Fixtures contain a repeated `i % 251` byte pattern in 1MiB blocks, with known markers. All bytes were written; these are not merely zero-length/sparse-file size tests. Verification reconstructs every expected byte and checks the entire file after the editor releases its file handle.

| Case | Actual result |
| --- | --- |
| 512MiB (536,870,912 bytes), x64 Release | Opened; text search found offsets `100` and `10000010`; both `BZ_TEST_ALPHA` markers overwritten with equal-length `BZ_TEST_OMEGA`; final byte set to `AA`; Save As succeeded |
| Full 512MiB verification | Every output byte matched the expected edits; the original source's entire 536,870,912 bytes also remained unchanged |
| Mapped search boundaries | Exact 12-byte pattern spanning 64MiB and 128MiB boundaries found at `3FFFFFA` and `7FFFFFA`, including a repeat with the fixed core in x64 Debug |
| 4GiB+64KiB (4,295,032,832 bytes), x64 Release | Corrected `> 100000020` jump; edited that byte to `5A` and the final byte at `10000FFFF` to `AA`; overwrite-save succeeded |
| Full >4GiB verification | Every one of the 4,295,032,832 bytes matched expected content, length and edits |
| Win32 Release, >4GiB | Reopened the saved file; `> %4294967328` reached `100000020`; byte value `5A` confirmed; `< FFFFFFFF` wrote byte `FF` and Undo restored `5A`; `+ -20` reached `100000000`; text search found `ZZ_ABOVE_4G` at `100000020` |
| Win32 follow-up verification | Entire 4,295,032,832-byte file again matched the expected saved fixture after closing |
| EOF search, x64 Debug | The original failing `# FE FF` now finds offset `2C`; next single-byte `# FF` finds final offset `2D` |
| Clipboard/Undo/Redo, x64 Debug | Selected and copied five bytes `alpha`; pasted at EOF; Undo changed length 51→46; Redo restored 51; saved file matched the original 46 bytes plus `alpha` exactly |
| Read-only protection, x64 Debug | Enabled read-only; edit input did not change bytes or enable saving; restored normal mode; file comparison passed |
| UTF16, x64 Debug | Opened UTF16LE `xx日本aB`; selected UTF16 mode; `AB` search found the final `aB` at byte offset 8; input file remained unchanged |
| Invalid expression, x64 Debug | `? 1/0` showed a syntax error and normal operation continued; no data or caret change |

## Automated regression tests

- `tests/offset-expression-test.cpp`: >4GiB hex/decimal values, negative relative offsets, display base, EOF/EOF+1, invalid syntax, checked arithmetic and zero division. Compiled and ran on x64 and x86 with `/W4 /WX`.
- `tests/mapped-search-test.cpp`: binary/ASCII/UTF16 EOF cases, empty/short inputs, NULs, nonzero UTF16 high bytes, virtual >4GiB positions and a reused mapping buffer. The production core is compared with an independent naive reference across 500 generated fixtures and all candidate starts, on x64 and x86.
- VS 2026 MSBuild completed Release/Debug × x64/Win32 with exit code 0; final logs contained no errors or linker warnings. Existing compiler warnings remain.
- `tests/Test-ApplicationManifest.ps1` passed on all four rebuilt binaries.

From the matching VS 2026 native tools prompt, create an output directory and run each standalone test, for example:

```bat
mkdir Bz\obj\core-tests
cl /nologo /EHsc /W4 /WX tests\offset-expression-test.cpp /FoBz\obj\core-tests\offset.obj /FeBz\obj\core-tests\offset.exe
Bz\obj\core-tests\offset.exe
cl /nologo /EHsc /W4 /WX tests\mapped-search-test.cpp /FoBz\obj\core-tests\search.obj /FeBz\obj\core-tests\search.exe
Bz\obj\core-tests\search.exe
```

`tests/large-file-fixture.ps1` creates/rechecks the same large-file fixtures. Its default directory is ignored `Bz/obj/large-tests/`; `-Path` selects a different file. Creation uses `CreateNew` to avoid overwriting existing files. Example:

```powershell
.\tests\large-file-fixture.ps1 -Mode Create512
.\tests\large-file-fixture.ps1 -Mode Create4G
# Perform the corresponding GUI edits above, then:
.\tests\large-file-fixture.ps1 -Mode Verify512 -Path 'Bz\obj\large-tests\large-512MiB-saved.bin' -Edited
.\tests\large-file-fixture.ps1 -Mode Verify4G -Edited
```

## Scope and remaining limits

The original Bz has no dedicated Replace/Replace All command or implementation. Search followed by equal-length overwrite editing was tested; a new replacement feature was not added.

This validates the listed cases, not every editor function. Raw disks, printing, disk-full/failure recovery, enormous clipboard selections, and variable-length edits across multi-gigabyte ranges were not tested. Bulk value entry over a selection exceeding 4GiB remains outside this validation; its legacy fill-length interface is still 32bit. Existing compiler warnings remain. No macOS/installer validation was performed.
