# Builds the desktop simulator (needs g++ on PATH and the Adafruit GFX library).
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$gfx = Join-Path $env:USERPROFILE "Documents\Arduino\libraries\Adafruit_GFX_Library\src"
New-Item -ItemType Directory -Force (Join-Path $root "build") | Out-Null
g++ -std=gnu++17 -O2 -w -DARDUINO=10800 -DFLIGHTAGOTCHI_SIM `
  -I (Join-Path $PSScriptRoot "include") -I $gfx -I (Join-Path $root "firmware\flight_tracker") `
  (Join-Path $PSScriptRoot "sim_main.cpp") (Join-Path $gfx "Adafruit_GFX.cpp") `
  -o (Join-Path $root "build\sim.exe")
if ($LASTEXITCODE -eq 0) { "built build\sim.exe" }
