#include <NDL.h>
#include <stdbool.h>
#include <sdl-video.h>
#include <assert.h>
#include <string.h>
#include <stdlib.h>

static int smaller(int a, int b) { return a < b ? a : b; }

static bool clip(SDL_Surface *s, int *x, int *y, int *w, int *h) {
  if (*x < 0) { *w += *x; *x = 0; }
  if (*y < 0) { *h += *y; *y = 0; }
  *w = smaller(*w, s->w - *x);
  *h = smaller(*h, s->h - *y);
  return *w > 0 && *h > 0;
}

void SDL_BlitSurface(SDL_Surface *src, SDL_Rect *srcrect, SDL_Surface *dst, SDL_Rect *dstrect) {
  assert(dst && src);
  assert(dst->format->BitsPerPixel == src->format->BitsPerPixel);
  int sx = srcrect ? srcrect->x : 0, sy = srcrect ? srcrect->y : 0;
  int dx = dstrect ? dstrect->x : 0, dy = dstrect ? dstrect->y : 0;
  int w = srcrect ? srcrect->w : src->w, h = srcrect ? srcrect->h : src->h;
  int xskip = -smaller(smaller(sx, dx), 0), yskip = -smaller(smaller(sy, dy), 0);
  sx += xskip; dx += xskip; w -= xskip;
  sy += yskip; dy += yskip; h -= yskip;
  if (!clip(src, &sx, &sy, &w, &h) || !clip(dst, &dx, &dy, &w, &h)) {
    if (dstrect) dstrect->w = dstrect->h = 0;
    return;
  }
  if (dstrect) *dstrect = (SDL_Rect){dx, dy, w, h};
  int bpp = src->format->BytesPerPixel;
  for (int i = 0; i < h; i++) {
    int j = dst == src && dy > sy ? h - i - 1 : i;
    memmove(dst->pixels + (dy+j)*dst->pitch + dx*bpp,
            src->pixels + (sy+j)*src->pitch + sx*bpp, w*bpp);
  }
}

void SDL_FillRect(SDL_Surface *dst, SDL_Rect *dstrect, uint32_t color) {
  int x = dstrect ? dstrect->x : 0, y = dstrect ? dstrect->y : 0;
  int w = dstrect ? dstrect->w : dst->w, h = dstrect ? dstrect->h : dst->h;
  if (!clip(dst, &x, &y, &w, &h)) return;
  for (int j = y; j < y+h; j++) {
    uint8_t *row = dst->pixels + j * dst->pitch;
    if (dst->format->palette) memset(row+x, color, w);
    else for (int i = x; i < x+w; i++) memcpy(row + i*4, &color, 4);
  }
}

void SDL_UpdateRect(SDL_Surface *s, int x, int y, int w, int h) {
  if (!w) w = s->w - x;
  if (!h) h = s->h - y;
  if (!clip(s, &x, &y, &w, &h)) return;
  if (!s->format->palette && s->pitch == w*4 && x == 0) {
    NDL_DrawRect((uint32_t *)(s->pixels+y*s->pitch), x, y, w, h);
    return;
  }
  uint32_t *row = malloc(w * sizeof(*row));
  assert(row);
  for (int j = y; j < y+h; j++) {
    uint8_t *p = s->pixels + j*s->pitch;
    if (s->format->palette) {
      for (int i = 0; i < w; i++) {
        SDL_Color c = s->format->palette->colors[p[x+i]];
        row[i] = (c.r << 16) | (c.g << 8) | c.b;
      }
    } else memcpy(row, p+4*x, w*4);
    NDL_DrawRect(row, x, j, w, 1);
  }
  free(row);
}

// APIs below are already implemented.

static inline int maskToShift(uint32_t mask) {
  switch (mask) {
    case 0x000000ff: return 0;
    case 0x0000ff00: return 8;
    case 0x00ff0000: return 16;
    case 0xff000000: return 24;
    case 0x00000000: return 24; // hack
    default: assert(0);
  }
}

SDL_Surface* SDL_CreateRGBSurface(uint32_t flags, int width, int height, int depth,
    uint32_t Rmask, uint32_t Gmask, uint32_t Bmask, uint32_t Amask) {
  assert(depth == 8 || depth == 32);
  SDL_Surface *s = malloc(sizeof(SDL_Surface));
  assert(s);
  s->flags = flags;
  s->format = malloc(sizeof(SDL_PixelFormat));
  assert(s->format);
  if (depth == 8) {
    s->format->palette = malloc(sizeof(SDL_Palette));
    assert(s->format->palette);
    s->format->palette->colors = malloc(sizeof(SDL_Color) * 256);
    assert(s->format->palette->colors);
    memset(s->format->palette->colors, 0, sizeof(SDL_Color) * 256);
    s->format->palette->ncolors = 256;
  } else {
    s->format->palette = NULL;
    s->format->Rmask = Rmask; s->format->Rshift = maskToShift(Rmask); s->format->Rloss = 0;
    s->format->Gmask = Gmask; s->format->Gshift = maskToShift(Gmask); s->format->Gloss = 0;
    s->format->Bmask = Bmask; s->format->Bshift = maskToShift(Bmask); s->format->Bloss = 0;
    s->format->Amask = Amask; s->format->Ashift = maskToShift(Amask); s->format->Aloss = 0;
  }

  s->format->BitsPerPixel = depth;
  s->format->BytesPerPixel = depth / 8;

  s->w = width;
  s->h = height;
  s->pitch = width * depth / 8;
  assert(s->pitch == width * s->format->BytesPerPixel);

  if (!(flags & SDL_PREALLOC)) {
    s->pixels = malloc(s->pitch * height);
    assert(s->pixels);
  }

  return s;
}

SDL_Surface* SDL_CreateRGBSurfaceFrom(void *pixels, int width, int height, int depth,
    int pitch, uint32_t Rmask, uint32_t Gmask, uint32_t Bmask, uint32_t Amask) {
  SDL_Surface *s = SDL_CreateRGBSurface(SDL_PREALLOC, width, height, depth,
      Rmask, Gmask, Bmask, Amask);
  assert(pitch >= s->pitch && pitch <= UINT16_MAX);
  s->pitch = pitch;
  s->pixels = pixels;
  return s;
}

void SDL_FreeSurface(SDL_Surface *s) {
  if (s != NULL) {
    if (s->format != NULL) {
      if (s->format->palette != NULL) {
        if (s->format->palette->colors != NULL) free(s->format->palette->colors);
        free(s->format->palette);
      }
      free(s->format);
    }
    if (s->pixels != NULL && !(s->flags & SDL_PREALLOC)) free(s->pixels);
    free(s);
  }
}

SDL_Surface* SDL_SetVideoMode(int width, int height, int bpp, uint32_t flags) {
  if (flags & SDL_HWSURFACE) NDL_OpenCanvas(&width, &height);
  return SDL_CreateRGBSurface(flags, width, height, bpp,
      DEFAULT_RMASK, DEFAULT_GMASK, DEFAULT_BMASK, DEFAULT_AMASK);
}

void SDL_SoftStretch(SDL_Surface *src, SDL_Rect *srcrect, SDL_Surface *dst, SDL_Rect *dstrect) {
  assert(src && dst);
  assert(dst->format->BitsPerPixel == src->format->BitsPerPixel);

  int x = (srcrect == NULL ? 0 : srcrect->x);
  int y = (srcrect == NULL ? 0 : srcrect->y);
  int w = (srcrect == NULL ? src->w : srcrect->w);
  int h = (srcrect == NULL ? src->h : srcrect->h);

  assert(dstrect);
  if(w == dstrect->w && h == dstrect->h) {
    /* The source rectangle and the destination rectangle
     * are of the same size. If that is the case, there
     * is no need to stretch, just copy. */
    SDL_Rect rect;
    rect.x = x;
    rect.y = y;
    rect.w = w;
    rect.h = h;
    SDL_BlitSurface(src, &rect, dst, dstrect);
  }
  else {
    int bpp = src->format->BytesPerPixel;
    for (int j = 0; j < dstrect->h; j++) {
      int sy = y+j*h/dstrect->h, dy = dstrect->y+j;
      if (sy < 0 || sy >= src->h || dy < 0 || dy >= dst->h) continue;
      for (int i = 0; i < dstrect->w; i++) {
        int sx = x+i*w/dstrect->w, dx = dstrect->x+i;
        if (sx < 0 || sx >= src->w || dx < 0 || dx >= dst->w) continue;
        memcpy(dst->pixels+dy*dst->pitch+dx*bpp, src->pixels+sy*src->pitch+sx*bpp, bpp);
      }
    }
  }
}

void SDL_SetPalette(SDL_Surface *s, int flags, SDL_Color *colors, int firstcolor, int ncolors) {
  assert(s);
  assert(s->format);
  assert(s->format->palette);
  assert(firstcolor >= 0 && ncolors >= 0 && ncolors <= 256-firstcolor);
  memmove(s->format->palette->colors+firstcolor, colors, sizeof(SDL_Color) * ncolors);

  if(s->flags & SDL_HWSURFACE) {
    SDL_UpdateRect(s, 0, 0, 0, 0);
  }
}

static void ConvertPixelsARGB_ABGR(void *dst, void *src, int len) {
  int i;
  uint8_t (*pdst)[4] = dst;
  uint8_t (*psrc)[4] = src;
  union {
    uint8_t val8[4];
    uint32_t val32;
  } tmp;
  int first = len & ~0xf;
  for (i = 0; i < first; i += 16) {
#define macro(i) \
    tmp.val32 = *((uint32_t *)psrc[i]); \
    *((uint32_t *)pdst[i]) = tmp.val32; \
    pdst[i][0] = tmp.val8[2]; \
    pdst[i][2] = tmp.val8[0];

    macro(i + 0); macro(i + 1); macro(i + 2); macro(i + 3);
    macro(i + 4); macro(i + 5); macro(i + 6); macro(i + 7);
    macro(i + 8); macro(i + 9); macro(i +10); macro(i +11);
    macro(i +12); macro(i +13); macro(i +14); macro(i +15);
  }

  for (; i < len; i ++) {
    macro(i);
  }
}

SDL_Surface *SDL_ConvertSurface(SDL_Surface *src, SDL_PixelFormat *fmt, uint32_t flags) {
  assert(src->format->BitsPerPixel == 32);
  assert(src->w * src->format->BytesPerPixel == src->pitch);
  assert(src->format->BitsPerPixel == fmt->BitsPerPixel);

  SDL_Surface* ret = SDL_CreateRGBSurface(flags, src->w, src->h, fmt->BitsPerPixel,
    fmt->Rmask, fmt->Gmask, fmt->Bmask, fmt->Amask);

  assert(fmt->Gmask == src->format->Gmask);
  assert(fmt->Amask == 0 || src->format->Amask == 0 || (fmt->Amask == src->format->Amask));
  if (fmt->Rmask == src->format->Rmask) memcpy(ret->pixels, src->pixels, src->pitch * src->h);
  else ConvertPixelsARGB_ABGR(ret->pixels, src->pixels, src->w * src->h);

  return ret;
}

uint32_t SDL_MapRGBA(SDL_PixelFormat *fmt, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  assert(fmt->BytesPerPixel == 4);
  uint32_t p = (r << fmt->Rshift) | (g << fmt->Gshift) | (b << fmt->Bshift);
  if (fmt->Amask) p |= (a << fmt->Ashift);
  return p;
}

int SDL_LockSurface(SDL_Surface *s) {
  return 0;
}

void SDL_UnlockSurface(SDL_Surface *s) {
}
