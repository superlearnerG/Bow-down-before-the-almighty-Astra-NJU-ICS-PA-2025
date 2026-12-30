/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <device/map.h>
#include <device/alarm.h>
#include <utils.h>
#ifndef CONFIG_TARGET_AM
#include <time.h>
extern uint64_t g_nr_guest_inst;
static unsigned inst_per_us;
#endif

static uint32_t *rtc_port_base = NULL;

static void rtc_io_handler(uint32_t offset, int len, bool is_write) {
  assert(offset <= 12 && !(offset & 3));
  if (!is_write && offset == 4) {
    uint64_t us = get_time();
#ifndef CONFIG_TARGET_AM
    // Optional deterministic RTC for instruction-stepped input replays.
    // Host time, the display and the IRQ source keep their normal clocks.
    if (inst_per_us) us = g_nr_guest_inst / inst_per_us;
#endif
    rtc_port_base[0] = (uint32_t)us;
    rtc_port_base[1] = us >> 32;
  }
  if (!is_write && offset == 8) {
#ifdef CONFIG_TARGET_AM
    AM_TIMER_RTC_T t = io_read(AM_TIMER_RTC);
    rtc_port_base[2] = (t.year << 16) | (t.month << 8) | t.day;
    rtc_port_base[3] = (t.hour << 16) | (t.minute << 8) | t.second;
#else
    time_t now = time(NULL);
    struct tm tm;
    gmtime_r(&now, &tm);
    rtc_port_base[2] = ((tm.tm_year+1900) << 16) | ((tm.tm_mon+1) << 8) | tm.tm_mday;
    rtc_port_base[3] = (tm.tm_hour << 16) | (tm.tm_min << 8) | tm.tm_sec;
#endif
  }
}

#ifndef CONFIG_TARGET_AM
static void timer_intr() {
  if (nemu_state.state == NEMU_RUNNING) {
    extern void dev_raise_intr();
    dev_raise_intr();
  }
}
#endif

void init_timer() {
#ifndef CONFIG_TARGET_AM
  const char *rate = getenv("NEMU_RTC_IPUS");
  if (rate) {
    char *end;
    unsigned long n = strtoul(rate, &end, 10);
    Assert(*rate && !*end && n > 0 && n <= UINT32_MAX, "Invalid NEMU_RTC_IPUS");
    inst_per_us = n;
  }
#endif
  rtc_port_base = (uint32_t *)new_space(16);
  memset(rtc_port_base, 0, 16);
#ifdef CONFIG_HAS_PORT_IO
  add_pio_map ("rtc", CONFIG_RTC_PORT, rtc_port_base, 16, rtc_io_handler);
#else
  add_mmio_map("rtc", CONFIG_RTC_MMIO, rtc_port_base, 16, rtc_io_handler);
#endif
  IFNDEF(CONFIG_TARGET_AM, add_alarm_handle(timer_intr));
}
