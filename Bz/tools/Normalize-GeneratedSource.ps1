param([Parameter(Mandatory = $true)][string]$Path)

$ErrorActionPreference = 'Stop'
# Preserve every byte of the existing Shift-JIS source; normalize only CRLF.
$encoding = [Text.Encoding]::GetEncoding(28591)
$resolvedPath = (Resolve-Path -LiteralPath $Path).Path
$text = [IO.File]::ReadAllText($resolvedPath, $encoding)
if ($text.Contains("`r`n")) {
    [IO.File]::WriteAllText($resolvedPath, $text.Replace("`r`n", "`n"), $encoding)
}
