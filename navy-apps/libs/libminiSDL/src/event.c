#include <NDL.h>
#include <SDL.h>
#include <string.h>

#define keyname(k) #k,

static const char *keyname[] = {
  "NONE",
  _KEYS(keyname)
};

static SDL_Event queue[128];
static int used;
static uint8_t state[sizeof(keyname) / sizeof(*keyname)];

void events_reset(void) { used = 0; memset(state, 0, sizeof(state)); }

int SDL_PushEvent(SDL_Event *ev) {
  if (!ev || ev->type >= 32 || used == 128) return -1;
  queue[used++] = *ev;
  return 0;
}

static void pump(void) {
  SDL_GetTicks();
  char buf[64];
  if (used == 128 || !NDL_PollEvent(buf, sizeof(buf))) return;
  if (buf[0] != 'k' || (buf[1] != 'u' && buf[1] != 'd') || buf[2] != ' ') return;
  buf[strcspn(buf, "\r\n")] = 0;
  for (unsigned i = 1; i < sizeof(state); i++) {
    if (strcmp(keyname[i], buf+3)) continue;
    state[i] = buf[1] == 'd';
    SDL_Event e = { .key = { state[i] ? SDL_KEYDOWN : SDL_KEYUP, {i} } };
    SDL_PushEvent(&e);
    break;
  }
}

int SDL_PollEvent(SDL_Event *ev) {
  pump();
  return ev ? SDL_PeepEvents(ev, 1, SDL_GETEVENT, ~0u) : used != 0;
}

int SDL_WaitEvent(SDL_Event *event) {
  while (!SDL_PollEvent(event)) SDL_Delay(1);
  return 1;
}

int SDL_PeepEvents(SDL_Event *ev, int numevents, int action, uint32_t mask) {
  if (numevents < 0 || (!ev && numevents)) return -1;
  int n = 0;
  if (action == SDL_ADDEVENT) {
    while (n < numevents && SDL_PushEvent(ev+n) == 0) n++;
    return n;
  }
  if (action != SDL_GETEVENT && action != SDL_PEEKEVENT) return -1;
  for (int i = 0; i < used && n < numevents; ) {
    if (mask & SDL_EVENTMASK(queue[i].type)) {
      ev[n++] = queue[i];
      if (action == SDL_GETEVENT) {
        --used;
        memmove(queue+i, queue+i+1, (used-i)*sizeof(*queue));
        continue;
      }
    }
    i++;
  }
  return n;
}

uint8_t* SDL_GetKeyState(int *numkeys) {
  pump();
  if (numkeys) *numkeys = sizeof(state);
  return state;
}
