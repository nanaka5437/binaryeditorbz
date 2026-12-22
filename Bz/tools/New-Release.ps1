#requires -Version 7.0
param(
    [Parameter(Mandatory)][ValidatePattern('^(git-[0-9a-f]{12}|v[0-9]{8}|v?[0-9]+(\.[0-9]+){1,3}(-[A-Za-z0-9][A-Za-z0-9.-]*)?)$')]
    [string]$Version,
    [Parameter(Mandatory)][string]$OutputDirectory
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path "$PSScriptRoot/../..").Path
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$msbuild = & $vswhere -latest -products '*' -version '[18.0,19.0)' -requires Microsoft.VisualStudio.Component.VC.ATLMFC -find 'MSBuild\Current\Bin\MSBuild.exe' | Select-Object -First 1
if (!$msbuild) { throw 'Visual Studio 2026 with C++ ATL/MFC is required.' }
$mt = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\mt.exe" |
    Sort-Object { [version]$_.Directory.Parent.Name } -Descending | Select-Object -First 1
if (!$mt) { throw 'Windows SDK mt.exe not found.' }

# Show the version of the tag in the files. Other builds use Bz/BzVersion.h.
$fileVersion = ''
if ($Version -notlike 'git-*') {
    $number = ($Version -replace '^v' -replace '-.*$') -replace '^(\d{4})(\d{2})(\d{2})$','$1.$2.$3'
    $parts = @($number.Split('.') | ForEach-Object { [int]$_ }) + 0,0,0 | Select-Object -First 4
    if ($parts | Where-Object { $_ -gt 65535 }) { throw "Each part of the version must be at most 65535: $Version" }
    $fileVersion = $parts -join '.'
}

# Never include leftover files from another build.
$out = (New-Item -ItemType Directory -Path $OutputDirectory).FullName
foreach ($platform in 'x64','Win32') {
    & $msbuild "$repo/Bz/Bz.sln" /m:3 /v:minimal /p:Configuration=Release /p:UseCheckedInParsers=true "/p:Platform=$platform" "/p:BzVersion=$fileVersion"
    if ($LASTEXITCODE) { throw "Build failed for $platform" }
}
& "$repo/tests/Test-ApplicationManifest.ps1" -MtPath $mt.FullName -Configurations Release

$dark = "$repo/third_party/win32-darkmodelib"
$checksums = foreach ($platform in 'x64','Win32') {
    $suffix = if ($platform -eq 'x64') { '64' } else { '' }
    $bin = "$repo/Bz/bin/$platform/Release"
    $name = "Bz-$Version-$platform"
    foreach ($file in "Bz$suffix.exe","BZres_us$suffix.dll") {
        $info = (Get-Item -LiteralPath "$bin/$file").VersionInfo
        if ($fileVersion -and ($info.FileVersion -ne $fileVersion -or $info.FileVersionRaw -ne $fileVersion)) {
            throw "$file has version $($info.FileVersion) instead of $fileVersion"
        }
    }
    $stage = (New-Item -ItemType Directory -Path "$repo/Bz/obj/package-$([guid]::NewGuid())").FullName
    $app = (New-Item -ItemType Directory -Path "$stage/$name").FullName
    $licenses = (New-Item -ItemType Directory -Path "$app/licenses").FullName
    Copy-Item -LiteralPath "$bin/Bz$suffix.exe","$bin/BZres_us$suffix.dll","$repo/Bz/bz.def",
        "$repo/Bz/ReadMe.txt","$repo/SPECIALTHANKS.txt" -Destination $app
    Copy-Item -LiteralPath "$repo/Bz/htm" -Destination $app -Recurse
    Copy-Item -LiteralPath "$dark/LICENSE.md","$dark/LICENSE-MIT.md","$repo/third_party/zlib-1.4/zlib.h","$repo/third_party/zlib-1.4/LICENSE" -Destination $licenses
    Copy-Item "$dark/docs/LICENSE-*.md" -Destination $licenses
    "PortableVersion = 2","ThemeMode = 2" | Set-Content "$app/EnablePortableMode.txt" -Encoding ascii
    $zip = "$out/$name.zip"
    [IO.Compression.ZipFile]::CreateFromDirectory($stage, $zip)
    $hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
    "$hash  $name.zip"
}
[IO.File]::WriteAllText("$out/SHA256SUMS.txt", ($checksums -join "`n") + "`n", [Text.Encoding]::ASCII)
