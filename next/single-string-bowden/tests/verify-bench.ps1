param([switch]$BuildEsp32)
$ErrorActionPreference='Stop'
$taskRoot=Split-Path -Parent $PSScriptRoot
& (Join-Path $PSScriptRoot 'test-bench-controller.ps1')
if($LASTEXITCODE -ne 0){throw 'Bench controller checks failed'}
Push-Location $taskRoot
try {
  & node --test web/tests/bench.test.cjs
  if($LASTEXITCODE -ne 0){throw 'Bench website checks failed'}
} finally {Pop-Location}
if($BuildEsp32){& (Join-Path $taskRoot 'tools\guitar.ps1') Build}
