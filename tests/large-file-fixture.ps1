param(
    [Parameter(Mandatory=$true)][ValidateSet('Create512','Create4G','Verify512','Verify4G')][string]$Mode,
    [string]$Path,
    [switch]$Edited
)
$ErrorActionPreference='Stop'
if (-not ('LargeFileFixture' -as [type])) { Add-Type -Path (Join-Path $PSScriptRoot 'LargeFileFixture.cs') }
$root=Join-Path (Split-Path -Parent $PSScriptRoot) 'Bz\obj\large-tests'
New-Item -ItemType Directory -Path $root -Force | Out-Null
$hex = { param([string]$s) [byte[]]($s -split ' ' | ForEach-Object { [Convert]::ToByte($_,16) }) }
$ascii=[Text.Encoding]::ASCII
if ($Mode -like '*512') {
    $length=512L*1024*1024
    [long[]]$offsets=@(0x100,0x03FFFFFA,0x07FFFFFA,0x10000010,0x1FFFFFF0)
    [byte[][]]$values=@($ascii.GetBytes('BZ_TEST_ALPHA'),(& $hex 'FE ED FA CE DE AD BE EF 11 22 33 44'),(& $hex 'FE ED FA CE DE AD BE EF 11 22 33 44'),$ascii.GetBytes('BZ_TEST_ALPHA'),$ascii.GetBytes('TAIL_BZ_512'))
    if ($Edited) { $values[0]=$ascii.GetBytes('BZ_TEST_OMEGA');$values[3]=$ascii.GetBytes('BZ_TEST_OMEGA');$offsets += ($length-1);$values += ,([byte[]]@(0xAA)) }
    if (-not $Path) { $Path=Join-Path $root 'large-512MiB.bin' }
} else {
    $length=4L*1024*1024*1024+65536
    [long[]]$offsets=@(0x100,2147483642L,4294967290L,4294967328L,4295032816L)
    [byte[][]]$values=@($ascii.GetBytes('BZ4G_START'),(& $hex 'FE ED FA CE DE AD BE EF 11 22 33 44'),(& $hex 'FE ED FA CE DE AD BE EF 11 22 33 44'),$ascii.GetBytes('BZ_ABOVE_4G'),$ascii.GetBytes('TAIL_BZ_4G'))
    if ($Edited) { $offsets += ($length-1);$values += ,([byte[]]@(0xAA));$offsets += 4294967328L;$values += ,([byte[]]@(0x5A)) }
    if (-not $Path) { $Path=Join-Path $root 'large-over-4GiB.bin' }
}
$timer=[Diagnostics.Stopwatch]::StartNew()
if ($Mode -like 'Create*') { [LargeFileFixture]::Create($Path,$length,$offsets,$values); "Created $Path ($length bytes)" }
else { [LargeFileFixture]::Verify($Path,$length,$offsets,$values) }
"Elapsed: $($timer.Elapsed.TotalSeconds.ToString('F2')) seconds"
