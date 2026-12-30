#include "palcommon.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
  BYTE data[32];
  FILE *f = fopen("/share/test/colors.mkf", "rb");
  assert(f && PAL_MKFGetChunkCount(f) == 1);
  assert(PAL_MKFReadChunk(data, 4, 0, f) == -2);
  assert(PAL_MKFReadChunk(data, sizeof(data), 1, f) == -1);
  assert(PAL_MKFReadChunk(data, sizeof(data), 0, f) == 18);
  fclose(f);
  assert(!SDL_Init(0));
  SDL_Surface *screen = SDL_SetVideoMode(320, 200, 8, SDL_HWSURFACE);
  SDL_FillRect(screen, NULL, 0);
  LPCBITMAPRLE frame = PAL_SpriteGetFrame(data, 0);
  assert(frame && PAL_RLEBlitToSurface(frame, screen, PAL_XY(4, 6)) == 0);
  const BYTE *p = screen->pixels + 6*screen->pitch + 4;
  assert(p[0] == 0 && p[1] == 1 && p[2] == 2 && p[3] == 3);
  assert(p[screen->pitch+1] == 3 && p[screen->pitch+3] == 1);
  SDL_Color colors[256] = {0};
  colors[1].r = colors[2].g = colors[3].b = 255;
  SDL_SetPalette(screen, SDL_PHYSPAL, colors, 0, 256);
  SDL_UpdateRect(screen, 4, 6, 4, 2);
  SDL_FreeSurface(screen);
  SDL_Quit();
  puts("PAL MKF -> sprite -> RLE -> palette PASS");
  return 0;
}
