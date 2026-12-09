# No real CLI, USB port, upload, or guitar motion: exercise the command wrapper with a mock CLI.
$ErrorActionPreference='Stop'
$savedArduinoData=$env:ARDUINO_DIRECTORIES_DATA
$savedSketchbook=$env:ARDUINO_DIRECTORIES_USER
$savedNativeExitCode=$global:LASTEXITCODE
$projectRoot=Split-Path -Parent $PSScriptRoot
$root=Join-Path $projectRoot 'work\cli-workflow-test'
New-Item -ItemType Directory -Path (Join-Path $root 'tools') -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $root 'firmware\guitar_robot') -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $root 'arduino-data') -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $projectRoot 'tools\guitar.ps1') -Destination (Join-Path $root 'tools\guitar.ps1') -Force
$source=Join-Path $root 'firmware\guitar_robot\guitar_robot.ino'
'void setup() {} void loop() {}' | Set-Content -LiteralPath $source
$mock=Join-Path $root 'mock-cli.ps1'
@'
$args | ConvertTo-Json -Compress | Add-Content -LiteralPath $env:GUITAR_CLI_TEST_LOG
if($args[0] -eq 'compile'){
  if($env:GUITAR_CLI_TEST_FAIL -eq '1'){exit 9}
  $at=[Array]::IndexOf($args,'--build-path');$folder=$args[$at+1]
  New-Item -ItemType Directory -Path $folder -Force | Out-Null
  'mock binary' | Set-Content -LiteralPath (Join-Path $folder 'guitar_robot.ino.bin')
}
exit 0
'@ | Set-Content -LiteralPath $mock
$env:GUITAR_CLI_TEST_LOG=Join-Path $root 'calls.jsonl'
$env:GUITAR_CLI_TEST_FAIL='0'
'' | Set-Content -LiteralPath $env:GUITAR_CLI_TEST_LOG
$script=Join-Path $root 'tools\guitar.ps1'
$data=Join-Path $root 'arduino-data'
function Check([bool]$condition,[string]$reason){if(!$condition){throw $reason}}
function Reject([scriptblock]$action){$failed=$false;try{& $action}catch{$failed=$true};Check $failed 'Expected refusal did not occur'}
try{
  & $script Build -ArduinoCli $mock -ArduinoData $data
  $calls=@(Get-Content -LiteralPath $env:GUITAR_CLI_TEST_LOG | Where-Object {$_})
  Check ($calls.Count -eq 1) 'Build invoked an unexpected second command'
  Check ($calls[0] -match 'EraseFlash=none') 'Full erase was not disabled'
  Reject {& $script Upload -SkipBuild -ArduinoCli $mock -ArduinoData $data}
  & $script Upload -Port COM3 -ArduinoCli $mock -ArduinoData $data
  $calls=@(Get-Content -LiteralPath $env:GUITAR_CLI_TEST_LOG | Where-Object {$_})
  Check ($calls.Count -eq 2 -and $calls[-1] -match 'upload') 'Normal Upload recompiled unchanged source'
  & $script Upload -Port COM3 -SkipBuild -ArduinoCli $mock -ArduinoData $data
  $calls=@(Get-Content -LiteralPath $env:GUITAR_CLI_TEST_LOG | Where-Object {$_})
  Check ($calls.Count -eq 3 -and $calls[-1] -match 'upload') 'SkipBuild did not use the verified binary directly'
  'changed source' | Add-Content -LiteralPath $source
  Reject {& $script Upload -Port COM3 -SkipBuild -ArduinoCli $mock -ArduinoData $data}
  Check (@(Get-Content -LiteralPath $env:GUITAR_CLI_TEST_LOG | Where-Object {$_}).Count -eq 3) 'Stale firmware reached upload'
  & $script Upload -Port COM3 -ArduinoCli $mock -ArduinoData $data
  $calls=@(Get-Content -LiteralPath $env:GUITAR_CLI_TEST_LOG | Where-Object {$_})
  Check ($calls.Count -eq 5 -and $calls[-2] -match 'compile' -and $calls[-1] -match 'upload') 'Changed source was not rebuilt before normal Upload'
  'tampered' | Add-Content -LiteralPath (Join-Path $root 'work\cli-build\guitar_robot.ino.bin')
  Reject {& $script Upload -Port COM3 -SkipBuild -ArduinoCli $mock -ArduinoData $data}
  $env:GUITAR_CLI_TEST_FAIL='1'
  Reject {& $script Upload -Port COM3 -ArduinoCli $mock -ArduinoData $data}
  $calls=@(Get-Content -LiteralPath $env:GUITAR_CLI_TEST_LOG | Where-Object {$_})
  Check (($calls | Where-Object {$_ -match '"upload"'}).Count -eq 3) 'A failed compile or tampered binary reached upload'
  Write-Output 'PASS CLI build/upload separation, disabled full erase, explicit port, cached binary validation, stale source refusal, and failed-build protection (mock only)'
}finally{
  $env:ARDUINO_DIRECTORIES_DATA=$savedArduinoData
  $env:ARDUINO_DIRECTORIES_USER=$savedSketchbook
  $global:LASTEXITCODE=$savedNativeExitCode
  Remove-Item Env:GUITAR_CLI_TEST_LOG -ErrorAction SilentlyContinue
  Remove-Item Env:GUITAR_CLI_TEST_FAIL -ErrorAction SilentlyContinue
}
