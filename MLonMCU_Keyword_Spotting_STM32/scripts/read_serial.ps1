param(
  [string]$Port = "COM4",
  [int]$Baud = 115200
)

$ErrorActionPreference = "Stop"

$serial = New-Object System.IO.Ports.SerialPort $Port, $Baud, "None", 8, "One"
$serial.ReadTimeout = 1000

try {
  $serial.Open()
  Write-Host "Reading $Port at $Baud baud. Press Ctrl+C to stop."

  while ($true) {
    try {
      $line = $serial.ReadLine()
      Write-Host $line
    } catch [System.TimeoutException] {
      # Keep waiting so the script can be started before the board prints.
    }
  }
} catch {
  Write-Host "Could not open $Port. Close CubeIDE/CubeAI serial monitors or check Device Manager for the correct COM port."
  throw
} finally {
  if ($serial.IsOpen) {
    $serial.Close()
  }
}
