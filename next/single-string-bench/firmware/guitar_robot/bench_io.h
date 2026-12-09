#pragma once
#include <Arduino.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <algorithm>

// All text is enqueued as complete writes. The feeder never waits for UART space.
template<class Port> class BenchSerialQueue {
  Port& port_;
  char bytes_[16384]{};
  size_t head_=0, size_=0;
 public:
  uint32_t droppedWrites=0, truncatedWrites=0;
  explicit BenchSerialQueue(Port& port):port_(port){}
  void begin(unsigned long baud){port_.begin(baud);}
  void setTxBufferSize(size_t n){port_.setTxBufferSize(n);}
  int available(){return port_.available();}
  int read(){return port_.read();}
  void append(const char* data,size_t n){
    if(n>sizeof(bytes_)-size_){++droppedWrites;return;}
    for(size_t i=0;i<n;++i)bytes_[(head_+size_+i)%sizeof(bytes_)]=data[i];
    size_+=n;
  }
  void println(const String& value){
    size_t n=value.length();
    if(n+1>sizeof(bytes_)-size_){++droppedWrites;return;}
    append(value.c_str(),n);append("\n",1);
  }
  void printf(const char* format,...){
    char line[4096];va_list args;va_start(args,format);
    int n=vsnprintf(line,sizeof(line),format,args);va_end(args);
    if(n<0||size_t(n)>=sizeof(line)){++truncatedWrites;return;}
    append(line,size_t(n));
  }
  void flushSome(){
    int room=port_.availableForWrite();
    size_t n=std::min(size_,std::min(size_t(room>0?room:0),size_t(256)));
    if(!n)return;
    size_t contiguous=std::min(n,sizeof(bytes_)-head_);
    size_t sent=port_.write(reinterpret_cast<const uint8_t*>(bytes_+head_),contiguous);
    if(sent>contiguous)sent=contiguous;
    head_=(head_+sent)%sizeof(bytes_);size_-=sent;
  }
  size_t pending()const{return size_;}
  size_t freeSpace()const{return sizeof(bytes_)-size_;}
};
static BenchSerialQueue<decltype(Serial)> benchSerial(Serial);

// Exact namespace mapping prevents test calibration writes touching production.
class BenchPreferences:public Preferences {
 public:
  bool begin(const char* name,bool readOnly=false){
    char mapped[16];int n=snprintf(mapped,sizeof(mapped),"b1_%s",name);
    return n>0&&n<int(sizeof(mapped))&&Preferences::begin(mapped,readOnly);
  }
};
