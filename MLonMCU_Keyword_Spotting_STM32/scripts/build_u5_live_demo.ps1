param(
  [string]$Configuration = "Debug"
)

$ErrorActionPreference = "Stop"

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$Workspace = Join-Path $ProjectRoot "workspace"
$ProjectPath = Join-Path $Workspace "KWS_MLonMCU_U5\STM32CubeIDE"
$CubeIDE = "C:\ST\STM32CubeIDE_2.0.0\STM32CubeIDE\stm32cubeidec.exe"

if (!(Test-Path $CubeIDE)) {
  throw "STM32CubeIDE headless executable not found: $CubeIDE"
}

Write-Host "Building U5 live demo ($Configuration)..."
Write-Host "Project: $ProjectPath"

& $CubeIDE `
  --launcher.suppressErrors `
  -nosplash `
  -application org.eclipse.cdt.managedbuilder.core.headlessbuild `
  -data $Workspace `
  -import $ProjectPath `
  -cleanBuild "KWS_MLonMCU_U5/$Configuration"

if ($LASTEXITCODE -ne 0) {
  throw "STM32CubeIDE build failed with exit code $LASTEXITCODE."
}

Write-Host "Build complete."
