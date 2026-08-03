param(
  [string]$Configuration = "Debug",
  [string]$Programmer = "C:\ST\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe"
)

$ErrorActionPreference = "Stop"

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ElfPath = Join-Path $ProjectRoot "workspace\KWS_MLonMCU_U5\STM32CubeIDE\$Configuration\KWS_MLonMCU_U5.elf"

if (!(Test-Path $Programmer)) {
  throw "STM32CubeProgrammer CLI not found: $Programmer"
}
if (!(Test-Path $ElfPath)) {
  throw "U5 ELF not found. Run scripts\build_u5_live_demo.ps1 first. Missing: $ElfPath"
}

Write-Host "Flashing U5 live demo..."
Write-Host "ELF: $ElfPath"

& $Programmer -c port=SWD mode=UR reset=HWrst freq=4000 -w $ElfPath -v -rst

if ($LASTEXITCODE -ne 0) {
  throw "STM32CubeProgrammer failed with exit code $LASTEXITCODE."
}

Write-Host "Flash verified. Open the ST-LINK virtual COM port at 115200 baud."
