#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
class TwoWire {
 public:
  bool beginResult=true; int sda=-1,scl=-1; std::uint32_t hz=0;
  std::uint16_t timeout=0;std::uint8_t target=0,reg=0,endCode=0;
  bool finalStop=false;std::size_t writeCount=1,replyCount=3;
  int availableCount=3;std::vector<int> bytes{0x20,0x0A,0xBC};std::size_t at=0;
  int requests=0,writeCalls=0;std::vector<bool> stops;
  bool begin(int data,int clock,std::uint32_t frequency){sda=data;scl=clock;hz=frequency;return beginResult;}
  void setTimeOut(std::uint16_t value){timeout=value;}
  void beginTransmission(std::uint8_t address){target=address;}
  std::size_t write(std::uint8_t value){reg=value;++writeCalls;return writeCount;}
  std::uint8_t endTransmission(bool stop){stops.push_back(stop);return endCode;}
  std::size_t requestFrom(std::uint8_t address,std::size_t count,bool stop){target=address;finalStop=stop;++requests;at=0;return count==3?replyCount:0;}
  int available(){return availableCount;}
  int read(){return at<bytes.size()?bytes[at++]:-1;}
};
