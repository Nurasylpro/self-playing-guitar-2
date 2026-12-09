[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
$taskSketch=Join-Path $PSScriptRoot 'firmware\guitar_robot2\guitar_robot2.ino'
$taskPage=Join-Path $PSScriptRoot 'web\guitar_control.html'
$taskIde=Join-Path $env:ProgramFiles 'Arduino IDE\Arduino IDE.exe'
if(!(Test-Path -LiteralPath $taskIde)){throw 'Arduino IDE 2 was not found. Open firmware/guitar_robot2/guitar_robot2.ino manually.'}
$taskBrowsers=@((Join-Path $env:ProgramFiles 'Google\Chrome\Application\chrome.exe'),(Join-Path ${env:ProgramFiles(x86)} 'Microsoft\Edge\Application\msedge.exe'))
$taskBrowser=$taskBrowsers|Where-Object {Test-Path -LiteralPath $_}|Select-Object -First 1
if(!$taskBrowser){throw 'Chrome or Edge is required for the USB control page.'}
# These are deliberately visible, interactive apps for the operator.
# Opening them does not upload firmware, connect USB, or move a motor.
Start-Process -FilePath $taskIde -ArgumentList ('"'+$taskSketch+'"') -WindowStyle Normal
Start-Process -FilePath $taskBrowser -ArgumentList @('--new-window',([uri]$taskPage).AbsoluteUri) -WindowStyle Normal
Write-Host 'Opened the separate sketch and bench page. Upload this sketch once in Arduino IDE, then connect the bench page. Motors start disabled.'
