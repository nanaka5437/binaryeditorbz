param(
    [Parameter(Mandatory = $true)][string]$MtPath,
    [ValidateSet('Debug','Release')][string[]]$Configurations = @('Debug','Release')
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$outputDirectory = Join-Path $repo 'Bz\obj\manifest-tests'
New-Item -ItemType Directory -Path $outputDirectory -Force | Out-Null
foreach ($platform in @('Win32', 'x64')) {
    $name = if ($platform -eq 'x64') { 'Bz64' } else { 'Bz' }
    $architecture = if ($platform -eq 'x64') { 'amd64' } else { 'x86' }
    foreach ($configuration in $Configurations) {
        $exe = Join-Path $repo "Bz\bin\$platform\$configuration\$name.exe"
        $manifestFile = Join-Path $outputDirectory "$platform-$configuration.manifest"
        & $MtPath -nologo "-inputresource:$exe;#1" "-out:$manifestFile"
        if ($LASTEXITCODE -ne 0) { throw "Missing embedded application manifest: $exe" }
        [xml]$manifest = Get-Content -LiteralPath $manifestFile -Raw
        $dependency = @($manifest.assembly.dependency.dependentAssembly.assemblyIdentity) |
            Where-Object { $_.name -eq 'Microsoft.Windows.Common-Controls' }
        if ($dependency.version -ne '6.0.0.0' -or
            $dependency.processorArchitecture.ToLowerInvariant() -ne $architecture -or
            $dependency.publicKeyToken -ne '6595b64144ccf1df') {
            throw "Incorrect Common Controls activation dependency: $exe"
        }
        $dpiAware = $manifest.SelectSingleNode("//*[local-name()='dpiAware']")
        if ($null -eq $dpiAware -or $dpiAware.InnerText -ne 'true') {
            throw "DPI awareness declaration was lost: $exe"
        }
        Write-Output "PASS: $platform $configuration embedded Common Controls v6 and DPI awareness"
    }
}
