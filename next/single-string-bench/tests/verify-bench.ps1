param([switch]$BuildEsp32)
$ErrorActionPreference='Stop'
$taskRoot=Split-Path -Parent $PSScriptRoot
& (Join-Path $PSScriptRoot 'test-bench-controller.ps1')
if($LASTEXITCODE -ne 0){throw 'Bench controller checks failed'}
Push-Location $taskRoot
try {
  & node --test web/tests/bench.test.cjs
  if($LASTEXITCODE -ne 0){throw 'Bench website checks failed'}
  foreach($taskTest in 'fret_test.mjs','press_defaults.mjs','song_monitor.mjs'){
    & node (Join-Path $PSScriptRoot $taskTest)
    if($LASTEXITCODE -ne 0){throw ('Regression failed: '+$taskTest)}
  }
} finally {Pop-Location}
if($BuildEsp32){& (Join-Path $taskRoot 'tools\guitar.ps1') Build}
