#include <SDL_mixer.h>
#include <vorbis.h>
#include <stdlib.h>
#include <string.h>

// Share compressed bytes, not decoder state: a chunk can play at several
// positions simultaneously. Decode a small window per active channel.
typedef struct {
  void *owner;
  stb_vorbis *decoder;
  int rate, volume, loops, paused;
  unsigned pos, end, phase;
  int16_t pcm[512];
} Voice;

static Voice bgm, *voices;
static int count, opened, rate, nch;
static void (*finished)(int);
static void (*music_end)(void);

static void stop(Voice *v) {
  if (v->decoder) stb_vorbis_close(v->decoder);
  int volume = v->volume;
  *v = (Voice){.volume = volume};
}

static int play(Voice *v, void *owner, uint8_t *data, int length, int loops) {
  int error;
  stb_vorbis *decoder = stb_vorbis_open_memory(data, length, &error, NULL);
  if (!decoder) return SDL_SetError("OGG decode error %d", error);
  stop(v);
  v->decoder = decoder;
  v->owner = owner;
  v->rate = stb_vorbis_get_info(decoder).sample_rate;
  v->loops = loops;
  return 0;
}

static int refill(Voice *v) {
  v->pos = 0;
  v->end = stb_vorbis_get_samples_short_interleaved(v->decoder, nch, v->pcm, 512);
  if (!v->end && v->loops && stb_vorbis_seek_start(v->decoder)) {
    if (v->loops > 0) --v->loops;
    v->end = stb_vorbis_get_samples_short_interleaved(v->decoder, nch, v->pcm, 512);
  }
  return v->end != 0;
}

static void mix(void *unused, uint8_t *out, int bytes) {
  memset(out, 0, bytes);
  for (int i = -1; i < count; i++) {
    Voice *v = i < 0 ? &bgm : voices+i;
    if (!v->decoder || v->paused) continue;
    for (int j = 0; j < bytes; j += 2*nch) {
      if (v->pos >= v->end && !refill(v)) {
        stop(v);
        if (i < 0 && music_end) music_end();
        if (i >= 0 && finished) finished(i);
        break;
      }
      SDL_MixAudio(out+j, (uint8_t *)(v->pcm+v->pos*nch), 2*nch, v->volume);
      v->phase += v->rate;
      while (v->phase >= rate) {
        v->phase -= rate;
        if (++v->pos == v->end && v->phase >= rate && !refill(v)) break;
      }
    }
  }
}

int Mix_OpenAudio(int frequency, uint16_t format, int channels, int chunksize) {
  if (opened || (channels != 1 && channels != 2) || chunksize <= 0 || chunksize > 16384) return -1;
  SDL_AudioSpec spec = {frequency, format, channels, chunksize, 0, mix, NULL};
  if (SDL_OpenAudio(&spec, NULL)) return -1;
  rate = frequency; nch = channels; opened = 1;
  bgm.volume = MIX_MAX_VOLUME;
  Mix_AllocateChannels(8);
  SDL_PauseAudio(0);
  return 0;
}

void Mix_CloseAudio(void) {
  SDL_CloseAudio();
  stop(&bgm);
  Mix_AllocateChannels(0);
  opened = 0;
}

char *Mix_GetError(void) { return SDL_GetError(); }

int Mix_QuerySpec(int *frequency, uint16_t *format, int *channels) {
  if (frequency) *frequency = rate;
  if (format) *format = AUDIO_S16SYS;
  if (channels) *channels = nch;
  return opened;
}

int Mix_AllocateChannels(int n) {
  if (n < 0 || n == count || n > 1024) return count;
  Voice *new = n ? calloc(n, sizeof(*new)) : NULL;
  if (n && !new) return count;
  for (int i = 0; i < n; i++) {
    if (i < count) new[i] = voices[i];
    else new[i].volume = MIX_MAX_VOLUME;
  }
  for (int i = n; i < count; i++) stop(voices+i);
  free(voices);
  voices = new;
  return count = n;
}

static uint8_t *load(SDL_RWops *src, int *length) {
  int64_t pos = SDL_RWtell(src), n = SDL_RWsize(src)-pos;
  if (pos < 0 || n <= 0 || n > INT32_MAX) return NULL;
  uint8_t *data = malloc(n);
  if (!data || SDL_RWread(src, data, 1, n) != n) { free(data); return NULL; }
  *length = n;
  return data;
}

Mix_Chunk *Mix_LoadWAV_RW(SDL_RWops *src, int freesrc) {
  if (!src) return NULL;
  Mix_Chunk *c = malloc(sizeof(*c));
  if (c && !(c->data = load(src, &c->size))) { free(c); c = NULL; }
  if (freesrc) SDL_RWclose(src);
  return c;
}

void Mix_FreeChunk(Mix_Chunk *c) {
  if (!c) return;
  for (int i = 0; i < count; i++) if (voices[i].owner == c) stop(voices+i);
  free(c->data);
  free(c);
}

static int volume(Voice *v, int n) {
  int old = v->volume;
  if (n >= 0) v->volume = n > MIX_MAX_VOLUME ? MIX_MAX_VOLUME : n;
  return old;
}

int Mix_Volume(int channel, int n) {
  if (channel >= 0) return channel < count ? volume(voices+channel, n) : -1;
  int sum = 0;
  for (int i = 0; i < count; i++) sum += volume(voices+i, n);
  return count ? sum/count : 0;
}

int Mix_PlayChannel(int i, Mix_Chunk *c, int loops) {
  if (i == -1) for (i = 0; i < count && voices[i].decoder; i++) {}
  if (!opened || !c || i < 0 || i >= count) return -1;
  return play(voices+i, c, c->data, c->size, loops) ? -1 : i;
}

void Mix_Pause(int channel) {
  for (int i = 0; i < count; i++) if (channel == -1 || channel == i) voices[i].paused = 1;
}
void Mix_ChannelFinished(void (*fn)(int)) { finished = fn; }

Mix_Music *Mix_LoadMUS_RW(SDL_RWops *src) {
  if (!src) return NULL;
  Mix_Music *m = malloc(sizeof(*m));
  if (m && !(m->data = load(src, &m->size))) { free(m); m = NULL; }
  return m;
}
Mix_Music *Mix_LoadMUS(const char *file) {
  SDL_RWops *src = SDL_RWFromFile(file, "rb");
  Mix_Music *m = Mix_LoadMUS_RW(src);
  if (src) SDL_RWclose(src);
  return m;
}
void Mix_FreeMusic(Mix_Music *m) {
  if (!m) return;
  if (bgm.owner == m) stop(&bgm);
  free(m->data);
  free(m);
}
int Mix_PlayMusic(Mix_Music *m, int loops) {
  return !opened || !m ? -1 : play(&bgm, m, m->data, m->size, loops);
}
int Mix_SetMusicPosition(double position) {
  // Navy omits software floating-point helpers. Convert the binary64
  // time to a sample index using its mantissa and exponent.
  uint64_t bits;
  memcpy(&bits, &position, sizeof(bits));
  int exponent = (bits >> 52) & 2047;
  if (!bgm.decoder || bits >> 63 || exponent > 1054) return -1;
  uint64_t mantissa = (bits & ((1ULL<<52)-1)) | (1ULL<<52);
  uint64_t sample = exponent < 1000 ? 0 : ((mantissa >> 10) * bgm.rate) >> (1065-exponent);
  if (sample > UINT32_MAX || !stb_vorbis_seek(bgm.decoder, sample)) return -1;
  bgm.pos = bgm.end = bgm.phase = 0;
  return 0;
}
int Mix_VolumeMusic(int n) { return volume(&bgm, n); }
int Mix_SetMusicCMD(const char *cmd) { return cmd ? SDL_SetError("External commands unavailable") : 0; }
int Mix_HaltMusic(void) { stop(&bgm); return 0; }
void Mix_HookMusicFinished(void (*fn)(void)) { music_end = fn; }
int Mix_PlayingMusic(void) { return bgm.decoder != NULL; }
