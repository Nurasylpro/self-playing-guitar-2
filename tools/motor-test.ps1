[CmdletBinding()]
param(
  [Parameter(Position=0)][ValidateSet('Build','Upload','Ports','Run')][string]$Action='Build',
  [string]$Port='',
  [string]$ArduinoCli='',
  [ValidateSet(115200,921600)][int]$UploadSpeed=921600
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$stage=Join-Path $root 'work\motor-diagnostic\motor_diagnostic'
$build=Join-Path $root 'work\motor-diagnostic\build'
$fqbn='esp32:esp32:esp32:EraseFlash=none'
function Invoke-Cli([string[]]$cliArgs){& $ArduinoCli @cliArgs;if($LASTEXITCODE -ne 0){throw "Arduino CLI failed: $($cliArgs[0])"}}
if($Action -ne 'Run'){
  if(!$ArduinoCli){$ArduinoCli=Join-Path $env:ProgramFiles 'Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'}
  $env:ARDUINO_DIRECTORIES_DATA=Join-Path $env:USERPROFILE 'AppData\Local\Arduino15'
  $env:ARDUINO_DIRECTORIES_USER=Join-Path $env:USERPROFILE 'Documents\Arduino'
  if($Action -eq 'Ports'){Invoke-Cli @('board','list');return}
  if($Action -eq 'Upload' -and $Port -notmatch '^COM[1-9][0-9]*$'){throw 'Specify -Port COMn. Use Ports to list devices.'}
  New-Item -ItemType Directory -Path $stage,$build -Force | Out-Null
  Copy-Item -LiteralPath (Join-Path $root 'firmware\motor_diagnostic\motor_diagnostic.ino') -Destination $stage
  foreach($name in @('pulse_engine.h','motion_math.h','smooth_cruise.h')){
    Copy-Item -LiteralPath (Join-Path $root "firmware\guitar_robot\$name") -Destination $stage
  }
  Copy-Item -LiteralPath (Join-Path $root 'firmware\motor_diagnostic\pulse_engine.cpp') -Destination $stage
  Invoke-Cli @('compile','--fqbn',$fqbn,'--build-path',$build,'--jobs','0',$stage)
  if($Action -eq 'Upload'){Invoke-Cli @('upload','--fqbn',$fqbn,'--port',$Port,'--input-dir',$build,'--board-options',"UploadSpeed=$UploadSpeed",$stage)}
  return
}
if($Port -notmatch '^COM[1-9][0-9]*$'){throw 'Specify -Port COMn.'}
$culture=[Globalization.CultureInfo]::InvariantCulture
function Number([string]$label,[double]$low,[double]$high,[string]$suggestion=''){
  while($true){
    $raw=Read-Host "$label [$low .. $high] $(if($suggestion){"(Enter = $suggestion)"})"
    if(!$raw -and $suggestion){$raw=$suggestion}
    $value=0.0
    if([double]::TryParse($raw.Replace(',','.'),[Globalization.NumberStyles]::Float,$culture,[ref]$value) -and ![double]::IsNaN($value) -and ![double]::IsInfinity($value) -and $value -ge $low -and $value -le $high){return $value}
    Write-Host 'Enter a number in the shown range.'
  }
}
function Fmt([double]$n){return $n.ToString('0.######',$culture)}
Write-Host 'Standalone UNLOADED test. Website must be disconnected. Servo is not driven.'
Write-Host 'Use the CURRENT hardware values from Settings, not the previous test configuration.'
$mm=Number 'Slide millimetres per motor revolution (no assumed default)' 1 500
$sp=Number 'Slide pulses per revolution' 200 51200
$pp=Number 'Press pulses per revolution' 200 51200
$travel=Number 'Maximum safe slide position, mm from switch' 30 1000
$sr=Number 'Slide reverse (current slideRev)' 0 1
$oldPr=Number 'Current pressRev (1 means HIGH winds)' 0 1
if($sr -notin @(0,1) -or $oldPr -notin @(0,1) -or $sp -ne [Math]::Floor($sp) -or $pp -ne [Math]::Floor($pp)){throw 'Direction values and pulses/revolution must be integers.'}
$ramp=Number 'Acceleration ramp milliseconds (match current songRampMs)' 20 250 '80'
$st=Number 'Slider return error threshold, mm (accepted diagnostic tolerance)' .05 20 '10'
$pt=Number 'Settled press error threshold, degrees (provisional)' .5 15 '3.6'
$config="CONFIG $(Fmt $mm) $(Fmt $sp) $(Fmt $pp) $(Fmt $travel) $sr $(1-$oldPr) $(Fmt $ramp) $(Fmt $st) $(Fmt $pt)"
$output=Join-Path $root ('work\motor-results\'+(Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Path $output -Force | Out-Null
$events=[Collections.Generic.List[object]]::new()
$jsonl=Join-Path $output 'events.jsonl'
$summary=Join-Path $output 'results.json'
$session=[ordered]@{schema=1;startedAt=[DateTime]::UtcNow.ToString('o');port=$Port;configuration=$config;engine='FastAccelStepper';loaded=$false;rounds=[Collections.Generic.List[object]]::new();events=$events}
function Save-Results { $session | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $summary -Encoding UTF8 }
function Record($entry){$events.Add($entry);$entry | ConvertTo-Json -Depth 8 -Compress | Add-Content -LiteralPath $jsonl -Encoding UTF8}
$serial=[IO.Ports.SerialPort]::new($Port,115200,[IO.Ports.Parity]::None,8,[IO.Ports.StopBits]::One)
$serial.ReadTimeout=100;$serial.WriteTimeout=1000;$serial.NewLine="`n";$serial.DtrEnable=$false;$serial.RtsEnable=$false
function Exchange([string]$command,[int]$TimeoutSeconds=900){
  $script:commandFailed=$false
  Record ([ordered]@{kind='command';at=[DateTime]::UtcNow.ToString('o');text=$command})
  $serial.WriteLine($command)
  $clock=[Diagnostics.Stopwatch]::StartNew();$lastPing=0L;$round=$null;$failed=$false;$buffer=''
  while($true){
    if($clock.ElapsedMilliseconds-$lastPing -ge 700){$serial.WriteLine('PING');$lastPing=$clock.ElapsedMilliseconds}
    if([Console]::KeyAvailable){$key=[Console]::ReadKey($true);if($key.Key -eq [ConsoleKey]::Escape){$serial.WriteLine('STOP')}}
    if($clock.Elapsed.TotalSeconds -gt $TimeoutSeconds){$serial.WriteLine('STOP');throw 'Device command timed out. Check that the diagnostic firmware is running.'}
    try{$buffer+=$serial.ReadExisting()}catch{throw 'Serial disconnected. Firmware heartbeat will stop active motion.'}
    while($buffer.Contains("`n")){
      $index=$buffer.IndexOf("`n");$line=$buffer.Substring(0,$index).Trim();$buffer=$buffer.Substring($index+1)
      if(!$line){continue}
      try{$entry=$line | ConvertFrom-Json}catch{Record @{kind='serial';text=$line};continue}
      Record $entry
      if($entry.event -eq 'protocol' -and $entry.name -eq 'guitar-motor-diagnostic' -and $entry.version -eq 1){$script:protocolSeen=$true}
      if($entry.event -eq 'failure'){$failed=$true;$script:commandFailed=$true;Write-Host "STOPPED: $($entry.reason)" -ForegroundColor Red}
      if($entry.event -eq 'round'){$round=$entry;Write-Host ($entry | ConvertTo-Json -Compress)}
      if($entry.event -eq 'reference'){Write-Host ($entry | ConvertTo-Json -Compress)}
      if($entry.event -eq 'move'){
        Write-Host ('{0}: {1} units; requested speed {2}; {3} ms' -f $entry.axis,$entry.distance,$entry.requestedSpeed,$entry.elapsedMs)
      }
      if($entry.event -eq 'done'){
        # Idle PING acknowledgements can follow a previous command; firmware deliberately emits none.
        Save-Results
        if($failed){return $null};return $round
      }
    }
    Start-Sleep -Milliseconds 15
  }
}
try{
  $serial.Open();Start-Sleep -Seconds 2;$serial.DiscardInBuffer()
  $script:protocolSeen=$false
  $null=Exchange 'HELLO' 5
  if(!$script:protocolSeen){throw 'Expected diagnostic firmware protocol was not detected.'}
  $null=Exchange $config
  if($script:commandFailed){throw 'Diagnostic configuration was rejected. Check the firmware and entered values.'}
  while($true){
    $mode=Read-Host 'Mode: S = slider, P = unloaded press, D = change directions, T = tolerances, Q = finish'
    if($mode -eq 'q'){break}
    if($mode -eq 't'){
      $st=Number 'Slider return error threshold, mm' .05 20 (Fmt $st)
      $pt=Number 'Settled press error threshold, degrees' .5 15 (Fmt $pt)
      $null=Exchange "TOL $(Fmt $st) $(Fmt $pt)"
      Write-Host 'Tolerance command completed. Slider will re-home before its next test.'
      continue
    }
    if($mode -eq 'd'){
      $sr=Number 'Slide reverse: 0 = normal, 1 = reversed' 0 1
      $oldPr=Number 'Press direction: 1 = HIGH winds, 0 = LOW winds' 0 1
      if($sr -notin @(0,1) -or $oldPr -notin @(0,1)){Write-Host 'Directions must be 0 or 1.';continue}
      $config="CONFIG $(Fmt $mm) $(Fmt $sp) $(Fmt $pp) $(Fmt $travel) $sr $(1-$oldPr) $(Fmt $ramp) $(Fmt $st) $(Fmt $pt)"
      $null=Exchange $config
      Write-Host 'Directions updated for this diagnostic session. Slider must establish Home again.'
      continue
    }
    if($mode -notin @('s','p')){continue}
    Write-Host 'ESC stops an active command. Closing the terminal stops motion after a heartbeat timeout (up to 4 seconds). Keep physical power cutoff accessible.'
    if($mode -eq 's'){
      if((Read-Host 'Provide slack for the FULL rail travel; press motor disabled. Type SLACK to confirm') -cne 'SLACK'){continue}
      $distance=Number 'Far position from switch, mm (round starts/ends at 10 mm)' 20 ($travel-10) ([Math]::Min(300,$travel-10).ToString($culture))
      $speed=Number 'Starting slide speed mm/s' 1 5000 '100'
      $accel=Number 'Starting slide acceleration mm/s2' 10 100000 '1000'
      $reps=4;$axis='SLIDE'
      $null=Exchange 'HOME'
      # A failed HOME must not be followed by a moving round.
      if($script:commandFailed){continue}
    }else{
      if((Read-Host 'Make rope slack/free; finger unloaded; bounded winding must not take up all slack. Type FREE to confirm') -cne 'FREE'){continue}
      $units=Read-Host 'Press travel: M = millimetres of rope (default), D = shaft degrees'
      $ropeMm=$null;$spoolMm=$null
      if($units -eq 'd'){
        $distance=Number 'Press winding angle, degrees (winds then unwinds)' 5 7200 '90'
      }else{
        $spoolMm=Number 'CURRENT spool diameter at the rope centre, mm' 5 300
        $ropeMm=Number 'Rope to wind then unwind, mm' 1 ([Math]::Min(500,20*[Math]::PI*$spoolMm)) '200'
        $distance=$ropeMm*360/([Math]::PI*$spoolMm)
        if($distance -lt 5 -or $distance -gt 7200){throw 'Requested rope travel is outside the 5 to 7200 degree diagnostic range.'}
        Write-Host ('Rope {0} mm on diameter {1} mm = {2:F2} shaft degrees each way.' -f $ropeMm,$spoolMm,$distance)
        Record ([ordered]@{kind='ropeTravel';ropeMm=$ropeMm;spoolDiameterMm=$spoolMm;shaftDegrees=$distance})
      }
      $speed=Number 'Starting press speed deg/s' 1 10000 '360'
      $accel=Number 'Starting press acceleration deg/s2' 10 200000 '2000'
      $reps=10;$axis='PRESS'
    }
    $phase=Read-Host 'Increase V = speed or A = acceleration (the other remains fixed)'
    if($phase -notin @('v','a')){continue}
    $lastPass=$null
    while($true){
      Write-Host "$axis speed=$speed acceleration=$accel; $reps return cycles"
      if((Read-Host 'Run this round? Y / anything else to leave this test') -ne 'y'){break}
      $result=Exchange "$axis $(Fmt $speed) $(Fmt $accel) $(Fmt $distance) $reps"
      $row=[ordered]@{axis=$axis;phase=$phase;speed=$speed;acceleration=$accel;distance=$distance;repetitions=$reps;result=$result}
      if($axis -eq 'PRESS'){$row.ropeMm=$ropeMm;$row.spoolDiameterMm=$spoolMm}
      $session.rounds.Add($row);Save-Results
      if(!$result -or !$result.pass){Write-Host 'Test stopped. Last passing round is saved; do not reuse these as loaded song limits.';break}
      $lastPass=$row
      $choice=Read-Host 'N = next (+20% speed OR +30% acceleration), R = repeat, F = finish/save'
      if($choice -eq 'r'){continue}
      if($choice -ne 'n'){break}
      if($phase -eq 'v'){$speed=[Math]::Round($speed*1.2,3)}else{$accel=[Math]::Round($accel*1.3,3)}
      if(($axis -eq 'SLIDE' -and ($speed -gt 5000 -or $accel -gt 100000)) -or ($axis -eq 'PRESS' -and ($speed -gt 10000 -or $accel -gt 200000))){Write-Host 'Diagnostic input ceiling reached; no further motion.';break}
      $stepSpeed=if($axis -eq 'SLIDE'){$speed*$sp/$mm}else{$speed*$pp/360}
      if($stepSpeed -gt 200000){Write-Host 'Requested speed exceeds the current 200000 steps/s engine cap. Higher requests cannot establish a motor top-speed limit.'}
    }
    if($lastPass){Write-Host ('Last passing settings: '+($lastPass | ConvertTo-Json -Depth 5 -Compress))}
  }
}finally{
  if($serial.IsOpen){try{$serial.WriteLine('STOP')}catch{};$serial.Close()}
  Save-Results
  Write-Host "Results saved: $summary"
}
