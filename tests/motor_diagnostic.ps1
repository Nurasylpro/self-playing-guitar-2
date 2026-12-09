param([string]$Cxx='g++')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$destination=Join-Path $root 'work\verification\motor_diagnostic_test.exe'
New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force | Out-Null
& $Cxx -DDIAGNOSTIC_NATIVE -std=c++17 -O2 -Wall -Wextra -I (Join-Path $PSScriptRoot 'stubs') -I (Join-Path $root 'firmware\guitar_robot') (Join-Path $PSScriptRoot 'motor_diagnostic_test.cpp') (Join-Path $root 'firmware\motor_diagnostic\pulse_engine.cpp') -o $destination
if($LASTEXITCODE -ne 0){throw 'Diagnostic simulation compilation failed.'}
foreach($case in @('config','protocol','slide','slide_skip','slide_tolerant','press','press_long','press_skip','encoder','watchdog','stop','switch','slide_reverse','press_reverse')){
  & $destination $case
  if($LASTEXITCODE -ne 0){throw "Diagnostic scenario failed: $case"}
}
$tokens=$null;$errors=$null
[System.Management.Automation.Language.Parser]::ParseFile((Join-Path $root 'tools\motor-test.ps1'),[ref]$tokens,[ref]$errors) | Out-Null
if($errors.Count){throw ($errors | Out-String)}


