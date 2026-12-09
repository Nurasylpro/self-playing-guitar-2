param([string]$Compiler='C:\msys64\ucrt64\bin\g++.exe')
$ErrorActionPreference='Stop'
$taskOutput=Join-Path $PSScriptRoot 'storage_test.exe'
& $Compiler '-std=c++17' '-O2' '-Wall' '-Wextra' '-Werror' (Join-Path $PSScriptRoot 'storage_test.cpp') '-static-libgcc' '-static-libstdc++' '-o' $taskOutput
if($LASTEXITCODE -ne 0){throw 'Isolated settings import compilation failed'}
& $taskOutput
if($LASTEXITCODE -ne 0){throw 'Isolated settings import regression failed'}
