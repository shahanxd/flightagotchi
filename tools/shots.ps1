# Takes a series of device screenshots: each entry is "setup commands;;seconds to wait;;name"
param([string]$Port = "COM3", [string[]]$Scenes)
foreach ($s in $Scenes) {
  $parts = $s -split ';;'
  $cmds = $parts[0] -split '\|'
  $wait = [int]$parts[1]
  $name = $parts[2]
  $sp = New-Object System.IO.Ports.SerialPort $Port, 115200, None, 8, One
  $sp.Open()
  foreach ($c in $cmds) { if ($c) { $sp.WriteLine($c); Start-Sleep -Milliseconds 400 } }
  $sp.Close()
  Start-Sleep -Seconds $wait
  & powershell -ExecutionPolicy Bypass -File "$PSScriptRoot\serial_cmd.ps1" -Port $Port -Out "build\$name.txt" -Commands "shot" -Until "@END" -Wait 40 -Settle 0
  python "$PSScriptRoot\serial_to_png.py" "build\$name.txt" "docs\designs\screen_$name.png"
}
