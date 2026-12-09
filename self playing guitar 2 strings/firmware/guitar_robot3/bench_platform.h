#pragma once
#ifndef DIAGNOSTIC_NATIVE
#include <esp_system.h>
#include <esp_timer.h>
#else
#include <esp_timer.h>
#endif
inline uint64_t benchNowUs(){return uint64_t(esp_timer_get_time());}
inline uint32_t benchBootRandom(){
#ifdef DIAGNOSTIC_NATIVE
  return 1234567;
#else
  return esp_random();
#endif
}
inline const char* benchResetReason(){
#ifdef DIAGNOSTIC_NATIVE
  return "native_model";
#else
  switch(esp_reset_reason()){
    case ESP_RST_POWERON:return "power_on";case ESP_RST_SW:return "software";
    case ESP_RST_PANIC:return "panic";case ESP_RST_INT_WDT:return "interrupt_watchdog";
    case ESP_RST_TASK_WDT:return "task_watchdog";case ESP_RST_WDT:return "watchdog";
    case ESP_RST_BROWNOUT:return "brownout";default:return "other";
  }
#endif
}
