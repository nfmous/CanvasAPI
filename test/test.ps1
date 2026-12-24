# Builds, then plays every part of test\parts.cpp in a folder of its own, side by side, outside the game.
param(
  [string]$Bin = "$PSScriptRoot\..\.build\bin", # its plugins folder has the real vise-luau.asi
  [string[]]$Only = @(),
  [switch]$NoBuild,
  [switch]$Public # test the build that is given away, not the development build
)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot
$build = "$root\.build"
$dist = if ($Public) { "$root\dist" } else { "$build\dev" }
$tag = if ($Public) { "public-" } else { "" }
$luau = "$Bin\plugins\vise-luau.asi"
$hubs = @{ "hub" = "$Bin\plugins\!!OneBind.asi"; "oldhub" = "$Bin\plugins\!ModHub.asi" } # a menu hub, now and before: optional
if (-not (Test-Path -LiteralPath $luau)) { "vise-luau.asi is missing, see DEVELOPMENT.md: $luau"; exit 1 }
if (-not $NoBuild) {
  cmd /c "$root\build.cmd test" | Where-Object { $_ -match "error|warning|passed|FAILED|us," }
  if ($LASTEXITCODE) { "build failed"; exit 1 }
}

$parts = "claims", "arrival", "alone", "late", "popups", "corner", "capture", "panels", "backgrounds", "slowframes", "slowpanel", "names", "messages", "menu", "restart", "demo", "cost", "stress", "nofile", "nofilealone"
foreach ($hub in $hubs.Keys) { if (Test-Path -LiteralPath $hubs[$hub]) { $parts += "capture+$hub", "panels+$hub", "menu+$hub" } }
if ($Only) { $parts = $Only -split "," }

# A folder as a player would have it, with what this part needs.
function New-PartFolder($part) {
  $what = $part.Split("+")[0]
  $d = "$build\rt-$tag$part"
  if (Test-Path $d) { Remove-Item $d -Recurse -Force }
  New-Item -ItemType Directory "$d\plugins", "$d\scripts\lib", "$d\local" | Out-Null
  Copy-Item "$build\test.exe", "$build\vise_core.dll" $d

  $plugins = @($luau)
  $scripts = @()
  if ($what -notin "alone", "nofilealone") { $plugins += "$dist\plugins\!!!CanvasAPI.asi", "$dist\plugins\CanvasAPI.asi" }
  if ($what -notin "demo", "nofilealone") { $plugins += "$build\Demo.asi" }
  if ($what -in "nofile", "nofilealone") { $plugins += "$build\Simple.asi"; $scripts += "$root\demo\simple.luau" }
  if ($what -eq "arrival") { $plugins += "$build\Simple.asi" }
  if ($what -in "capture", "panels", "stress") { $plugins += "$build\PlainHud.asi" }
  if ($what -in "demo", "cost") { $scripts += Get-ChildItem "$root\demo\*.luau" | ForEach-Object FullName }
  if ($part.Contains("+")) { $plugins += $hubs[$part.Split("+")[1]] }
  Copy-Item -LiteralPath $plugins "$d\plugins"
  if ($scripts) { Copy-Item -LiteralPath $scripts "$d\scripts" }
  if ($what -ne "nofilealone") { Copy-Item "$root\client\canvasapi.luau" "$d\scripts\lib" }
  $d
}

$before = $env:LOCALAPPDATA
$runs = foreach ($part in $parts) {
  $d = New-PartFolder $part
  $env:LOCALAPPDATA = "$d\local" # nothing is written outside the folder
  $process = Start-Process "$d\test.exe" $part.Split("+")[0] -WorkingDirectory $d -PassThru -WindowStyle Hidden `
    -RedirectStandardOutput "$d\out.txt" -RedirectStandardError "$d\err.txt"
  $null = $process.Handle # or the exit code is lost
  $env:LOCALAPPDATA = $before
  [pscustomobject]@{ Part = $part; Folder = $d; Process = $process }
}
$runs.Process | Wait-Process -Timeout 50 -ErrorAction SilentlyContinue

$bad = 0
foreach ($run in $runs) {
  if (-not $run.Process.HasExited) { $run.Process.Kill(); $run.Process.WaitForExit(); "timed out" }
  "== $($run.Part)  exit $($run.Process.ExitCode)"
  if ($run.Process.ExitCode -ne 0) { $bad++ }
  Get-Content "$($run.Folder)\out.txt", "$($run.Folder)\err.txt"
}
"failed parts: $bad"
exit $bad
