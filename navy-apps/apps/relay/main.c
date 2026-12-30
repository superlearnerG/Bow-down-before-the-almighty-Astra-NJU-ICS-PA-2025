// SPDX-License-Identifier: GPL-3.0-or-later
// Neon Relay: RV32 port of the platform mechanics in first_nes, using SDLPAL's
// MKF reader and sprite blitter. See fceux-am/nes/relay for the asset compiler.
#include "palcommon.h"
#include <NDL.h>
#include <stdio.h>
#include <string.h>

enum { W = 256, H = 240, TICK_MS = 25, STAGES = 3, GEMS = 3, FLOOR = 192 };
enum { PLAY, PAUSED, LINKED, CLEAR };
enum { LEFT = 1, RIGHT = 2, JUMP = 4, PAUSE = 8, START = 16, RETRY = 32, QUIT = 64 };

typedef struct { BYTE left, right, top; } Ledge;
// art.py emits bytes only: no native pointers, padding or multi-byte fields.
static struct {
  BYTE spawn, spikes;
  Ledge ledges[GEMS];
  BYTE palette[32][3];
  BYTE background[H][W];
} room;
static BYTE sprites[8192];
static FILE *archive;
static SDL_Surface *screen;
static int stage, mode, gems;
static unsigned sounds;
static struct {
  int x, y, vy;  // x in pixels; y and vy in quarter pixels
  int facing, grace, buffered, frame;
  bool grounded;
} hero;

// Short, non-musical effects. Queue one decaying pulse or noise burst per
// action; never block the simulation on a full or unavailable sound device.
enum { LIFT, PICKUP, IMPACT };
static void effect(int kind) {
  int16_t pcm[768];
  if (NDL_QueryAudio() < (int)sizeof(pcm)) return;
  unsigned phase = 0, noise = 1;
  for (int i = 0; i < 768; i++) {
    phase += kind == LIFT ? 900 + 4*i : 9000 - 8*i;
    noise = noise*1664525u + 1013904223u;
    int sample = kind == IMPACT ? (int)(noise >> 24) - 128 : (int)((phase >> 8) & 255) - 128;
    pcm[i] = sample * (768-i) / 24;
  }
  if (NDL_PlayAudio(pcm, sizeof(pcm)) == sizeof(pcm)) sounds++;
}

static void sprite(int id, int x, int y) {
  PAL_RLEBlitToSurface(PAL_SpriteGetFrame(sprites, id), screen, PAL_XY(x, y));
}

static int gem_x(int i) {
  return (room.ledges[i].left + room.ledges[i].right) / 2 - 4;
}

static int gem_y(int i) { return room.ledges[i].top - 18; }

static void restore(int x, int y, int w, int h) {
  for (int i = 0; i < h; i++)
    memcpy(screen->pixels + (y+i)*screen->pitch + x, &room.background[y+i][x], w);
}

static void draw_hero(void) {
  int pose = hero.grounded ? hero.frame : (hero.vy < 0 ? 2 : 3);
  sprite(pose*2 + hero.facing, hero.x, hero.y/4);
}

static void message(int state) {
  mode = state;
  SDL_FillRect(screen, &(SDL_Rect){0, 216, W, 8}, 0);
  sprite(9 + mode, 0, 216);
  SDL_UpdateRect(screen, 0, 216, W, 8);
}

static void respawn(void) {
  memset(&hero, 0, sizeof(hero));
  hero.x = room.spawn;
  hero.y = (FLOOR-16)*4;
  hero.facing = stage & 1;
  hero.grounded = true;
  hero.grace = 4;
}

static bool load_stage(int n) {
  if (PAL_MKFReadChunk((BYTE *)&room, sizeof(room), n+1, archive) != sizeof(room))
    return false;
  stage = n;
  mode = PLAY;
  gems = 0;
  respawn();
  restore(0, 0, W, H);
  for (int i = 0; i < GEMS; i++) sprite(8, gem_x(i), gem_y(i));
  draw_hero();
  SDL_Color colors[32];
  for (int i = 0; i < 32; i++) {
    const BYTE *p = room.palette[i];
    colors[i] = (SDL_Color){.r = p[0], .g = p[1], .b = p[2]};
  }
  SDL_SetPalette(screen, SDL_PHYSPAL, colors, 0, 32);
  printf("Neon Relay: stage %d/%d ready\n", stage+1, STAGES);
  return true;
}

// A ledge catches the feet only when they cross its top going down.
static void land(int top, int old_y) {
  int y = (top - 16)*4;
  if (old_y <= y && hero.y >= y && hero.vy >= 0) {
    hero.grounded = true;
    hero.y = y;
    hero.vy = 0;
  }
}

static void step(int keys, int pressed, unsigned tick) {
  int x = hero.x, y = hero.y/4;
  int dx = !!(keys & RIGHT) - !!(keys & LEFT);
  if (!dx && hero.grounded && !hero.frame && !hero.buffered && !(pressed & JUMP)) return;
  if (dx) {
    hero.facing = dx < 0;
    if (hero.x + 2*dx >= 8 && hero.x + 2*dx <= W-24) hero.x += 2*dx;
  }
  hero.frame = dx ? (tick >> 3) & 1 : 0;
  if (pressed & JUMP) hero.buffered = 4;
  if (hero.buffered && hero.grace) {
    effect(LIFT);
    hero.vy = -18;
    hero.buffered = hero.grace = 0;
  }
  int old_y = hero.y;
  hero.grounded = false;
  hero.y += hero.vy;
  if (hero.vy < 16) hero.vy++;
  land(FLOOR, old_y);
  for (int i = 0; i < GEMS; i++) {
    const Ledge *p = &room.ledges[i];
    if (hero.x < p->right && hero.x+16 > p->left) land(p->top, old_y);
  }
  if (hero.grounded) hero.grace = 4;
  else if (hero.grace) hero.grace--;
  if (hero.buffered) hero.buffered--;

  // Erase the old sprite, then update only the tiles that changed. Redrawing
  // every scanline each tick would make the RV32 interpreter the frame clock.
  restore(x, y, 16, 16);
  if (room.spikes && hero.y/4 > 168 && hero.x+16 > room.spikes && hero.x < room.spikes+32) {
    effect(IMPACT);
    respawn();
    printf("Neon Relay: spikes, respawn (mask=%d)\n", gems);
  }
  for (int i = 0; i < GEMS; i++) {
    int gx = gem_x(i), gy = gem_y(i);
    if (gems & (1 << i)) continue;
    if (hero.x+16 <= gx || hero.x >= gx+8 || hero.y/4+16 <= gy || hero.y/4 >= gy+8)
      continue;
    gems |= 1 << i;
    effect(PICKUP);
    restore(gx, gy, 8, 8);
    SDL_UpdateRect(screen, gx, gy, 8, 8);
    sprite(8, 204+14*i, 14);
    SDL_UpdateRect(screen, 204+14*i, 14, 8, 8);
    printf("Neon Relay: stage %d gem %d (mask=%d)\n", stage+1, i+1, gems);
    if (gems == (1 << GEMS)-1) {
      message(stage+1 == STAGES ? CLEAR : LINKED);
      puts(mode == CLEAR ? "Neon Relay: ALL CLEAR!" : "Neon Relay: LINKED!");
    }
  }
  draw_hero();
  SDL_UpdateRect(screen, x, y, 16, 16);
  if (hero.x != x || hero.y/4 != y) SDL_UpdateRect(screen, hero.x, hero.y/4, 16, 16);
}

static int binding(int key) {
  switch (key) {
    case SDLK_A: case SDLK_LEFT: return LEFT;
    case SDLK_D: case SDLK_RIGHT: return RIGHT;
    case SDLK_SPACE: case SDLK_J: return JUMP;
    case SDLK_P: case SDLK_U: return PAUSE;
    case SDLK_RETURN: case SDLK_I: return START;
    case SDLK_K: return RETRY;
    case SDLK_ESCAPE: case SDLK_Q: return QUIT;
    default: return 0;
  }
}

static bool play(void) {
  if (!load_stage(0)) return false;
  bool down[256] = {0};
  unsigned tick = 0;
  uint32_t next = SDL_GetTicks();
  for (;;) {
    int pressed = 0, held = 0;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      int key = e.key.keysym.sym;
      if (e.type == SDL_KEYDOWN && !down[key]) pressed |= binding(key);
      down[key] = e.type == SDL_KEYDOWN;
    }
    for (int i = 0; i < 256; i++) if (down[i]) held |= binding(i);
    if (pressed & QUIT) return true;
    if (pressed & RETRY) {
      if (!load_stage(stage)) return false;
    } else if (mode >= LINKED) {
      if ((pressed & START) && !load_stage((stage+1) % STAGES)) return false;
    } else if (pressed & (PAUSE | START)) {
      message(mode == PAUSED ? PLAY : PAUSED);
    } else if (mode == PLAY) {
      step(held | pressed, pressed, tick++);
    }
    next += TICK_MS;
    int32_t remaining = next - SDL_GetTicks();
    if (remaining > 0) SDL_Delay(remaining);
    else if (remaining < -TICK_MS) next = SDL_GetTicks(); // resume after F1/F3
  }
}

int main(void) {
  archive = fopen("/share/games/relay.mkf", "rb");
  if (!archive || PAL_MKFGetChunkCount(archive) != STAGES+1 ||
      PAL_MKFReadChunk(sprites, sizeof(sprites), 0, archive) < 28 ||
      PAL_SpriteGetNumFrames(sprites) != 13) {
    fprintf(stderr, "Neon Relay: missing or invalid relay.mkf\n");
    if (archive) fclose(archive);
    return 1;
  }
  if (SDL_Init(0)) { fclose(archive); return 1; }
  screen = SDL_SetVideoMode(W, H, 8, SDL_HWSURFACE);
  NDL_OpenAudio(11025, 1, 256);
  bool ok = screen && play();
  printf("Neon Relay: %u sound effects queued\n", sounds);
  if (!ok) fprintf(stderr, "Neon Relay: cannot display stage\n");
  SDL_FreeSurface(screen);
  SDL_Quit();
  fclose(archive);
  return !ok;
}
