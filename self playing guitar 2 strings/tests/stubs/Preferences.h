#pragma once
#include <map>
#include <string>
class Preferences {
  std::string space;
public:
  static inline std::map<std::string, std::map<std::string, double>> storage;
  static inline unsigned writes = 0;
  static inline int failAfter=-1;
  bool begin(const char* s, bool) { space = s; return true; }
  void end() {}
  bool isKey(const char* k) { return storage[space].count(k); }
  float getFloat(const char* k, float fallback = 0) { return isKey(k) ? float(storage[space][k]) : fallback; }
  int32_t getLong(const char* k, int32_t fallback = 0) { return isKey(k) ? int32_t(storage[space][k]) : fallback; }
  size_t putFloat(const char* k, float value) { if(failAfter==0)return 0;if(failAfter>0)--failAfter;storage[space][k] = value; ++writes; return sizeof(float); }
  size_t putLong(const char* k, int32_t value) { storage[space][k] = value; ++writes; return sizeof(int32_t); }
  bool clear() { storage[space].clear(); ++writes; return true; }
};
