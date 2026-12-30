#include <am.h>
#include <nemu.h>

void __am_timer_init() {
}

void __am_timer_uptime(AM_TIMER_UPTIME_T *uptime) {
  uint32_t hi = inl(RTC_ADDR + 4);
  uint32_t lo = inl(RTC_ADDR);
  uptime->us = ((uint64_t)hi << 32) | lo;
}

void __am_timer_rtc(AM_TIMER_RTC_T *rtc) {
  uint32_t date = inl(RTC_ADDR + 8);
  uint32_t time = inl(RTC_ADDR + 12);
  *rtc = (AM_TIMER_RTC_T){date >> 16, (date >> 8) & 255, date & 255,
                         time >> 16, (time >> 8) & 255, time & 255};
}
