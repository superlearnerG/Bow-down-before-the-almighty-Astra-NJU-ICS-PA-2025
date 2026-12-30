#include <NDL.h>
#include <SDL.h>
#include <stdarg.h>
void timers_reset(void);
void events_reset(void);
static char error[128];

int SDL_Init(uint32_t flags) {
  int result = NDL_Init(flags);
  timers_reset();
  events_reset();
  return result;
}

void SDL_Quit() {
  SDL_CloseAudio();
  timers_reset();
  NDL_Quit();
}

char *SDL_GetError() {
  return error;
}

int SDL_SetError(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(error, sizeof(error), fmt, ap);
  va_end(ap);
  return -1;
}

int SDL_ShowCursor(int toggle) {
  return 0;
}

void SDL_WM_SetCaption(const char *title, const char *icon) {
}
