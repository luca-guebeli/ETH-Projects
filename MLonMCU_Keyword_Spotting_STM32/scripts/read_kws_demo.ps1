param(
  [string]$Port = "COM4",
  [int]$Baud = 115200,
  [string]$CsvPath = "",
  [switch]$ShowRejects,
  [switch]$ShowRaw
)

$ErrorActionPreference = "Stop"

$ProjectRoot = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($CsvPath)) {
  $stamp = Get-Date -Format "yyyyMMdd_HHmmss"
  $CsvPath = Join-Path $ProjectRoot "results\live_logs\u5_kws_demo_$stamp.csv"
}

$CsvDir = Split-Path -Parent $CsvPath
New-Item -ItemType Directory -Force -Path $CsvDir | Out-Null

function ConvertTo-CsvField([string]$Value) {
  if ($null -eq $Value) {
    $Value = ""
  }
  return '"' + ($Value -replace '"', '""') + '"'
}

function Add-KwsCsvRow(
  [string]$Kind,
  [string]$Word,
  [string]$Prob,
  [string]$Margin,
  [string]$InputMs,
  [string]$InferenceMs,
  [string]$PostMs,
  [string]$TotalMs,
  [string]$CaptureMs,
  [string]$PreprocessMs,
  [string]$DisplayMs,
  [string]$HopMs,
  [string]$WindowMs,
  [string]$AudioGapMs,
  [string]$RawLine
) {
  $row = @(
    (ConvertTo-CsvField((Get-Date).ToString("o"))),
    (ConvertTo-CsvField($Kind)),
    (ConvertTo-CsvField($Word)),
    (ConvertTo-CsvField($Prob)),
    (ConvertTo-CsvField($Margin)),
    (ConvertTo-CsvField($InputMs)),
    (ConvertTo-CsvField($InferenceMs)),
    (ConvertTo-CsvField($PostMs)),
    (ConvertTo-CsvField($TotalMs)),
    (ConvertTo-CsvField($CaptureMs)),
    (ConvertTo-CsvField($PreprocessMs)),
    (ConvertTo-CsvField($DisplayMs)),
    (ConvertTo-CsvField($HopMs)),
    (ConvertTo-CsvField($WindowMs)),
    (ConvertTo-CsvField($AudioGapMs)),
    (ConvertTo-CsvField($RawLine))
  ) -join ","
  Add-Content -Path $CsvPath -Value $row
}

"timestamp,kind,word,prob,margin,input_ms,inference_ms,post_ms,total_ms,capture_ms,preprocess_ms,display_ms,hop_ms,window_ms,audio_gap_ms,raw_line" |
  Set-Content -Path $CsvPath -Encoding UTF8

$serial = New-Object System.IO.Ports.SerialPort $Port, $Baud, "None", 8, "One"
$serial.ReadTimeout = 1000

try {
  $serial.Open()
  Write-Host "Reading $Port at $Baud baud. Press Ctrl+C to stop."
  Write-Host "CSV log: $CsvPath"

  while ($true) {
    try {
      $line = $serial.ReadLine().Trim()

      if ($line -match '^KWS_ACCEPT event=([0-9]+) word=([^ ]+) prob=([0-9.]+) margin=([0-9.]+)') {
        Add-KwsCsvRow "accept" $matches[2] $matches[3] $matches[4] "" "" "" "" "" "" "" "" "" "" $line
        Write-Host ("ACCEPT {0,-8}  prob={1} margin={2}" -f $matches[2], $matches[3], $matches[4]) -ForegroundColor Green
      } elseif ($line -match '^KWS_REJECT reason=([^ ]+) top=([^ ]+) prob=([0-9.]+) margin=([0-9.]+)') {
        Add-KwsCsvRow ("reject:" + $matches[1]) $matches[2] $matches[3] $matches[4] "" "" "" "" "" "" "" "" "" "" $line
        if ($ShowRejects) {
          Write-Host ("reject {0,-10} top={1,-8} prob={2} margin={3}" -f $matches[1], $matches[2], $matches[3], $matches[4]) -ForegroundColor DarkGray
        }
      } elseif ($line -match '^KWS_TIMING input_ms=([0-9]+) inference_ms=([0-9]+) post_ms=([0-9]+) total_ms=([0-9]+)') {
        $inputMs = $matches[1]
        $inferenceMs = $matches[2]
        $postMs = $matches[3]
        $totalMs = $matches[4]
        $captureMs = ""
        $preprocessMs = ""
        $displayMs = ""
        $hopMs = ""
        $windowMs = ""
        $audioGapMs = ""
        if ($line -match 'capture_ms=([0-9]+)') { $captureMs = $matches[1] }
        if ($line -match 'preprocess_ms=([0-9]+)') { $preprocessMs = $matches[1] }
        if ($line -match 'display_ms=([0-9]+)') { $displayMs = $matches[1] }
        if ($line -match 'hop_ms=([0-9]+)') { $hopMs = $matches[1] }
        if ($line -match 'window_ms=([0-9]+)') { $windowMs = $matches[1] }
        if ($line -match 'audio_gap_ms=([0-9]+)') { $audioGapMs = $matches[1] }
        Add-KwsCsvRow "timing" "" "" "" $inputMs $inferenceMs $postMs $totalMs $captureMs $preprocessMs $displayMs $hopMs $windowMs $audioGapMs $line
        if ($captureMs -ne "") {
          if ($hopMs -ne "") {
            Write-Host ("timing prep={0} ms infer={1} ms total={2} ms capture={3} ms hop={4} ms gap={5} ms display={6} ms" -f $preprocessMs, $inferenceMs, $totalMs, $captureMs, $hopMs, $audioGapMs, $displayMs) -ForegroundColor Cyan
          } else {
            Write-Host ("timing prep={0} ms infer={1} ms total={2} ms capture={3} ms display={4} ms" -f $preprocessMs, $inferenceMs, $totalMs, $captureMs, $displayMs) -ForegroundColor Cyan
          }
        } else {
          Write-Host ("timing input={0} ms inference={1} ms total={2} ms" -f $inputMs, $inferenceMs, $totalMs) -ForegroundColor Cyan
        }
      } elseif ($line -match '^KWS_NET ') {
        Add-KwsCsvRow "network" "" "" "" "" "" "" "" "" "" "" "" "" "" $line
        if ($ShowRaw) {
          Write-Host $line -ForegroundColor DarkCyan
        }
      } elseif ($line -match '^KWS_RAW ') {
        Add-KwsCsvRow "raw" "" "" "" "" "" "" "" "" "" "" "" "" "" $line
        if ($ShowRaw) {
          Write-Host $line -ForegroundColor Gray
        }
      } else {
        Add-KwsCsvRow "other" "" "" "" "" "" "" "" "" "" "" "" "" "" $line
        if ($ShowRaw) {
          Write-Host $line
        }
      }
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
