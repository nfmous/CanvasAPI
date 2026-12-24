# Makes the zip to give away, in release. Stops when a test fails or when anything from
# development is in it.
param([switch]$NoBuild, [switch]$NoTest)
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
if (-not $NoBuild) {
  cmd /c "$root\build.cmd test" | Where-Object { $_ -match "error|warning|passed|FAILED" }
  if ($LASTEXITCODE) { "build failed"; exit 1 }
}
if (-not $NoTest) {
  & "$root\test\test.ps1" -NoBuild -Public | Where-Object { $_ -match "^==|FAILED|timed out|failed parts" }
  if ($LASTEXITCODE) { "the public build failed its tests, nothing packed"; exit 1 }
}
$version = [regex]::Match((Get-Content "$root\src\version.h" -Raw), 'CANVASAPI_VERSION "([^"]+)"').Groups[1].Value
if ((Get-Content "$root\README.md" -TotalCount 1) -ne "# CanvasAPI $version") { "README.md is not for $version"; exit 1 }
# Everything that is in the zip, and nothing else.
$name = "CanvasAPI-$version"
$files = [ordered]@{
  "readme.txt" = "install\readme.txt"
  "plugins\!!!CanvasAPI.asi" = "dist\plugins\!!!CanvasAPI.asi"
  "plugins\CanvasAPI.asi" = "dist\plugins\CanvasAPI.asi"
  "scripts\lib\canvasapi.luau" = "dist\scripts\lib\canvasapi.luau"
}
$traces = "cost per frame", "moved by", "full look", "$version-dev", ", in its way", "stand_in", ("screen" + "space"), $root, (Split-Path $root), $env:USERNAME
New-Item -ItemType Directory "$root\release", "$root\.build\zip" -Force | Out-Null
$d = "$root\.build\zip\$name"; if (Test-Path $d) { Remove-Item $d -Recurse -Force }
New-Item -ItemType Directory $d | Out-Null
foreach ($f in $files.GetEnumerator()) {
  New-Item -ItemType Directory (Split-Path "$d\$($f.Key)") -Force | Out-Null
  Copy-Item -LiteralPath "$root\$($f.Value)" "$d\$($f.Key)"
}
(Get-Content "$root\LICENSE", "$root\THIRD-PARTY.md") -replace '^(#+ |```)', '' | Set-Content "$d\License.txt" -Encoding ascii
$packed = Get-ChildItem $d -Recurse -File
foreach ($f in $packed) {
  $text = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($f.FullName)) -replace "`0", "" # also finds wide text
  foreach ($t in $traces) { if ($text.IndexOf($t, [StringComparison]::OrdinalIgnoreCase) -ge 0) { "from development, in $($f.Name): $t"; exit 1 } }
}
# Compress-Archive writes \ into the names, which other programs than Windows' own do not take for folders.
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$zip = "$root\release\$name.zip"; if (Test-Path $zip) { Remove-Item $zip }
$z = [IO.Compression.ZipFile]::Open($zip, "Create")
foreach ($f in $packed) { [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($z, $f.FullName, $f.FullName.Substring($d.Length + 1).Replace("\", "/")) }
$z.Dispose()
"release\$name.zip"
