#include <SDL_mixer.h>
#include <SDL_image.h>
#include <assert.h>
#include <stdio.h>

static int channels, ends;
static void finished(int index) { channels |= 1 << index; }
static void ended(void) { ends++; }

int main(void) {
  assert(!SDL_Init(SDL_INIT_AUDIO));
  SDL_RWops *f = SDL_RWFromFile("/share/test/tiny.png", "rb");
  assert(f && IMG_isPNG(f) && SDL_RWtell(f) == 0);
  SDL_Surface *image = IMG_Load_RW(f, 1);
  assert(image && image->w == 7 && image->h == 5);
  SDL_FreeSurface(image);
  SDL_AudioSpec spec;
  uint32_t len;
  uint8_t *data;
  assert(SDL_LoadWAV("/share/test/test.wav", &spec, &data, &len));
  assert(len == 6 && ((int16_t *)data)[1] == -1234 && spec.freq == 8000);
  SDL_FreeWAV(data);
  assert(!Mix_OpenAudio(44100, AUDIO_S16SYS, 2, 1024));
  assert(Mix_AllocateChannels(2) == 2);
  Mix_ChannelFinished(finished);
  Mix_HookMusicFinished(ended);
  Mix_Music *music = Mix_LoadMUS("/share/test/silent.ogg");
  f = SDL_RWFromFile("/share/test/silent.ogg", "rb");
  Mix_Chunk *chunk = Mix_LoadWAV_RW(f, 1);
  assert(music && chunk && !Mix_PlayMusic(music, 1));
  assert(Mix_PlayChannel(-1, chunk, 0) == 0 && Mix_PlayChannel(-1, chunk, 1) == 1);
  assert(Mix_PlayChannel(-1, chunk, 0) == -1);
  assert(Mix_Volume(-1, 64)==128 && Mix_VolumeMusic(100)==128);
  uint32_t start = SDL_GetTicks();
  while ((channels != 3 || !ends) && SDL_GetTicks()-start < 4000) {}
  assert(channels == 3 && ends == 1 && !Mix_PlayingMusic());
  Mix_FreeChunk(chunk);
  Mix_FreeMusic(music);
  Mix_CloseAudio();
  SDL_Quit();
  puts("PNG WAV OGG mixer PASS");
  return 0;
}
