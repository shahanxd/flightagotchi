# Sends commands to the device over USB serial and saves everything it prints.
#   powershell -File tools/serial_cmd.ps1 -Port COM3 -Out shot.txt -Commands "shot" -Until "@END"
param(
  [string]$Port = "COM3",
  [string]$Out = "serial_out.txt",
  [string[]]$Commands = @("shot"),
  [string]$Until = "@END",
  [int]$Wait = 40,
  [int]$Settle = 2
)
$sp = New-Object System.IO.Ports.SerialPort $Port, 115200, None, 8, One
$sp.DtrEnable = $false
$sp.RtsEnable = $false
$sp.ReadBufferSize = 1048576
$sp.Open()
$sb = New-Object System.Text.StringBuilder
try {
  foreach ($c in $Commands) {
    $sp.DiscardInBuffer()
    $sp.WriteLine($c)
    $deadline = (Get-Date).AddSeconds($Wait)
    while ((Get-Date) -lt $deadline) {
      $chunk = $sp.ReadExisting()
      if ($chunk) {
        [void]$sb.Append($chunk)
        if ($Until -and $chunk.Contains($Until)) { break }
      } else { Start-Sleep -Milliseconds 50 }
    }
    Start-Sleep -Seconds $Settle
    [void]$sb.Append($sp.ReadExisting())
  }
} finally {
  $sp.Close()
  [System.IO.File]::WriteAllText($Out, $sb.ToString())
}
