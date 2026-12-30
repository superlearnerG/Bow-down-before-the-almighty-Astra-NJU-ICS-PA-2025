#include <am.h>
#include <NDL.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#define KEY(k) [AM_KEY_##k] = #k,
static const char *names[] = {AM_KEYS(KEY)};
static int width, height, bufsize;
static uint64_t epoch;

static uint64_t clock_us(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

bool ioe_init() {
  if (NDL_Init(0)) return false;
  NDL_OpenCanvas(&width, &height);
  epoch = clock_us();
  if (!heap.start) {
    heap.start = malloc(8 << 20);
    if (!heap.start) return false;
    heap.end = (char *)heap.start + (8 << 20);
  }
  return true;
}

void ioe_read(int reg, void *buf) {
#define READ(r, ...) case r: *(r##_T *)buf = (r##_T){__VA_ARGS__}; break
  switch (reg) {
    READ(AM_TIMER_CONFIG, true, false);
    READ(AM_TIMER_UPTIME, clock_us()-epoch);
    READ(AM_TIMER_RTC, 1970, 1, 1, 0, 0, 0);
    READ(AM_GPU_CONFIG, true, false, width, height, width*height*4);
    READ(AM_GPU_STATUS, true);
    READ(AM_INPUT_CONFIG, true);
    READ(AM_AUDIO_CONFIG, true, bufsize);
    READ(AM_AUDIO_STATUS, bufsize - NDL_QueryAudio());
    READ(AM_UART_CONFIG, false);
    READ(AM_DISK_CONFIG, false, 0, 0);
    READ(AM_NET_CONFIG, false);
    case AM_INPUT_KEYBRD: {
      AM_INPUT_KEYBRD_T *k = buf;
      *k = (AM_INPUT_KEYBRD_T){0};
      char line[64];
      if (!NDL_PollEvent(line, sizeof(line))) break;
      line[strcspn(line, "\r\n")] = 0;
      for (int i = 1; i < sizeof(names)/sizeof(*names); i++)
        if (!strcmp(names[i], line+3)) { k->keycode = i; k->keydown = line[1]=='d'; break; }
      break;
    }
    default: abort();
  }
}

void ioe_write(int reg, void *buf) {
  switch (reg) {
    case AM_GPU_FBDRAW: {
      AM_GPU_FBDRAW_T *d = buf;
      NDL_DrawRect(d->pixels, d->x, d->y, d->w, d->h);
      break;
    }
    case AM_AUDIO_CTRL: {
      AM_AUDIO_CTRL_T *a = buf;
      NDL_OpenAudio(a->freq, a->channels, a->samples);
      bufsize = NDL_QueryAudio();
      break;
    }
    case AM_AUDIO_PLAY: {
      Area a = ((AM_AUDIO_PLAY_T *)buf)->buf;
      NDL_PlayAudio(a.start, (char *)a.end - (char *)a.start);
      break;
    }
    case AM_UART_TX: putch(((AM_UART_TX_T *)buf)->data); break;
    default: abort();
  }
}
