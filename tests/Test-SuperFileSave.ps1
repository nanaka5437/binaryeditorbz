# Builds and runs superfile-save-test.cpp with the Visual Studio C++ tools.
param([ValidateSet('x64', 'x86')][string[]]$Platforms = @('x64', 'x86'))
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Visual Studio C++ tools were not found.' }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvarsall.bat'
$failed = @()
foreach ($platform in $Platforms) {
    $out = Join-Path $repo "Bz\obj\save-tests\$platform"
    New-Item -ItemType Directory -Force $out | Out-Null
    $exe = Join-Path $out 'save.exe'
    $build = Join-Path $out 'build.cmd'
    @(
        '@echo off'
        "call `"$vcvars`" $platform >nul || exit /b 1"
        "cl /nologo /EHsc /std:c++20 /permissive /O2 /MT /DNDEBUG /DUNICODE /D_UNICODE `"$repo\tests\superfile-save-test.cpp`" /Fo`"$out\save.obj`" /Fe`"$exe`""
    ) | Set-Content -Encoding oem $build
    & $build
    if ($LASTEXITCODE) { throw "Build failed: $platform" }
    # The cases use separate directories and mostly wait for disk flushes.
    $runs = foreach ($case in 'grow', 'grow-undo', 'truncate', 'truncate-undo', 'saveas-fail', 'saveas-locked', 'saveas-keep', 'journal-crash', 'journal-fail', 'journal-fail-undo', 'journal-blocked', 'length-crash', 'replace-fail', 'replace-fail-undo', 'replace-keep', 'untitled', 'random') {
        $work = Join-Path $out "run-$case"
        New-Item -ItemType Directory -Force $work | Out-Null
        $log = Join-Path $out "$case.log"
        $process = Start-Process $exe $case -WorkingDirectory $work -RedirectStandardOutput $log -NoNewWindow -PassThru
        $null = $process.Handle # keeps ExitCode available after exit
        [pscustomobject]@{ Case = $case; Process = $process; Log = $log }
    }
    foreach ($run in $runs) {
        $finished = $run.Process.WaitForExit(120000)
        if (-not $finished) { $run.Process.Kill(); $run.Process.WaitForExit() }
        Get-Content $run.Log | ForEach-Object { "$platform $_" }
        if (-not $finished) { $failed += "$platform/$($run.Case) (timeout)" }
        elseif ($run.Process.ExitCode) { $failed += "$platform/$($run.Case) (exit $($run.Process.ExitCode))" }
    }
}
if ($failed) { throw "Failed: $($failed -join ', ')" }
'PASS: all save tests'
