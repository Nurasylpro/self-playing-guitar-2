param([string]$Compiler = 'C:\msys64\ucrt64\bin\g++.exe')
$ErrorActionPreference = 'Stop'
$sourceDirectory = $PSScriptRoot
$buildDirectory = Join-Path $sourceDirectory '.build'
New-Item -ItemType Directory -Path $buildDirectory -Force | Out-Null
$executable = Join-Path $buildDirectory 'control_tests.exe'
$arguments = @('-std=c++17', '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-O2',
    '-static-libgcc', '-static-libstdc++',
    (Join-Path $sourceDirectory 'as5600_tracker.cpp'),
    (Join-Path $sourceDirectory 'position_history.cpp'),
    (Join-Path $sourceDirectory 'supervisor.cpp'),
    (Join-Path $sourceDirectory 'tests.cpp'), '-o', $executable)
& $Compiler @arguments
if ($LASTEXITCODE -ne 0) { throw "Compilation failed with exit code $LASTEXITCODE" }
& $executable
if ($LASTEXITCODE -ne 0) { throw "Tests failed with exit code $LASTEXITCODE" }
