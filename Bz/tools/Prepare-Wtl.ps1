$ErrorActionPreference = 'Stop'
$bzDirectory = Split-Path -Parent $PSScriptRoot
$destination = Join-Path $bzDirectory 'WTL91_5321_Final'
$header = Join-Path $destination 'Include\atlscrl.h'
if (-not (Test-Path -LiteralPath $header)) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::ExtractToDirectory((Join-Path $bzDirectory 'WTL91_5321_Final.zip'), $destination)
}
# Apply the upstream atlscrl.h.915321.patch without an external patch tool.
$before = 'pT->ScrollWindowEx(m_ptOffset.x - x, m_ptOffset.y - y, (m_uScrollFlags & ~SCRL_SCROLLCHILDREN));'
$after = 'pT->ScrollWindowEx(-(m_ptOffset.x - x), -(m_ptOffset.y - y), (m_uScrollFlags & ~SCRL_SCROLLCHILDREN));'
$text = [IO.File]::ReadAllText($header)
if ($text.Contains($before)) {
    [IO.File]::WriteAllText($header, $text.Replace($before, $after), [Text.UTF8Encoding]::new($false))
} elseif (-not $text.Contains($after)) {
    throw 'Unexpected WTL atlscrl.h: cannot apply the upstream scroll patch.'
}
