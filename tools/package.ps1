# Makes the release archive dist\Fallout3Classic-<version>.zip from what tools\deploy.ps1 built:
# the plugin, its ini, the esp, the HUD file and the mod's own textures, laid out as the game's
# Data folder, with the README. Nothing is uploaded. Run tools\deploy.ps1 first (it builds everything).
# Refuses to pack anything that is not on the list below: no game files, no FOSE files, no other
# people's packs (isometric_skins), no test autoexec.
# -NV packs the New Vegas build, Fallout New Vegas Classic (tools\deploy.ps1 -NV first; it is also the Tale of Two
# Wastelands build): dist\FalloutNewVegasClassic-<version>.zip and its add-ons, with the ini files renamed for it.
param([string]$Version = "0.1.6.4", [switch]$NV)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$stage = Join-Path $root "dist\stage"
# A file just packed can still be held for a moment (a virus scan of the new dll): try again before giving up.
function Clear-Stage { foreach ($i in 1..10) { try { Remove-Item $stage -Recurse -Force; return } catch { Start-Sleep -Milliseconds 500 } }; throw "could not clear $stage" }
Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue
$se = if ($NV) { "NVSE" } else { "FOSE" }
$name = if ($NV) { "FalloutNewVegasClassic" } else { "Fallout3Classic" }
$mod = if ($NV) { "Fallout New Vegas Classic" } else { "Fallout 3 Classic" }
# An ini from plugin\, as it is for Fallout 3, renamed for New Vegas (tools\nv_text.ps1).
function Copy-Ini([string]$file, [string]$to) {
    if ($NV) { & (Join-Path $PSScriptRoot "nv_text.ps1") (Join-Path $root "plugin\$file") | Set-Content (Join-Path $to $file) -NoNewline -Encoding ascii }
    else { Copy-Item (Join-Path $root "plugin\$file") $to }
}
$plugins = Join-Path $stage "Data\$se\Plugins"
New-Item -ItemType Directory -Force $plugins | Out-Null
Copy-Item (Join-Path $root "plugin\build\Release\$(if ($NV) { 'isometric_nv.dll' } else { 'isometric.dll' })") $plugins
Copy-Ini "isometric.ini" $plugins
Copy-Item (Join-Path $root "$(if ($NV) { 'esp_build_nv' } else { 'esp_build' })\Isometric.esp") (Join-Path $stage "Data")
if (-not $NV) {
    New-Item -ItemType Directory -Force (Join-Path $stage "Data\FO3MCM\Mods") | Out-Null
    Copy-Item (Join-Path $root "plugin\FO3MCM\FalloutClassic.json") (Join-Path $stage "Data\FO3MCM\Mods")
}
Copy-Item (Join-Path $root "$(if ($NV) { 'menus_build_nv' } else { 'menus_build' })\*") (Join-Path $stage "Data") -Recurse
Copy-Item (Join-Path $root $(if ($NV) { "README_NV.md" } else { "README.md" })) (Join-Path $stage "README.txt")

# The check: every file is one this mod makes, and the ini is the one a player should get.
$allowed = '^(README\.txt|Data\\Isometric\.esp|Data\\FOSE\\Plugins\\isometric\.(dll|ini)|Data\\NVSE\\Plugins\\isometric(_nv\.dll|\.ini)|Data\\FO3MCM\\Mods\\FalloutClassic\.json|Data\\menus\\.+\.xml|Data\\textures\\interface\\isometric\\[a-z_]+\.(dds|cur))$'
$files = Get-ChildItem $stage -Recurse -File | ForEach-Object { $_.FullName.Substring($stage.Length + 1) }
$stray = $files | Where-Object { $_ -notmatch $allowed }
if ($stray) { throw "not packing, files that are not the mod's own: $($stray -join ', ')" }
if (($files | Where-Object { $_ -like 'Data\menus\*' }).Count -ne 2) { throw "expected 2 menu files (the HUD and the Pip-Boy page buttons; the plugin places the pages)" }
if (-not (Select-String -Path (Join-Path $plugins "isometric.ini") -Pattern '^Enabled=1$' -Quiet)) { throw "the ini does not have Enabled=1" }

$zip = Join-Path $root "dist\$name-$Version.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $zip
Clear-Stage
"{0}: {1} files, {2:N0} KB" -f $zip, $files.Count, ((Get-Item $zip).Length / 1KB)

# The optional Fallout 1-style interface, its own archive: only its pictures (tools\build_menus.py draws
# them), in a folder of their own, so it overwrites nothing and deleting the folder takes it out.
New-Item -ItemType Directory -Force (Join-Path $stage "Data") | Out-Null
Copy-Item (Join-Path $root "menus_build_classic\*") (Join-Path $stage "Data") -Recurse
Set-Content (Join-Path $stage "README - Fallout 1-style interface.txt") @"
$mod - Fallout 1-style interface (optional add-on), for version $Version or later

Metal panels in the manner of Fallout 1's interface for the top-down view: the bottom bar (message log,
weapon, health, action point lights) in a riveted metal panel with raised buttons and red lamps, the
aimed-shot panel in a metal screen, and a bezel with instrument panels round the talking heads. The
layout and everything the bar does are the same as without it. All of it is drawn for this mod; nothing
is taken from Fallout 1.

Install: copy the Data folder over the game's Data folder (or install the archive with your mod manager),
after the main mod. It only adds pictures, in Data\textures\interface\isometric\classic, and replaces
no file.

Remove: delete the folder Data\textures\interface\isometric\classic (or untick it in your mod
manager). The plain bar comes back at the next start.
"@
$files = Get-ChildItem $stage -Recurse -File | ForEach-Object { $_.FullName.Substring($stage.Length + 1) }
$stray = $files | Where-Object { $_ -notmatch '^(README - Fallout 1-style interface\.txt|Data\\textures\\interface\\isometric\\classic\\[a-z_]+\.dds)$' }
if ($stray) { throw "not packing, files that are not the add-on's own: $($stray -join ', ')" }
$zip = Join-Path $root "dist\$name-Fallout1Interface-$Version.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $zip
Clear-Stage
"{0}: {1} files, {2:N0} KB" -f $zip, $files.Count, ((Get-Item $zip).Length / 1KB)

# The optional isometric camera, its own archive: one small ini that gives back the square view of 0.1 to
# 0.1.4 while it is there. (The trimetric add-on of 0.1.3 and 0.1.4 is not packed: trimetric is the default.)
New-Item -ItemType Directory -Force (Join-Path $stage "Data\$se\Plugins") | Out-Null
Copy-Ini "isometric_square.ini" (Join-Path $stage "Data\$se\Plugins")
$readme = @"
$mod - isometric camera (optional add-on), for version $Version or later

Since 0.1.5 the view uses Fallout 1 and 2's own trimetric angle (turned 30 degrees, tilted 25.66). This
add-on gives back the square isometric view of versions 0.1 to 0.1.4: turned 45 degrees, square to the
buildings. Left and Right arrow still turn the view a quarter.

Install: copy the Data folder over the game's Data folder (or install the archive with your mod manager),
after the main mod. It only adds Data\$se\Plugins\isometric_square.ini and replaces no file.

Remove: delete Data\$se\Plugins\isometric_square.ini (or untick it in your mod manager). The trimetric
view comes back at the next start. (The same without the add-on: View=Isometric in isometric.ini.)
"@
# New Vegas never had the square view as its default
if ($NV) { $readme = $readme -replace "Since 0\.1\.5 the view", "The view" -replace "gives back the square isometric view of versions 0\.1 to 0\.1\.4", "gives a square isometric view instead" }
Set-Content (Join-Path $stage "README - Isometric camera.txt") $readme
$files = Get-ChildItem $stage -Recurse -File | ForEach-Object { $_.FullName.Substring($stage.Length + 1) }
$stray = $files | Where-Object { $_ -notmatch "^(README - Isometric camera\.txt|Data\\$se\\Plugins\\isometric_square\.ini)$" }
if ($stray -or $files.Count -ne 2) { throw "not packing the isometric camera add-on: $($files -join ', ')" }
$zip = Join-Path $root "dist\$name-IsometricCamera-$Version.zip"
Remove-Item $zip -ErrorAction SilentlyContinue
Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $zip
Clear-Stage
"{0}: {1} files, {2:N0} KB" -f $zip, $files.Count, ((Get-Item $zip).Length / 1KB)
