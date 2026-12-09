param([string]$Cxx='g++',[string]$Library=(Join-Path $env:USERPROFILE 'Documents\Arduino\libraries\FastAccelStepper'))
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$verification=Join-Path $root 'work\verification'
New-Item -ItemType Directory -Path $verification -Force | Out-Null
function NativeCheck([string]$Name,[string]$Source,[switch]$Adapter){
 $out=Join-Path $verification ($Name+'.exe')
 $arguments=@('-DTEST','-DF_CPU=16000000','-std=c++17','-O2','-Wno-attributes')
 if($Adapter){$arguments+=@('-DDIAGNOSTIC_NATIVE','-I',(Join-Path $PSScriptRoot 'fas_backend_stubs'),'-I',(Join-Path $PSScriptRoot 'stubs'))}
 $arguments+=@('-I',(Join-Path $PSScriptRoot 'fas_timed'),'-I',(Join-Path $Library 'src'),'-I',(Join-Path $Library 'extras\tests\pc_based'),'-I',(Join-Path $root 'firmware\guitar_robot'),(Join-Path $PSScriptRoot $Source),(Join-Path $Library 'src\log2\Log2Representation.cpp'),'-o',$out)
 & $Cxx @arguments
 if($LASTEXITCODE -ne 0){throw "$Name compilation failed"}
 & $out
 if($LASTEXITCODE -ne 0){throw "$Name failed"}
}
NativeCheck 'fas_timed_test' 'fas_timed\timed_test.cpp'
NativeCheck 'fas_backend_test' 'fas_backend_test.cpp' -Adapter
NativeCheck 'main_controller_test' 'main_controller_test.cpp' -Adapter
& node (Join-Path $PSScriptRoot 'motion_tests.mjs') (Join-Path $verification 'main_controller_test.exe')
if($LASTEXITCODE -ne 0){throw 'Browser motion-test workflow failed'}
foreach($test in @('fret_test.mjs','page_startup.mjs','song_monitor.mjs','press_defaults.mjs')){
 & node (Join-Path $PSScriptRoot $test)
 if($LASTEXITCODE -ne 0){throw "$test failed"}
}
