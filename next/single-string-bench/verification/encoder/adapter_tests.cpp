#include "../../firmware/guitar_robot/bench_as5600.h"
#include <iostream>
#include <stdexcept>
#include <functional>
std::int64_t testTimeUs=1000;
using namespace benchenc;
int passed=0,failed=0;
void check(bool value,const char* why){if(!value)throw std::runtime_error(why);}
void test(const char* title,const std::function<void()>& run){try{run();++passed;std::cout<<"PASS "<<title<<'\n';}catch(const std::exception& e){++failed;std::cout<<"FAIL "<<title<<": "<<e.what()<<'\n';}}
int main(){
test("adapter initializes selected hardware bus pins clock and bounded timeout",[]{TwoWire w;As5600Bus b(w);check(b.begin(16,17),"begin");check(w.sda==16&&w.scl==17&&w.hz==400000&&w.timeout==2,"configuration");});
test("adapter preserves failed bus initialization",[]{TwoWire w;w.beginResult=false;As5600Bus b(w);check(!b.begin(16,17),"begin failure hidden");});
test("one combined read timestamps and decodes status plus twelve-bit raw angle",[]{TwoWire w;As5600Bus b(w);auto r=b.read();check(r.transportOk&&r.raw==0xABC&&r.status==0x20,"payload");check(r.endUs-r.beginUs==100,"timestamp");check(w.target==0x36&&w.reg==0x0B&&w.writeCalls==1&&w.requests==1,"wrong register flow");check(w.stops.size()==1&&!w.stops[0]&&w.finalStop,"stop sequence");});
test("pointer write failure releases transaction without requesting data",[]{TwoWire w;w.writeCount=0;As5600Bus b(w);auto r=b.read();check(!r.transportOk&&r.transportCode==0xFE&&w.requests==0&&w.stops[0],"pointer error");});
test("NACK or bus error is preserved and does not generate successful angle",[]{TwoWire w;w.endCode=5;As5600Bus b(w);auto r=b.read();check(!r.transportOk&&r.transportCode==5&&w.requests==0,"NACK");});
test("short reply cannot reuse the previous angle as a current success",[]{TwoWire w;As5600Bus b(w);check(b.read().transportOk,"initial");w.replyCount=2;auto r=b.read();check(!r.transportOk&&r.transportCode==0xFD&&r.raw==0,"stale angle");});
test("available byte count and read errors both reject incomplete payload",[]{for(int mode=0;mode<2;mode++){TwoWire w;if(mode==0)w.availableCount=2;else w.bytes={0x20,0x00,-1};As5600Bus b(w);check(!b.read().transportOk,"incomplete angle");}});
test("two adapters operate on distinct buses and do not mutate sensor OTP",[]{TwoWire a,b;a.bytes={0x20,0x01,0x23};b.bytes={0x30,0x04,0x56};As5600Bus aa(a),bb(b);auto x=aa.read(),y=bb.read();check(x.raw==0x123&&y.raw==0x456&&x.magnetOk()&&!y.magnetOk(),"bus isolation");check(a.reg==0x0B&&b.reg==0x0B&&a.writeCalls==1&&b.writeCalls==1,"unexpected configuration write");});
std::cout<<passed<<" passed; "<<failed<<" failed\n";return failed?1:0;
}
