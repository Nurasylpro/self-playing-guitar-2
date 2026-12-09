# Build and upload with the same Arduino CLI shipped with Arduino IDE 2.
# Default action only builds. Upload requires an explicit Windows COM port.
[CmdletBinding()]
param(
  [Parameter(Position=0)][ValidateSet('Build','Upload','Ports')][string]$Action='Build',
  [string]$Port='',
  [switch]$SkipBuild,
  [ValidateRange(0,64)][int]$Jobs=0,
  [ValidateSet(115200,230400,256000,512000,921600)][int]$UploadSpeed=921600,
  [string]$ArduinoCli='',
  [string]$ArduinoData='',
  [string]$Sketchbook=''
)
$ErrorActionPreference='Stop'
$projectRoot=Split-Path -Parent $PSScriptRoot
$sketchPath=Join-Path $projectRoot 'firmware\guitar_robot2'
$buildPath=Join-Path $projectRoot 'work\cli-build'
$manifestPath=Join-Path $buildPath 'guitar-build.json'
# Match the project's verified ESP32 Dev Module/default-partition build. Never request full erase.
$fqbn='esp32:esp32:esp32:EraseFlash=none'
if(!$ArduinoCli){
  $found=Get-Command arduino-cli -ErrorAction SilentlyContinue
  if($found){$ArduinoCli=$found.Source}
  else{$ArduinoCli=Join-Path $env:ProgramFiles 'Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'}
}
if(!(Test-Path -LiteralPath $ArduinoCli -PathType Leaf)){throw 'Arduino CLI not found. Set -ArduinoCli to your arduino-cli.exe.'}
# Explicit paths also prevent packaged/sandboxed terminals from choosing an empty Arduino15 folder.
if(!$ArduinoData){$ArduinoData=Join-Path $env:USERPROFILE 'AppData\Local\Arduino15'}
if(!$Sketchbook){$Sketchbook=Join-Path $env:USERPROFILE 'Documents\Arduino'}
if(!(Test-Path -LiteralPath $ArduinoData -PathType Container)){throw 'Arduino data directory not found. Set -ArduinoData to your installed Arduino15 directory.'}
$env:ARDUINO_DIRECTORIES_DATA=$ArduinoData
$env:ARDUINO_DIRECTORIES_USER=$Sketchbook

function Invoke-GuitarCli([string[]]$Arguments){
  & $ArduinoCli @Arguments
  if($LASTEXITCODE -ne 0){throw "Arduino CLI failed with exit code $LASTEXITCODE ($($Arguments[0]))."}
}
function Get-FirmwareSignature {
  $items=@(Get-ChildItem -LiteralPath $sketchPath -Recurse -File | Sort-Object FullName | ForEach-Object {
    $_.FullName.Substring($sketchPath.Length+1)+'|'+(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash
  })
  if(!$items.Count){throw 'No firmware source files found.'}
  $algorithm=[Security.Cryptography.SHA256]::Create()
  try{return ([BitConverter]::ToString($algorithm.ComputeHash([Text.Encoding]::UTF8.GetBytes(($items -join "`n"))))).Replace('-','')}
  finally{$algorithm.Dispose()}
}
function Build-Guitar {
  $before=Get-FirmwareSignature
  New-Item -ItemType Directory -Path $buildPath -Force | Out-Null
  $timer=[Diagnostics.Stopwatch]::StartNew()
  Invoke-GuitarCli @('compile','--fqbn',$fqbn,'--build-path',$buildPath,'--jobs',[string]$Jobs,$sketchPath)
  $timer.Stop()
  if((Get-FirmwareSignature) -ne $before){throw 'Firmware changed during the build. Build again before uploading.'}
  $bins=@(Get-ChildItem -LiteralPath $buildPath -File -Filter '*.bin' | Sort-Object Name | ForEach-Object {
    [pscustomobject]@{name=$_.Name;sha256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash}
  })
  if(!($bins | Where-Object {$_.name -eq 'guitar_robot2.ino.bin'})){throw 'Build finished without the expected application binary.'}
  [pscustomobject]@{schema=1;builtAt=[DateTime]::UtcNow.ToString('o');fqbn=$fqbn;sourceSha256=$before;buildSeconds=[Math]::Round($timer.Elapsed.TotalSeconds,3);binaries=$bins} |
    ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $manifestPath -Encoding UTF8
  Write-Host ('Build complete in {0:F2} s. Binaries: {1}' -f $timer.Elapsed.TotalSeconds,$buildPath)
}
function Assert-FreshBuild {
  if(!(Test-Path -LiteralPath $manifestPath)){throw 'No verified build manifest. Run Build, or Upload without -SkipBuild.'}
  $manifest=Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
  if($manifest.schema -ne 1 -or $manifest.fqbn -ne $fqbn -or $manifest.sourceSha256 -ne (Get-FirmwareSignature)){
    throw 'The saved build does not match the current firmware. Run Build, or omit -SkipBuild.'
  }
  if(!($manifest.binaries | Where-Object {$_.name -eq 'guitar_robot2.ino.bin'})){throw 'The build manifest is missing the application binary.'}
  foreach($binary in $manifest.binaries){
    if([IO.Path]::GetFileName($binary.name) -ne $binary.name){throw 'Invalid binary name in build manifest.'}
    $file=Join-Path $buildPath $binary.name
    if(!(Test-Path -LiteralPath $file) -or (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $binary.sha256){
      throw "Compiled binary missing or changed: $($binary.name). Build again."
    }
  }
}
switch($Action){
  'Ports'{Invoke-GuitarCli @('board','list');break}
  'Build'{if($SkipBuild){throw '-SkipBuild is only valid with Upload.'};Build-Guitar;break}
  'Upload'{
    if($Port -notmatch '^COM[1-9][0-9]*$'){throw 'Specify the guitar port explicitly, for example -Port COM3. Use Ports to list connected devices.'}
    if(!$SkipBuild){
      $cached=$false
      try{Assert-FreshBuild;$cached=$true}catch{}
      if($cached){Write-Host 'Firmware is unchanged; reusing the verified compiled binaries.'}
      else{Build-Guitar}
    }
    Assert-FreshBuild
    Write-Host "Uploading to $Port. Disconnect the website USB session and close Serial Monitor first."
    Invoke-GuitarCli @('upload','--fqbn',$fqbn,'--port',$Port,'--input-dir',$buildPath,'--board-options',"UploadSpeed=$UploadSpeed",$sketchPath)
    Write-Host 'Upload finished. Reconnect the control page; establish Home and neutral before movement.'
    break
  }
}
