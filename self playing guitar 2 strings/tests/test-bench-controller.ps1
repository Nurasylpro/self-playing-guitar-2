param([string]$Compiler='C:\msys64\ucrt64\bin\g++.exe',[string]$Library="$env:USERPROFILE\Documents\Arduino\libraries\FastAccelStepper")
$ErrorActionPreference='Stop'
$taskRoot=Split-Path -Parent $PSScriptRoot
$taskBuild=Join-Path $taskRoot 'work\bench-verification'
New-Item -ItemType Directory -Path $taskBuild -Force | Out-Null
$taskOut=Join-Path $taskBuild 'bench_controller_test.exe'
$taskArgs=@('-DTEST','-DF_CPU=16000000','-DDIAGNOSTIC_NATIVE','-std=c++17','-O2','-Wno-attributes',
 '-I',(Join-Path $PSScriptRoot 'fas_backend_stubs'),'-I',(Join-Path $PSScriptRoot 'stubs'),
 '-I',(Join-Path $PSScriptRoot 'fas_timed'),'-I',(Join-Path $Library 'src'),
 '-I',(Join-Path $Library 'extras\tests\pc_based'),'-I',(Join-Path $taskRoot 'firmware\guitar_robot3'),
 (Join-Path $PSScriptRoot 'bench_controller_test.cpp'),(Join-Path $Library 'src\log2\Log2Representation.cpp'),
 '-static-libgcc','-static-libstdc++','-o',$taskOut)
& $Compiler @taskArgs
if($LASTEXITCODE -ne 0){throw 'Integrated bench controller compilation failed'}
& $taskOut
if($LASTEXITCODE -ne 0){throw 'Integrated bench controller regression failed'}
# Slider step timing: intervals must follow the S-curve without per-slice dithering.
$timingOut=Join-Path $taskBuild 'step_timing_test.exe'
$timingArgs=$taskArgs.Clone();$timingArgs[$timingArgs.IndexOf((Join-Path $PSScriptRoot 'bench_controller_test.cpp'))]=(Join-Path $PSScriptRoot 'step_timing_test.cpp')
$timingArgs[$timingArgs.IndexOf($taskOut)]=$timingOut
$timingArgs=@('-DEXPECT_SMOOTH')+$timingArgs
& $Compiler @timingArgs
if($LASTEXITCODE -ne 0){throw 'Step timing compilation failed'}
& $timingOut
if($LASTEXITCODE -ne 0){throw 'Step timing regression failed'}
