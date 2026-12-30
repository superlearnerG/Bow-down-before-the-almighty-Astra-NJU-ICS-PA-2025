#include <NDL.h>
#include <SDL.h>
#include <string.h>
#include <stdlib.h>

static SDL_AudioSpec spec;
static uint32_t deadline, interval;
static uint8_t *samples;
static int paused, locks;

void audio_pump(uint32_t now) {
  if (!samples || paused || locks || (int32_t)(now - deadline) < 0) return;
  if (NDL_QueryAudio() < (int)spec.size) return;
  deadline = now + interval;
  memset(samples, 0, spec.size);
  spec.callback(spec.userdata, samples, spec.size);
  if (samples) NDL_PlayAudio(samples, spec.size);
}

int SDL_OpenAudio(SDL_AudioSpec *desired, SDL_AudioSpec *obtained) {
  if (samples || !desired || !desired->callback || desired->freq <= 0 || !desired->samples ||
      desired->format != AUDIO_S16SYS || (desired->channels != 1 && desired->channels != 2))
    return SDL_SetError("Expected mono/stereo S16 audio");
  spec = *desired;
  spec.size = 2 * spec.channels * spec.samples;
  samples = malloc(spec.size);
  if (!samples) return -1;
  NDL_OpenAudio(spec.freq, spec.channels, spec.samples);
  if (NDL_QueryAudio() < (int)spec.size) { SDL_CloseAudio(); return -1; }
  interval = (spec.samples * 1000u + spec.freq - 1) / spec.freq;
  if (obtained) *obtained = spec;
  desired->size = spec.size;
  paused = 1;
  return 0;
}

void SDL_CloseAudio() {
  free(samples);
  samples = NULL;
  locks = 0;
  NDL_CloseAudio();
}

void SDL_PauseAudio(int pause_on) {
  if (paused && !pause_on) deadline = NDL_GetTicks();
  paused = pause_on;
}

void SDL_MixAudio(uint8_t *dst, uint8_t *src, uint32_t len, int volume) {
  if (volume < 0) return;
  if (volume > SDL_MIX_MAXVOLUME) volume = SDL_MIX_MAXVOLUME;
  for (uint32_t i = 0; i+1 < len; i+=2) {
    int16_t a, b;
    memcpy(&a, dst+i, 2);
    memcpy(&b, src+i, 2);
    int n = a + b*volume/SDL_MIX_MAXVOLUME;
    a = n < -32768 ? -32768 : n > 32767 ? 32767 : n;
    memcpy(dst+i, &a, 2);
  }
}

static unsigned little(const uint8_t *p) {
  return p[0] | p[1]<<8 | p[2]<<16 | (uint32_t)p[3]<<24;
}

SDL_AudioSpec *SDL_LoadWAV(const char *file, SDL_AudioSpec *out, uint8_t **audio_buf, uint32_t *audio_len) {
  FILE *f = fopen(file, "rb");
  if (!f) return NULL;
  uint8_t hdr[16];
  SDL_AudioSpec format = {0};
  if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "RIFF", 4) || memcmp(hdr+8, "WAVE", 4)) goto bad;
  while (fread(hdr, 1, 8, f) == 8) {
    uint32_t n = little(hdr+4);
    if (n > INT32_MAX-1) break;
    if (!memcmp(hdr, "fmt ", 4)) {
      if (n < 16 || fread(hdr, 1, 16, f) != 16 || hdr[0] != 1 || hdr[1] || hdr[3] || hdr[15]) break;
      format.channels = hdr[2];
      format.freq = little(hdr+4);
      format.format = hdr[14];
      if ((format.channels != 1 && format.channels != 2) || format.freq <= 0 ||
          (format.format != AUDIO_S16 && format.format != AUDIO_U8)) break;
      n -= 16;
    } else if (!memcmp(hdr, "data", 4) && format.freq && n) {
      uint8_t *data = malloc(n);
      if (!data || fread(data, 1, n, f) != n) { free(data); break; }
      *audio_buf = data;
      *audio_len = format.size = n;
      *out = format;
      fclose(f);
      return out;
    }
    if (fseek(f, n+(n&1), SEEK_CUR)) break;
  }
bad:
  fclose(f);
  SDL_SetError("Invalid PCM WAV");
  return NULL;
}

void SDL_FreeWAV(uint8_t *audio_buf) {
  free(audio_buf);
}

void SDL_LockAudio() {
  locks++;
}

void SDL_UnlockAudio() {
  if (locks) locks--;
}
