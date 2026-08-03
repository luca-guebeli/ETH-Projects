param(
  [int]$Port = 61234,
  [int]$SwdKhz = 3300,
  [int]$AccessPort = 1,
  [string]$FsblElf = ""
)

$ErrorActionPreference = "Stop"

if (-not $FsblElf) {
  $runRoot = Join-Path $env:USERPROFILE ".stm32cubeaistudio\workspace\KWS_MLonMCU_N6\.ai\run"
  $FsblElf = Get-ChildItem -Path $runRoot -Recurse -Filter "*_FSBL.elf" -ErrorAction SilentlyContinue |
    Sort-Object LastWriteTime -Descending |
    Select-Object -First 1 -ExpandProperty FullName
}

$gdbServer = Get-ChildItem -Path "C:\ST\STM32CubeIDE_2.0.0\STM32CubeIDE\plugins" -Recurse -Filter "ST-LINK_gdbserver.exe" |
  Sort-Object FullName -Descending |
  Select-Object -First 1 -ExpandProperty FullName

$gdb = Get-ChildItem -Path "C:\ST\STM32CubeIDE_2.0.0\STM32CubeIDE\plugins" -Recurse -Filter "arm-none-eabi-gdb.exe" |
  Sort-Object FullName -Descending |
  Select-Object -First 1 -ExpandProperty FullName

if (-not (Test-Path -LiteralPath $FsblElf)) {
  throw "FSBL ELF not found. Run at least one successful CubeAI Studio N6 target run first, or pass -FsblElf."
}
if (-not $gdbServer) {
  throw "ST-LINK_gdbserver.exe was not found."
}
if (-not $gdb) {
  throw "arm-none-eabi-gdb.exe was not found."
}

$gdbCmd = Join-Path $env:TEMP "start_n6_fsbl.gdb"
@"
set confirm off
set pagination off
target remote :$Port
monitor reset
load
detach
quit
"@ | Set-Content -LiteralPath $gdbCmd -Encoding ASCII

Write-Host "Starting N6 app through RAM-loaded FSBL..."
Write-Host "FSBL      : $FsblElf"
Write-Host "GDB server: $gdbServer"
Write-Host "GDB       : $gdb"
Write-Host ""
Write-Host "Use BOOT0=0, BOOT1=1 for this debug/FSBL-start step."

$serverArgs = @(
  "-p", "$Port",
  "-l", "1",
  "-d",
  "-m", "$AccessPort",
  "--frequency", "$SwdKhz",
  "-cp", "C:\ST\STM32CubeProgrammer\bin"
)

$serverLog = Join-Path $env:TEMP "start_n6_fsbl_gdbserver.log"
$serverErr = Join-Path $env:TEMP "start_n6_fsbl_gdbserver.err"
Remove-Item -LiteralPath $serverLog, $serverErr -ErrorAction SilentlyContinue

$server = Start-Process `
  -FilePath $gdbServer `
  -ArgumentList $serverArgs `
  -RedirectStandardOutput $serverLog `
  -RedirectStandardError $serverErr `
  -PassThru `
  -WindowStyle Hidden

Start-Sleep -Seconds 4
if ($server.HasExited) {
  Write-Host "ST-LINK GDB server exited before GDB connected. Server log:"
  Get-Content -LiteralPath $serverLog -ErrorAction SilentlyContinue | Select-Object -Last 80
  Get-Content -LiteralPath $serverErr -ErrorAction SilentlyContinue | Select-Object -Last 80
  throw "ST-LINK GDB server failed to start."
}

try {
  & $gdb -q $FsblElf -x $gdbCmd
  if ($LASTEXITCODE -ne 0) {
    throw "GDB failed with exit code $LASTEXITCODE."
  }
} catch {
  Write-Host "ST-LINK GDB server log:"
  Get-Content -LiteralPath $serverLog -ErrorAction SilentlyContinue | Select-Object -Last 120
  Get-Content -LiteralPath $serverErr -ErrorAction SilentlyContinue | Select-Object -Last 120
  throw
} finally {
  if (-not $server.HasExited) {
    Stop-Process -Id $server.Id -Force
  }
}

Write-Host "FSBL was loaded and detached. Open/read COM4 at 115200 without pressing RESET."

