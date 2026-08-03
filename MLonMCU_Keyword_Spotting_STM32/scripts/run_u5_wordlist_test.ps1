param(
  [string]$Port = "COM4",
  [int]$Baud = 115200,
  [int]$MaxAttemptsPerWord = 2,
  [int]$AttemptSeconds = 4,
  [string]$CsvPath = ""
)

$ErrorActionPreference = "Stop"

$ProjectRoot = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($CsvPath)) {
  $stamp = Get-Date -Format "yyyyMMdd_HHmmss"
  $CsvPath = Join-Path $ProjectRoot "results\live_logs\u5_wordlist_test_$stamp.csv"
}

$CsvDir = Split-Path -Parent $CsvPath
New-Item -ItemType Directory -Force -Path $CsvDir | Out-Null

$Words = @(
  "yes", "no", "up", "down", "left", "right", "on", "off", "stop", "go",
  "zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine",
  "bed", "bird", "cat", "dog", "happy", "house", "marvin", "sheila", "tree", "wow",
  "backward", "forward", "follow", "learn", "visual"
)

function ConvertTo-CsvField([string]$Value) {
  if ($null -eq $Value) {
    $Value = ""
  }
  return '"' + ($Value -replace '"', '""') + '"'
}

function Add-TestRow(
  [int]$Index,
  [string]$Expected,
  [string]$Actual,
  [string]$Result,
  [string]$Prob,
  [string]$Margin,
  [int]$Attempt,
  [string]$InputMs,
  [string]$InferenceMs,
  [string]$TotalMs,
  [string]$CaptureMs,
  [string]$DisplayMs,
  [string]$HopMs,
  [string]$AudioGapMs,
  [string]$RawLine
) {
  $row = @(
    (ConvertTo-CsvField((Get-Date).ToString("o"))),
    (ConvertTo-CsvField($Index.ToString())),
    (ConvertTo-CsvField($Expected)),
    (ConvertTo-CsvField($Actual)),
    (ConvertTo-CsvField($Result)),
    (ConvertTo-CsvField($Prob)),
    (ConvertTo-CsvField($Margin)),
    (ConvertTo-CsvField($Attempt.ToString())),
    (ConvertTo-CsvField($InputMs)),
    (ConvertTo-CsvField($InferenceMs)),
    (ConvertTo-CsvField($TotalMs)),
    (ConvertTo-CsvField($CaptureMs)),
    (ConvertTo-CsvField($DisplayMs)),
    (ConvertTo-CsvField($HopMs)),
    (ConvertTo-CsvField($AudioGapMs)),
    (ConvertTo-CsvField($RawLine))
  ) -join ","
  Add-Content -Path $CsvPath -Value $row
}

"timestamp,index,expected,actual,result,prob,margin,attempt,input_ms,inference_ms,total_ms,capture_ms,display_ms,hop_ms,audio_gap_ms,raw_line" |
  Set-Content -Path $CsvPath -Encoding UTF8

$serial = New-Object System.IO.Ports.SerialPort $Port, $Baud, "None", 8, "One"
$serial.ReadTimeout = 1000

$index = 0
$attempt = 0
$waitingForWord = $false
$pendingResult = $null
$passCount = 0
$wrongCount = 0
$missCount = 0
$lastExpected = ""
$nextAttemptAt = Get-Date

function Print-Prompt {
  param(
    [int]$Index,
    [int]$Attempt,
    [string]$Word
  )

  Write-Host ""
  Write-Host ("[{0}/{1}] Attempt {2}: SAY '{3}' now ({4}s)" -f ($Index + 1), $Words.Count, $Attempt, $Word, $AttemptSeconds) -ForegroundColor Yellow
}

try {
  $serial.Open()
  Write-Host "Guided U5 35-word test on $Port at $Baud baud. Press Ctrl+C to stop."
  Write-Host "CSV log: $CsvPath"
  Write-Host "Wait for the yellow prompt, then speak the word clearly once."
  Write-Host ("Each attempt stays open for {0} seconds. Increase with -AttemptSeconds 6 if needed." -f $AttemptSeconds)

  while ($index -lt $Words.Count) {
    try {
      $line = $serial.ReadLine().Trim()

      if ($line -match '^KWS_ACCEPT event=([0-9]+) word=([^ ]+) prob=([0-9.]+) margin=([0-9.]+)') {
        $actual = $matches[2]
        $prob = $matches[3]
        $margin = $matches[4]

        if ($waitingForWord) {
          $expected = $Words[$index]
          $lastExpected = $expected
          if ($actual -eq $expected) {
            $passCount++
            $result = "pass"
            Write-Host ("PASS  expected={0,-8} actual={1,-8} prob={2} margin={3}" -f $expected, $actual, $prob, $margin) -ForegroundColor Green
          } else {
            $wrongCount++
            $result = "wrong"
            Write-Host ("WRONG expected={0,-8} actual={1,-8} prob={2} margin={3}" -f $expected, $actual, $prob, $margin) -ForegroundColor Red
          }

          $pendingResult = [pscustomobject]@{
            Index = $index + 1
            Expected = $expected
            Actual = $actual
            Result = $result
            Prob = $prob
            Margin = $margin
            Attempt = $attempt
            RawLine = $line
          }

          $index++
          $waitingForWord = $false
          $attempt = 0
        } else {
          Write-Host ("ignored accept actual={0} prob={1} margin={2}" -f $actual, $prob, $margin) -ForegroundColor DarkGray
        }
      } elseif ($line -match '^KWS_TIMING input_ms=([0-9]+) inference_ms=([0-9]+) post_ms=([0-9]+) total_ms=([0-9]+)') {
        $now = Get-Date
        $inputMs = $matches[1]
        $inferenceMs = $matches[2]
        $totalMs = $matches[4]
        $captureMs = ""
        $preprocessMs = ""
        $displayMs = ""
        $hopMs = ""
        $audioGapMs = ""
        if ($line -match 'capture_ms=([0-9]+)') { $captureMs = $matches[1] }
        if ($line -match 'preprocess_ms=([0-9]+)') { $preprocessMs = $matches[1] }
        if ($line -match 'display_ms=([0-9]+)') { $displayMs = $matches[1] }
        if ($line -match 'hop_ms=([0-9]+)') { $hopMs = $matches[1] }
        if ($line -match 'audio_gap_ms=([0-9]+)') { $audioGapMs = $matches[1] }

        if ($pendingResult -ne $null) {
          Add-TestRow $pendingResult.Index $pendingResult.Expected $pendingResult.Actual $pendingResult.Result `
            $pendingResult.Prob $pendingResult.Margin $pendingResult.Attempt $inputMs $inferenceMs $totalMs $captureMs $displayMs $hopMs $audioGapMs $pendingResult.RawLine
          $pendingResult = $null
        }

        if ($captureMs -ne "") {
          if ($hopMs -ne "") {
            Write-Host ("timing prep={0} ms infer={1} ms total={2} ms capture={3} ms hop={4} ms gap={5} ms display={6} ms" -f $preprocessMs, $inferenceMs, $totalMs, $captureMs, $hopMs, $audioGapMs, $displayMs) -ForegroundColor Cyan
          } else {
            Write-Host ("timing prep={0} ms infer={1} ms total={2} ms capture={3} ms display={4} ms" -f $preprocessMs, $inferenceMs, $totalMs, $captureMs, $displayMs) -ForegroundColor Cyan
          }
        } else {
          Write-Host ("timing input={0} ms inference={1} ms total={2} ms" -f $inputMs, $inferenceMs, $totalMs) -ForegroundColor Cyan
        }

        if ($index -ge $Words.Count) {
          break
        }

        if ($waitingForWord -and ($now -lt $nextAttemptAt)) {
          continue
        }

        if ($waitingForWord) {
          if ($attempt -ge $MaxAttemptsPerWord) {
            $expected = $Words[$index]
            $missCount++
            Write-Host ("MISS  expected={0,-8} after {1} attempts" -f $expected, $attempt) -ForegroundColor Magenta
            Add-TestRow ($index + 1) $expected "" "miss" "" "" $attempt $inputMs $inferenceMs $totalMs $captureMs $displayMs $hopMs $audioGapMs "timeout"
            $index++
            $waitingForWord = $false
            $attempt = 0
          }
        }

        if (($index -lt $Words.Count) -and (-not $waitingForWord)) {
          $attempt = 1
          $waitingForWord = $true
          Print-Prompt $index $attempt $Words[$index]
          $nextAttemptAt = (Get-Date).AddSeconds($AttemptSeconds)
        } elseif (($index -lt $Words.Count) -and $waitingForWord) {
          $attempt++
          Print-Prompt $index $attempt $Words[$index]
          $nextAttemptAt = (Get-Date).AddSeconds($AttemptSeconds)
        }
      }
    } catch [System.TimeoutException] {
      # Keep waiting.
    }
  }

  Write-Host ""
  Write-Host "Guided test complete." -ForegroundColor Green
  Write-Host ("PASS={0} WRONG={1} MISS={2} TOTAL={3}" -f $passCount, $wrongCount, $missCount, $Words.Count)
  Write-Host "CSV log: $CsvPath"
} catch {
  Write-Host "Could not open $Port. Close CubeIDE/CubeAI serial monitors or check Device Manager for the correct COM port."
  throw
} finally {
  if ($serial.IsOpen) {
    $serial.Close()
  }
}
