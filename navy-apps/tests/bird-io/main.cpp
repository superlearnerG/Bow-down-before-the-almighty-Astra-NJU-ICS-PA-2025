#include <Sprite.h>
#include <Audio.h>
#include <assert.h>

int main() {
  assert(SDL_Init(0) == 0);
  SDL_Surface *screen = SDL_SetVideoMode(80, 60, 32, SDL_HWSURFACE);
  SDL_FillRect(screen, nullptr, 0);
  {
    CSprite tiles(screen, "/share/test/tiny.png", "/share/test/tile.txt");
    tiles.Draw(screen, "probe", 2, 1);
    uint32_t *pixels = (uint32_t *)screen->pixels;
    assert((pixels[82] & 0xffffff) == 0x010203);
    assert((pixels[164] & 0xffffff) == 0x010203);
    assert(!pixels[81] && !pixels[85] && !pixels[245]);
    SDL_UpdateRect(screen, 2, 1, 3, 2);
  }
  assert(SOUND_OpenAudio(8000, 1, 256) >= 0);
  void *sample = SOUND_LoadWAV("/share/test/test.wav");
  assert(sample);
  SOUND_PlayWAV(0, sample);
  SDL_Delay(90);
  SOUND_CloseAudio();
  SOUND_FreeWAV(sample);
  SDL_FreeSurface(screen);
  SDL_Quit();
  puts("Bird PNG -> atlas -> framebuffer and WAV PASS");
  return 0;
}
