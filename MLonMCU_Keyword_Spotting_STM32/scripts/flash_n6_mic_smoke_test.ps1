param(
  [int]$SwdKhz = 4000
)

$ErrorActionPreference = "Stop"

$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$projectRoot = Split-Path -Parent $scriptDir

$programmerCandidates = @(
  "C:\ST\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe",
  "C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe"
)

$loaderCandidates = @(
  "C:\ST\STM32CubeProgrammer\bin\ExternalLoader\MX25UM51245G_STM32N6570-NUCLEO.stldr",
  "C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin\ExternalLoader\MX25UM51245G_STM32N6570-NUCLEO.stldr"
)

$programmer = $programmerCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
$loader = $loaderCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
$bin = Join-Path $projectRoot "workspace\KWS_MLonMCU_N6\STM32CubeIDE\Appli\Debug\KWS_MLonMCU_N6_Appli.bin"

if (-not $programmer) {
  throw "STM32_Programmer_CLI.exe was not found."
}
if (-not $loader) {
  throw "N6 external flash loader was not found."
}
if (-not (Test-Path -LiteralPath $bin)) {
  throw "Build output not found: $bin"
}

Write-Host "Flashing N6 Appli binary without starting a GDB debug session..."
Write-Host "Programmer: $programmer"
Write-Host "Loader    : $loader"
Write-Host "Binary    : $bin"
Write-Host ""
Write-Host "Before flashing: set BOOT0=0 and BOOT1=1, then power-cycle/reset the board."
Write-Host "After flashing: set BOOT0=0 and BOOT1=0, then power-cycle/reset to run the app."
Write-Host ""

& $programmer `
  -c port=SWD mode=UR reset=HWrst freq=$SwdKhz `
  -el $loader `
  -d $bin 0x70100400 `
  -v

if ($LASTEXITCODE -ne 0) {
  throw "STM32CubeProgrammer failed with exit code $LASTEXITCODE."
}

Write-Host "Flash verified. Press the N6 RESET button or power-cycle the board, then open the ST-LINK virtual COM port at 115200 baud."
