param([string]$Compiler = 'C:\msys64\ucrt64\bin\g++.exe')
$ErrorActionPreference = 'Stop'
$reviewRoot = $PSScriptRoot
$controlRoot = [IO.Path]::GetFullPath((Join-Path $reviewRoot '..\control'))
$buildRoot = Join-Path $reviewRoot '.build'
New-Item -ItemType Directory -Path $buildRoot -Force | Out-Null
foreach ($caseName in @('current-readiness','reference-uncertainty')) {
  $caseSource = Join-Path $reviewRoot ($caseName + '.cpp')
  $caseBinary = Join-Path $buildRoot ($caseName + '.exe')
  $sources = @($caseSource,(Join-Path $controlRoot 'as5600_tracker.cpp'))
  if ($caseName -eq 'current-readiness') {
    $sources += (Join-Path $controlRoot 'position_history.cpp')
    $sources += (Join-Path $controlRoot 'supervisor.cpp')
  }
  & $Compiler -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2 -static-libgcc -static-libstdc++ @sources -o $caseBinary
  if ($LASTEXITCODE -ne 0) { throw "Compile failed: $caseName" }
  & $caseBinary
  if ($LASTEXITCODE -ne 0) { throw "Counterexample remains unresolved: $caseName" }
}
& node --test (Join-Path $reviewRoot 'microphone-races.cjs') (Join-Path $reviewRoot 'reduced-motion.cjs')
if ($LASTEXITCODE -ne 0) { throw 'Microphone race or reduced-motion regression failed' }
