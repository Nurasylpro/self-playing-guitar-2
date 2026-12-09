param(
 [string]$Compiler='C:\msys64\ucrt64\bin\g++.exe',
 [string]$BenchRoot=(Join-Path $PSScriptRoot '..\..')
)
$ErrorActionPreference='Stop'
$taskBench=[System.IO.Path]::GetFullPath($BenchRoot)
$taskController=Get-Content -LiteralPath (Join-Path $taskBench 'firmware\guitar_robot\controller.cpp') -Raw
$taskRuntime=Get-Content -LiteralPath (Join-Path $taskBench 'firmware\guitar_robot\bench_runtime.h') -Raw
function Read-ActualFunction([string]$content,[string]$signature){
 $taskMatch=[regex]::Match($content,'(?ms)^'+$signature+'\s*\{.*?^\}')
 if(-not $taskMatch.Success){throw ('Cannot locate actual function: '+$signature)}
 return $taskMatch.Value
}
$taskBuild=Join-Path $PSScriptRoot '.build'
New-Item -ItemType Directory -Path $taskBuild -Force | Out-Null
$taskCode=@'
#include <Arduino.h>
#include <iostream>
#include <vector>
bool benchFault=false,benchSlidePending=false,benchHomeSampling=false,benchStopSettling=false;
const char* benchFaultReason="none";
int benchHomePhase=-1,benchSlideDirection=1;
struct Slide {bool ref=true;bool referenceValid()const{return ref;}void configure(int){ref=false;}void update(int,std::uint64_t){}}benchSlide;
struct Bus{int read(){return 0;}}benchSlideBus;
std::uint64_t benchNowUs(){return 100000;}
int benchConfig(bool){return 0;}
bool benchHealthy(){return true;}
bool engineOk=true,motorOn[3]={true,true,true},homed=true,neutral=true,encValid=true,encOk=true;
bool active=false;int qCount=0;bool homeFollow=false,correctionArmed=false;
constexpr int H_IDLE=0,H_PREP=1,Z_IDLE=0,SG_IDLE=0;
int homeState=H_IDLE,neutralState=Z_IDLE,songState=SG_IDLE;
struct Pick {bool isRunning()const{return false;}}pick;
bool busy(){return active||qCount;}
bool exclusiveIdle(){return !busy()&&homeState==H_IDLE&&neutralState==Z_IDLE&&songState==SG_IDLE;}
void err(const char*){}void ok(const char*){}
void enqueueGoto(int){}
namespace pulses{struct Snapshot{int slide=0,press=0;};Snapshot snapshot(){return{};}void setPosition(int,int){}}
struct RestResult{bool valid=true;double errorDeg=0;};
RestResult benchSlideRest(const pulses::Snapshot&){return{};}
constexpr int MM_REV=0;
double cfg(int){return 80;}
double benchSlideToleranceMm(){return 1;}
void benchTrip(const char*){benchFault=true;}
'@
$taskCode += "`n"+(Read-ActualFunction $taskRuntime 'void benchOnHomeStart\(\)')
$taskCode += "`n"+(Read-ActualFunction $taskRuntime 'bool benchReady\(\)')
$taskCode += "`n"+(Read-ActualFunction $taskController 'bool needReady\(bool needNeutral, bool allowQueue = true\)')
$taskCode += "`n"+(Read-ActualFunction $taskController 'void cmdHome\(\)')
$taskCode += @'

int main(){
 int failed=0;
 active=true;benchFault=true;benchFaultReason="prior fault";benchSlide.ref=true;benchSlideDirection=-1;
 cmdHome();
 bool preserved=benchFault&&benchSlide.ref&&benchSlideDirection==-1;
 std::cout<<"rejected busy HOME preserves fault/reference/direction: "<<preserved<<'\n';
 if(!preserved)++failed;
 active=false;motorOn[0]=false;benchFault=true;benchSlide.ref=true;benchSlideDirection=-1;
 cmdHome();
 preserved=benchFault&&benchSlide.ref&&benchSlideDirection==-1;
 std::cout<<"rejected disabled-motor HOME preserves fault/reference/direction: "<<preserved<<'\n';
 if(!preserved)++failed;
 motorOn[0]=true;benchFault=false;benchSlide.ref=true;benchSlidePending=false;
 homed=neutral=true;encValid=false;encOk=true;
 bool permitted=needReady(true,false);
 std::cout<<"manual motion guard after press reference loss, raw reads recovered, permitted: "<<permitted<<'\n';
 if(permitted)++failed;
 homeState=H_IDLE;neutralState=Z_IDLE;songState=SG_IDLE;active=false;qCount=0;
 homed=neutral=true;encValid=false;benchSlide.ref=true;benchFault=false;
 cmdHome();
 std::cout<<"HOME after lost press reference uses old neutral following: "<<homeFollow<<'\n';
 if(homeFollow)++failed;
 return failed?1:0;
}
'@
$taskSource=Join-Path $taskBuild 'actual-source-guard-review.cpp'
[System.IO.File]::WriteAllText($taskSource,$taskCode)
$taskExe=Join-Path $taskBuild 'actual-source-guard-review.exe'
& $Compiler '-std=c++17' '-Wall' '-Wextra' '-Wpedantic' '-Werror' '-O2' '-static-libgcc' '-static-libstdc++' ('-I'+(Join-Path $taskBench 'tests\stubs')) $taskSource '-o' $taskExe
if($LASTEXITCODE-ne 0){throw 'Actual-source review harness compilation failed'}
& $taskExe
if($LASTEXITCODE-ne 0){throw 'Actual-source guard counterexample reproduced'}
