#include <Arduino.h>
#include <Preferences.h>
#include "bench_io.h"
#include <iostream>
#include <stdexcept>
#include <functional>
#include <vector>
TestSerial Serial;
std::uint64_t testUs=0;
struct Port {
  int room=256,writeLimit=256,writeCalls=0,roomCalls=0;
  bool reportOversize=false;
  unsigned long baud=0;size_t txSize=0;
  std::string output,input;
  std::vector<size_t> requests;
  void begin(unsigned long value){baud=value;}
  void setTxBufferSize(size_t value){txSize=value;}
  int available(){return int(input.size());}
  int read(){if(input.empty())return -1;char c=input.front();input.erase(input.begin());return c;}
  int availableForWrite(){++roomCalls;return room;}
  size_t write(const uint8_t* bytes,size_t length){
    ++writeCalls;requests.push_back(length);
    if(length>size_t(std::max(0,room))||length>256)throw std::runtime_error("flush exceeded advertised room/budget");
    const size_t sent=std::min(length,size_t(std::max(0,writeLimit)));
    output.append(reinterpret_cast<const char*>(bytes),sent);
    return reportOversize?length+100:sent;
  }
};
int passed=0,failed=0;
void check(bool value,const char* why){if(!value)throw std::runtime_error(why);}
void test(const char* title,const std::function<void()>& run){try{run();++passed;std::cout<<"PASS "<<title<<'\n';}catch(const std::exception& e){++failed;std::cout<<"FAIL "<<title<<": "<<e.what()<<'\n';}}
template<class Queue>void drain(Queue& queue){for(int n=0;n<10000&&queue.pending();n++)queue.flushSome();check(queue.pending()==0,"queue did not drain");}
int main(){
test("enqueue never calls underlying serial write",[]{Port p;BenchSerialQueue<Port> q(p);q.println(String("READY"));check(q.pending()==6&&p.output.empty()&&p.writeCalls==0,"enqueue performed IO");q.flushSome();check(p.output=="READY\n"&&q.pending()==0,"drain");});
test("no UART room means one room check and no write or queue mutation",[]{for(int room:{0,-1}){Port p;p.room=room;BenchSerialQueue<Port> q(p);q.println(String("DATA"));q.flushSome();check(p.writeCalls==0&&p.roomCalls==1&&q.pending()==5,"full UART consumed data");}});
test("flush writes at most one bounded chunk per call",[]{Port p;p.room=4096;p.writeLimit=4096;BenchSerialQueue<Port> q(p);std::string s(1000,'x');q.append(s.data(),s.size());q.flushSome();check(p.writeCalls==1&&p.output.size()==256&&q.pending()==744,"unbounded flush");});
test("partial underlying writes retain all unsent bytes in order",[]{Port p;p.room=20;p.writeLimit=3;BenchSerialQueue<Port> q(p);q.println(String("abcdefghijklmnopqrstuv"));q.flushSome();check(p.output=="abc"&&q.pending()==20,"partial accounting");drain(q);check(p.output=="abcdefghijklmnopqrstuv\n","partial ordering");});
test("zero-length underlying write cannot consume queued data",[]{Port p;p.writeLimit=0;BenchSerialQueue<Port> q(p);q.println(String("READY"));q.flushSome();check(q.pending()==6&&p.output.empty(),"zero write consumed");p.writeLimit=256;drain(q);check(p.output=="READY\n","zero recovery");});
test("full queue drops new complete append without overwriting accepted bytes",[]{Port p;BenchSerialQueue<Port> q(p);std::string full(16384,'A');q.append(full.data(),full.size());q.append("BAD",3);check(q.pending()==16384&&q.droppedWrites==1,"full queue");drain(q);check(p.output==full,"old data overwritten");});
test("println reserves payload and newline atomically",[]{Port p;BenchSerialQueue<Port> q(p);std::string fill(16380,'x');q.append(fill.data(),fill.size());q.println(String("ABCD"));check(q.pending()==16380&&q.droppedWrites==1,"partial record enqueued");q.println(String("AB"));check(q.pending()==16383,"short record rejected");drain(q);check(p.output==fill+"AB\n","newline corruption");});
test("oversized formatted write drops whole record and counts truncation",[]{Port p;BenchSerialQueue<Port> q(p);q.println(String("BEFORE"));std::string large(4096,'x');q.printf("%s",large.c_str());q.println(String("AFTER"));check(q.truncatedWrites==1&&q.droppedWrites==0,"truncation metric");drain(q);check(p.output=="BEFORE\nAFTER\n","truncated fragment leaked");});
test("largest representable formatted record is preserved",[]{Port p;BenchSerialQueue<Port> q(p);std::string s(4095,'y');q.printf("%s",s.c_str());drain(q);check(p.output==s&&q.truncatedWrites==0,"formatter boundary");});
test("ring wrap across drain and append preserves every accepted byte",[]{Port p;p.writeLimit=197;BenchSerialQueue<Port> q(p);std::string first(15000,'a'),second(12000,'b');q.append(first.data(),first.size());for(int n=0;n<70;n++)q.flushSome();check(q.pending()<4500,"setup");q.append(second.data(),second.size());check(q.droppedWrites==0,"wrap enqueue rejected");drain(q);check(p.output==first+second,"ring wrap corruption");});
test("formatter handles percent escapes numeric values and embedded NUL bytes",[]{Port p;BenchSerialQueue<Port> q(p);q.printf("N %d|%.1f|%%|%c\n",3,2.5,0);drain(q);std::string expected="N 3|2.5|%|";expected.push_back(0);expected.push_back('\n');check(p.output==expected,"format byte mismatch");});
test("defensive clamp handles an invalid oversized write return",[]{Port p;p.reportOversize=true;BenchSerialQueue<Port> q(p);q.append("abc",3);q.flushSome();check(q.pending()==0&&p.output=="abc","overreported return corrupted queue");});
test("configuration and input operations forward to selected port",[]{Port p;BenchSerialQueue<Port> q(p);q.begin(115200);q.setTxBufferSize(4096);p.input="STOP\n";check(p.baud==115200&&p.txSize==4096&&q.available()==5&&q.read()=='S',"port forwarding");});
test("deterministic mixed saturation partial flush and wrap agrees with accepted FIFO",[]{Port p;p.writeLimit=7;BenchSerialQueue<Port> q(p);std::string expected;std::uint32_t seed=17;size_t expectedDrops=0;for(int i=0;i<4000;i++){seed=seed*1664525u+1013904223u;if(seed&1){size_t n=(seed>>5)%1300;std::string data(n,char('A'+i%26));const bool accepted=n<=16384-q.pending();q.append(data.data(),n);if(accepted)expected+=data;else expectedDrops++;}else{p.room=int((seed>>3)%400);p.writeLimit=int((seed>>12)%100);q.flushSome();}check(expected.compare(0,p.output.size(),p.output)==0,"FIFO prefix mismatch");check(q.pending()==expected.size()-p.output.size(),"pending accounting");}p.room=256;p.writeLimit=256;drain(q);check(p.output==expected&&q.droppedWrites==expectedDrops,"final saturation mismatch");});
test("test preference namespace writes do not touch production data",[]{Preferences::storage.clear();Preferences production;production.begin("guitar",false);production.putFloat("slideSpeed",1000);BenchPreferences test;check(test.begin("guitar",false),"test begin");test.putFloat("slideSpeed",123);check(Preferences::storage["guitar"]["slideSpeed"]==1000&&Preferences::storage["b1_guitar"]["slideSpeed"]==123,"namespace leak");});
test("too-long test namespace fails instead of truncating onto another namespace",[]{BenchPreferences test;check(!test.begin("1234567890123",false),"oversized namespace accepted");check(test.begin("123456789012",false),"maximum namespace rejected");});
std::cout<<passed<<" passed; "<<failed<<" failed\n";return failed?1:0;
}
