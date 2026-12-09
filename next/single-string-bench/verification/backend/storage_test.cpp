#include <cmath>
#include <cstdint>
#include <climits>
#include <cstdio>
#include <cassert>
#include <iostream>
#include <map>
#include <string>
#include <vector>
#include "../../tests/stubs/Preferences.h"
namespace guitar {
constexpr int MAX_FRET=12,PARAM_COUNT=3;
struct Param {const char* key;};
Param params[]={{"mmPerRev"},{"slideSpeed"},{"pressSpeed"}};
#include "../../firmware/guitar_robot/bench_storage.h"
}
class CheckedStore:public Preferences {
 std::string name;
 bool readOnly=false;
 public:
 inline static int writesBeforeFailure=-1;
 inline static bool failClear=false;
 inline static std::string failOpen;
 inline static std::vector<std::pair<std::string,bool>> opens;
 bool begin(const char* section,bool readonly){
  name=section;readOnly=readonly;opens.emplace_back(name,readonly);
  if(name==failOpen)return false;
  if(readonly&&storage.find(name)==storage.end())return false;
  return Preferences::begin(section,readonly);
 }
 bool writable(){
  assert(!readOnly&&name.rfind("b1_",0)==0);
  if(writesBeforeFailure==0)return false;
  if(writesBeforeFailure>0)--writesBeforeFailure;
  return true;
 }
 size_t putFloat(const char* key,float value){return writable()?Preferences::putFloat(key,value):0;}
 size_t putLong(const char* key,int32_t value){return writable()?Preferences::putLong(key,value):0;}
 bool clear(){return writable()&&!failClear&&Preferences::clear();}
 static void reset(){storage.clear();writes=0;writesBeforeFailure=-1;failClear=false;failOpen.clear();opens.clear();}
};
bool import(){return guitar::bench_storage_detail::importSettings<CheckedStore>();}
int main(){
 CheckedStore::reset();
 Preferences::storage["guitar"]={{"mmPerRev",80},{"slideSpeed",1000},{"unknownKey",99}};
 Preferences::storage["fretmm"]={{"1",22.5},{"12",NAN}};
 Preferences::storage["fdepth"]={{"1",237.8}};
 Preferences::storage["trim"]={{"5",-1.2}};
 Preferences::storage["frets"]={{"1",INT32_MAX-3},{"12",6400}};
 assert(import());
 assert(Preferences::storage["b1_guitar"]["mmPerRev"]==80);
 assert(!Preferences::storage["b1_guitar"].count("unknownKey"));
 assert(Preferences::storage["b1_fretmm"]["1"]==22.5);
 assert(std::isnan(Preferences::storage["b1_fretmm"]["12"]));
 assert(Preferences::storage["b1_fdepth"].count("1"));
 assert(Preferences::storage["b1_trim"].count("5"));
 assert(Preferences::storage["b1_frets"]["1"]==INT32_MAX-3);
 assert(Preferences::storage["b1_meta"]["imported"]==1);
 for(const auto& [name,readOnly]:CheckedStore::opens)assert(name.rfind("b1_",0)==0||readOnly);
 auto initialWrites=Preferences::writes;
 Preferences::storage["guitar"]["mmPerRev"]=100;
 Preferences::storage["b1_guitar"]["slideSpeed"]=700;
 assert(import()&&Preferences::writes==initialWrites);
 assert(Preferences::storage["b1_guitar"]["mmPerRev"]==80);
 assert(Preferences::storage["b1_guitar"]["slideSpeed"]==700);
 std::cout<<"PASS copy-once, readonly production opens, isolated edits, NaN tombstones, legacy long precision\n";

 CheckedStore::reset();
 Preferences::storage["frets"]={{"1",3210}};
 assert(import());
 assert(Preferences::storage["b1_fretmm"].empty());
 assert(Preferences::storage["b1_frets"]["1"]==3210);
 std::cout<<"PASS missing modern namespaces retain genuinely absent keys for legacy fallback\n";

 CheckedStore::reset();assert(import());
 assert(Preferences::storage["b1_guitar"].empty());
 assert(Preferences::storage["b1_meta"]["imported"]==1);
 std::cout<<"PASS empty production storage imports defaults without fabricated calibration\n";

 for(int failAt=0;failAt<10;++failAt){
  CheckedStore::reset();
  Preferences::storage["guitar"]={{"mmPerRev",80},{"slideSpeed",1000}};
  Preferences::storage["fretmm"]={{"1",12.0}};
  Preferences::storage["frets"]={{"1",1234}};
  CheckedStore::writesBeforeFailure=failAt;
  assert(!import());
  assert(Preferences::storage["b1_meta"].find("imported")==Preferences::storage["b1_meta"].end());
  assert(Preferences::storage["guitar"]["mmPerRev"]==80);
  Preferences::storage["fretmm"].erase("1");
  Preferences::storage["b1_fretmm"]["1"]=99; // stale key from interrupted attempt
  CheckedStore::writesBeforeFailure=-1;
  assert(import());
  assert(Preferences::storage["b1_fretmm"].empty());
 }
 std::cout<<"PASS ten interrupted-write boundaries never mark complete; retry clears stale isolated keys\n";
 CheckedStore::reset();CheckedStore::failOpen="b1_guitar";assert(!import());
 CheckedStore::reset();CheckedStore::failClear=true;assert(!import());
 CheckedStore::reset();CheckedStore::failOpen="b1_meta";assert(!import());
 std::cout<<"PASS destination-open, clear and completion-marker failure propagate\n";
}
