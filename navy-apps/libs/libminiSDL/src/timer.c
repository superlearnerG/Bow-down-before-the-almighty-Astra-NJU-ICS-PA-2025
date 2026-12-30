#include <NDL.h>
#include <sdl-timer.h>
#include <stdio.h>
#include <string.h>

static struct timer {
  uint32_t interval, deadline;
  SDL_NewTimerCallback fn;
  void *param;
  uintptr_t id;
} timers[32];
static uint32_t start;
static uintptr_t serial;
static int busy;
void audio_pump(uint32_t now);

void timers_reset(void) {
  memset(timers, 0, sizeof(timers));
  start = NDL_GetTicks();
}

SDL_TimerID SDL_AddTimer(uint32_t interval, SDL_NewTimerCallback callback, void *param) {
  if (!interval || !callback) return NULL;
  for (int i = 0; i < 32; i++) {
    if (timers[i].fn) continue;
    timers[i] = (struct timer){interval, NDL_GetTicks()+interval, callback, param, ++serial};
    return (SDL_TimerID)serial;
  }
  return NULL;
}

int SDL_RemoveTimer(SDL_TimerID id) {
  for (int i = 0; i < 32; i++) {
    if (timers[i].fn && timers[i].id == (uintptr_t)id) {
      timers[i].fn = NULL;
      return 1;
    }
  }
  return 0;
}

uint32_t SDL_GetTicks() {
  uint32_t now = NDL_GetTicks();
  if (!busy) {
    busy = 1;
    audio_pump(now);
    for (int i = 0; i < 32; i++) {
      struct timer *t = timers+i;
      if (!t->fn || (int32_t)(now - t->deadline) < 0) continue;
      uintptr_t id = t->id;
      uint32_t next = t->fn(t->interval, t->param);
      if (t->id != id) continue;
      if (!next) t->fn = NULL;
      t->interval = next;
      t->deadline = now + next;
    }
    busy = 0;
  }
  return now - start;
}

void SDL_Delay(uint32_t ms) {
  uint32_t begin = SDL_GetTicks();
  while (SDL_GetTicks() - begin < ms) {}
}
