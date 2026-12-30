#define SDL_malloc  malloc
#define SDL_free    free
#define SDL_realloc realloc

#define SDL_STBIMAGE_IMPLEMENTATION
#include "SDL_stbimage.h"

SDL_Surface* IMG_Load_RW(SDL_RWops *src, int freesrc) {
  if (!src) return NULL;
  int64_t pos = SDL_RWtell(src), size = SDL_RWsize(src) - pos;
  SDL_Surface *img = NULL;
  if (pos >= 0 && size > 0 && size <= INT32_MAX) {
    uint8_t *data = malloc(size);
    if (data && SDL_RWread(src, data, 1, size) == size) img = STBIMG_LoadFromMemory(data, size);
    free(data);
  }
  if (freesrc) SDL_RWclose(src);
  return img;
}

SDL_Surface* IMG_Load(const char *filename) {
  return IMG_Load_RW(SDL_RWFromFile(filename, "rb"), 1);
}

int IMG_isPNG(SDL_RWops *src) {
  if (!src) return 0;
  int64_t pos = SDL_RWtell(src);
  uint8_t bytes[8];
  int ok = SDL_RWread(src, bytes, 1, 8) == 8 && !memcmp(bytes, "\x89PNG\r\n\x1a\n", 8);
  SDL_RWseek(src, pos, SEEK_SET);
  return ok;
}

SDL_Surface* IMG_LoadJPG_RW(SDL_RWops *src) {
  return IMG_Load_RW(src, 0);
}

char *IMG_GetError() {
  return SDL_GetError();
}
