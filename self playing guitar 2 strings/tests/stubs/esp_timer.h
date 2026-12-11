#pragma once
#include <cstdint>
extern uint64_t testUs;
inline int64_t esp_timer_get_time(){return static_cast<int64_t>(testUs);}
