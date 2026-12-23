param(
 [string]$Compiler='C:\msys64\ucrt64\bin\g++.exe',
 [string]$Project=(Join-Path $PSScriptRoot '..\..'),
 [string]$Library="$env:USERPROFILE\Documents\Arduino\libraries\FastAccelStepper"
)
$ErrorActionPreference='Stop'
$taskOutput=Join-Path $PSScriptRoot 'backend_copy_test.exe'
$taskArguments=@('-DTEST','-DF_CPU=16000000','-DDIAGNOSTIC_NATIVE','-std=c++17','-O2','-Wno-attributes',
 '-I',(Join-Path $PSScriptRoot 'stubs'),
 '-I',(Join-Path $Project 'tests\stubs'),
 '-I',(Join-Path $Project 'tests\fas_timed'),
 '-I',(Join-Path $Library 'src'),
 '-I',(Join-Path $Library 'extras\tests\pc_based'),
 '-I',(Join-Path $Project 'firmware\guitar_robot'),
 (Join-Path $PSScriptRoot 'backend_copy_test.cpp'),
 (Join-Path $Library 'src\log2\Log2Representation.cpp'),
 '-static-libgcc','-static-libstdc++','-o',$taskOutput)
& $Compiler @taskArguments
if($LASTEXITCODE -ne 0){throw 'Copied backend regression compilation failed'}
& $taskOutput
if($LASTEXITCODE -ne 0){throw 'Copied backend regression failed'}
