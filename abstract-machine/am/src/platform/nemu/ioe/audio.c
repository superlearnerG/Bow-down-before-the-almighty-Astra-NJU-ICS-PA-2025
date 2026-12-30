#include <am.h>
#include <nemu.h>

#define AUDIO_FREQ_ADDR      (AUDIO_ADDR + 0x00)
#define AUDIO_CHANNELS_ADDR  (AUDIO_ADDR + 0x04)
#define AUDIO_SAMPLES_ADDR   (AUDIO_ADDR + 0x08)
#define AUDIO_SBUF_SIZE_ADDR (AUDIO_ADDR + 0x0c)
#define AUDIO_INIT_ADDR      (AUDIO_ADDR + 0x10)
#define AUDIO_COUNT_ADDR     (AUDIO_ADDR + 0x14)

static unsigned tail;
void __am_audio_init() { tail = 0; }

void __am_audio_config(AM_AUDIO_CONFIG_T *cfg) {
  cfg->bufsize = inl(AUDIO_SBUF_SIZE_ADDR);
  cfg->present = cfg->bufsize != 0;
}

void __am_audio_ctrl(AM_AUDIO_CTRL_T *ctrl) {
  outl(AUDIO_FREQ_ADDR, ctrl->freq);
  outl(AUDIO_CHANNELS_ADDR, ctrl->channels);
  outl(AUDIO_SAMPLES_ADDR, ctrl->samples);
  tail = 0;
  outl(AUDIO_INIT_ADDR, ctrl->freq != 0);
}

void __am_audio_status(AM_AUDIO_STATUS_T *stat) {
  stat->count = inl(AUDIO_COUNT_ADDR);
}

void __am_audio_play(AM_AUDIO_PLAY_T *ctl) {
  uint8_t *src = ctl->buf.start, *end = ctl->buf.end;
  unsigned capacity = inl(AUDIO_SBUF_SIZE_ADDR);
  while (src < end) {
    unsigned n = capacity - inl(AUDIO_COUNT_ADDR);
    if (n > end - src) n = end - src;
    if (n > capacity - tail) n = capacity - tail;
    if (!n) continue;
    for (unsigned i = 0; i < n; i++) outb(AUDIO_SBUF_ADDR + tail + i, src[i]);
    outl(AUDIO_COUNT_ADDR, n);
    tail = (tail + n) % capacity;
    src += n;
  }
}
