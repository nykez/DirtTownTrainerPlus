# Makes the release zip: dist\DirtTownCasual-<version>.zip, laid out as the Mod Loader recommends
# (mods\dirttown_casual\...), so players can drop the zip into mods\ or drag its mods folder into the game folder.
# Run build.bat first. Works in Windows PowerShell 5.1 and PowerShell 7.
#   .\package.ps1                 the version from mod\mod.toml
#   .\package.ps1 -Tag v0.2.0     also checks that the tag is that version (the release workflow does this)
param([string]$Tag = "")
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot

$toml = Get-Content (Join-Path $root "mod\mod.toml") -Raw
if ($toml -notmatch '(?m)^version\s*=\s*"([^"]+)"') { throw "mod\mod.toml has no version line" }
$version = $Matches[1]
if ($Tag -and $Tag -ne "v$version") { throw "tag $Tag is not mod.toml's version $version (expected v$version)" }

$dll = Join-Path $root "build\dirttown_casual.dll"
if (-not (Test-Path $dll)) { throw "build\dirttown_casual.dll is missing: run build.bat first" }

# the third-party notices as one text file: the table, then each license in full
$notices = (Get-Content (Join-Path $root "THIRD-PARTY-NOTICES.md") -Raw) +
    "`r`n`r`n==== Dear ImGui ====`r`n`r`n" + (Get-Content (Join-Path $root "third_party\imgui\LICENSE.txt") -Raw) +
    "`r`n`r`n==== Dirt Town Mod Loader SDK ====`r`n`r`n" + (Get-Content (Join-Path $root "sdk\LICENSE-modloader.txt") -Raw)

$files = [ordered]@{
    "mods/dirttown_casual/dirttown_casual.dll"            = [IO.File]::ReadAllBytes($dll)
    "mods/dirttown_casual/mod.toml"                    = [IO.File]::ReadAllBytes((Join-Path $root "mod\mod.toml"))
    "mods/dirttown_casual/README.txt"                  = [IO.File]::ReadAllBytes((Join-Path $root "mod\README.txt"))
    "mods/dirttown_casual/LICENSE.txt"                 = [IO.File]::ReadAllBytes((Join-Path $root "LICENSE"))
    "mods/dirttown_casual/THIRD-PARTY-NOTICES.txt"     = [Text.Encoding]::UTF8.GetBytes($notices)
}

$dist = Join-Path $root "dist"
New-Item -ItemType Directory -Force $dist | Out-Null
$zip = Join-Path $dist "DirtTownCasual-$version.zip"
if (Test-Path $zip) { Remove-Item $zip }

# entry names with forward slashes (Compress-Archive in PowerShell 5.1 writes backslashes, which zip readers
# may take as part of the file name)
Add-Type -AssemblyName System.IO.Compression
$fs = [IO.File]::Open($zip, [IO.FileMode]::CreateNew)
try {
    $archive = New-Object IO.Compression.ZipArchive($fs, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($name in $files.Keys) {
            $entry = $archive.CreateEntry($name, [IO.Compression.CompressionLevel]::Optimal)
            $s = $entry.Open()
            try { $bytes = $files[$name]; $s.Write($bytes, 0, $bytes.Length) } finally { $s.Dispose() }
        }
    } finally { $archive.Dispose() }
} finally { $fs.Dispose() }

$hash = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
Set-Content -Path "$zip.sha256" -Value "$hash  DirtTownCasual-$version.zip" -Encoding ascii
Write-Host "packaged $zip ($([math]::Round((Get-Item $zip).Length / 1KB)) KB), sha256 $hash"

# the release notes: this version's section of CHANGELOG.md
$log = Get-Content (Join-Path $root "CHANGELOG.md") -Raw
$m = [regex]::Match($log, "(?ms)^## $([regex]::Escape($version))\b[^\n]*\n(.*?)(?=^## |\z)")
$notes = if ($m.Success) { $m.Groups[1].Value.Trim() } else { "Dirt Town Casual $version" }
Set-Content -Path (Join-Path $dist "notes.md") -Value $notes -Encoding utf8
