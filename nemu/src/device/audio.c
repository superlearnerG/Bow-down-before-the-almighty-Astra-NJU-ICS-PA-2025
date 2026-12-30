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

#include <common.h>
#include <device/map.h>
#include <SDL2/SDL.h>

enum {
  reg_freq,
  reg_channels,
  reg_samples,
  reg_sbuf_size,
  reg_init,
  reg_count,
  nr_reg
};

static uint8_t *sbuf = NULL;
static uint32_t *audio_base = NULL;
static SDL_AudioDeviceID device;
static unsigned head, used;

// Only the guest touches the MMIO register array. Publish completed writes
// under SDL's device lock, avoiding a read/modify/write race on count.
static void drain(void *opaque, Uint8 *out, int len) {
  unsigned n = used < (unsigned)len ? used : (unsigned)len;
  unsigned first = n < CONFIG_SB_SIZE - head ? n : CONFIG_SB_SIZE - head;
  memcpy(out, sbuf + head, first);
  memcpy(out + first, sbuf, n - first);
  memset(out + n, 0, len - n);
  used -= n;
  head = (head + n) % CONFIG_SB_SIZE;
}

static void audio_io_handler(uint32_t offset, int len, bool is_write) {
  if (offset == reg_init * 4 && is_write) {
    if (device) SDL_CloseAudioDevice(device);
    device = head = used = 0;
    if (!audio_base[reg_init]) return;
    SDL_AudioSpec spec = { .freq = audio_base[reg_freq], .format = AUDIO_S16SYS,
      .channels = audio_base[reg_channels], .samples = audio_base[reg_samples], .callback = drain };
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
      device = SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
    if (device) SDL_PauseAudioDevice(device, 0);
    else Log("Audio unavailable: %s", SDL_GetError());
  } else if (offset == reg_count * 4) {
    if (device) SDL_LockAudioDevice(device);
    if (is_write && device) {
      assert(audio_base[reg_count] <= CONFIG_SB_SIZE - used);
      used += audio_base[reg_count];
    }
    audio_base[reg_count] = used;
    if (device) SDL_UnlockAudioDevice(device);
  }
}

void init_audio() {
  uint32_t space_size = sizeof(uint32_t) * nr_reg;
  audio_base = (uint32_t *)new_space(space_size);
  memset(audio_base, 0, space_size);
  audio_base[reg_sbuf_size] = CONFIG_SB_SIZE;
#ifdef CONFIG_HAS_PORT_IO
  add_pio_map ("audio", CONFIG_AUDIO_CTL_PORT, audio_base, space_size, audio_io_handler);
#else
  add_mmio_map("audio", CONFIG_AUDIO_CTL_MMIO, audio_base, space_size, audio_io_handler);
#endif

  sbuf = (uint8_t *)new_space(CONFIG_SB_SIZE);
  add_mmio_map("audio-sbuf", CONFIG_SB_ADDR, sbuf, CONFIG_SB_SIZE, NULL);
}
