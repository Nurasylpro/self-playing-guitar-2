param(
  [string]$Compiler = 'C:\msys64\ucrt64\bin\g++.exe',
  [string]$BenchRoot = (Join-Path $PSScriptRoot '..\..')
)
$ErrorActionPreference = 'Stop'
$taskBench = [System.IO.Path]::GetFullPath($BenchRoot)
$taskBuild = Join-Path $PSScriptRoot '.build'
New-Item -ItemType Directory -Path $taskBuild -Force | Out-Null
$taskExe = Join-Path $taskBuild 'serial-queue-tests.exe'
& $Compiler '-std=c++17' '-Wall' '-Wextra' '-Wpedantic' '-Werror' '-O2' '-static-libgcc' '-static-libstdc++' ('-I' + (Join-Path $taskBench 'tests\stubs')) ('-I' + (Join-Path $taskBench 'firmware\guitar_robot')) (Join-Path $PSScriptRoot 'serial_queue_tests.cpp') '-o' $taskExe
if ($LASTEXITCODE -ne 0) { throw 'Serial queue test compilation failed' }
& $taskExe
if ($LASTEXITCODE -ne 0) { throw 'Serial queue test failed' }
