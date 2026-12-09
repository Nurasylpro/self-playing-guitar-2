param(
  [string]$Cxx = 'g++',
  [string]$ArduinoCli = '',
  [switch]$SkipEsp32
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$buildRoot = Join-Path $projectRoot 'work\verification'
New-Item -ItemType Directory -Path $buildRoot -Force | Out-Null
$firmware = Join-Path $projectRoot 'firmware\guitar_robot'
# The retired ISR harness cannot validate the FastAccelStepper hardware backend.
if((Get-Content -LiteralPath (Join-Path $firmware 'pulse_engine.cpp') -Raw).Contains('<FasTimed.h>')){
  & (Join-Path $PSScriptRoot 'main_motion.ps1') -Cxx $Cxx
  & (Join-Path $PSScriptRoot 'motor_diagnostic.ps1') -Cxx $Cxx
  if(!$SkipEsp32){& (Join-Path $projectRoot 'tools\guitar.ps1') Build}
  return
}
$nativeExe = Join-Path $buildRoot 'firmware_test.exe'
$mathExe = Join-Path $buildRoot 'motion_test.exe'
$servoExe = Join-Path $buildRoot 'servo_test.exe'
$cruiseExe = Join-Path $buildRoot 'cruise_test.exe'

& $Cxx -std=c++17 -O2 -Wall -Wextra -I (Join-Path $PSScriptRoot 'stubs') -I $firmware (Join-Path $PSScriptRoot 'firmware_test.cpp') (Join-Path $firmware 'pulse_engine.cpp') -o $nativeExe
if ($LASTEXITCODE -ne 0) { throw 'Firmware simulation compilation failed' }
& $Cxx -std=c++17 -O2 -Wall -Wextra (Join-Path $PSScriptRoot 'motion_test.cpp') -o $mathExe
if ($LASTEXITCODE -ne 0) { throw 'Motion math compilation failed' }
& $Cxx -std=c++17 -O2 -Wall -Wextra (Join-Path $PSScriptRoot 'cruise_test.cpp') -o $cruiseExe
if ($LASTEXITCODE -ne 0) { throw 'Smooth cruise compilation failed' }
& $Cxx -std=c++17 -O2 -Wall -Wextra -I (Join-Path $PSScriptRoot 'stubs') (Join-Path $PSScriptRoot 'servo_test.cpp') -o $servoExe
if ($LASTEXITCODE -ne 0) { throw 'Servo test compilation failed' }
& $servoExe
if ($LASTEXITCODE -ne 0) { throw 'Servo checks failed' }
& $mathExe
if ($LASTEXITCODE -ne 0) { throw 'Motion profile checks failed' }
& $cruiseExe
if ($LASTEXITCODE -ne 0) { throw 'Smooth cruise checks failed' }
foreach ($case in @('migration','modern_storage','homing_faults','protocol','synchronization','manual_calibration','stop','encoder','queue_limits','endstop_directions','servo_fast','playback','adaptive_spacing','note_articulation','fractional_beats','rhythm_regression','birthday_rhythm','encoder_song_regression','rhythm_limits','encoder_hard_stop','encoder_transient_lag','encoder_persistent_lag','encoder_settled_lag','encoder_emergency_lag')) {
  $result = & $nativeExe $case
  if ($LASTEXITCODE -ne 0) { throw "Firmware scenario failed: $case" }
  $result | Select-Object -Last 1 | Write-Output
}
& node (Join-Path $PSScriptRoot 'web_test.mjs') $nativeExe
if ($LASTEXITCODE -ne 0) { throw 'Website checks failed' }
& node (Join-Path $PSScriptRoot 'fret_test.mjs')
if ($LASTEXITCODE -ne 0) { throw 'Microphone fret-test checks failed' }
& node (Join-Path $PSScriptRoot 'page_startup.mjs')
if ($LASTEXITCODE -ne 0) { throw 'Page startup checks failed' }
& node (Join-Path $PSScriptRoot 'song_monitor.mjs')
if ($LASTEXITCODE -ne 0) { throw 'Playback microphone checks failed' }
& node (Join-Path $PSScriptRoot 'press_defaults.mjs')
if ($LASTEXITCODE -ne 0) { throw 'Press default preview/apply checks failed' }
& (Join-Path $PSScriptRoot 'cli_workflow.ps1')

if (!$SkipEsp32) {
  if (!$ArduinoCli) {
    $installed = Get-Command arduino-cli -ErrorAction SilentlyContinue
    if ($installed) { $ArduinoCli = $installed.Source }
    else { $ArduinoCli = Join-Path $env:ProgramFiles 'Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe' }
  }
  if (!(Test-Path -LiteralPath $ArduinoCli)) { throw 'Set -ArduinoCli to your installed arduino-cli.exe' }
  & $ArduinoCli compile --fqbn esp32:esp32:esp32 --build-path (Join-Path $buildRoot 'esp32') $firmware
  if ($LASTEXITCODE -ne 0) { throw 'ESP32 build failed' }
}

& (Join-Path $PSScriptRoot 'motor_diagnostic.ps1') -Cxx $Cxx

