param([string]$Compiler = 'C:\msys64\ucrt64\bin\g++.exe')
$ErrorActionPreference = 'Stop'
$taskBuild = Join-Path $PSScriptRoot '.build'
New-Item -ItemType Directory -Path $taskBuild -Force | Out-Null
$taskExe = Join-Path $taskBuild 'encoder-tests.exe'
& $Compiler '-std=c++17' '-Wall' '-Wextra' '-Wpedantic' '-Werror' '-O2' '-static-libgcc' '-static-libstdc++' (Join-Path $PSScriptRoot 'tests.cpp') '-o' $taskExe
if ($LASTEXITCODE -ne 0) { throw 'Encoder core test compilation failed' }
& $taskExe
if ($LASTEXITCODE -ne 0) { throw 'Encoder core test failed' }
$taskAdapterExe = Join-Path $taskBuild 'adapter-tests.exe'
& $Compiler '-std=c++17' '-Wall' '-Wextra' '-Wpedantic' '-Werror' '-O2' '-static-libgcc' '-static-libstdc++' ('-I' + (Join-Path $PSScriptRoot 'test_stubs')) (Join-Path $PSScriptRoot 'adapter_tests.cpp') '-o' $taskAdapterExe
if ($LASTEXITCODE -ne 0) { throw 'Encoder adapter test compilation failed' }
& $taskAdapterExe
if ($LASTEXITCODE -ne 0) { throw 'Encoder adapter test failed' }
