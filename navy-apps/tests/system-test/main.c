#include <SDL.h>
#include <SDL_image.h>
#include <assert.h>
#include <fixedptc.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

static unsigned char bss[8193];
static int ticks, chunks;
static uint32_t tick(uint32_t ms, void *arg) {
  ticks++;
  return ticks == 2 ? 0 : ms;
}
static void stream(void *arg, uint8_t *out, int len) {
  assert(len == 512);
  memset(out, 0, len);
  SDL_GetTicks(); // re-entrant call must not recursively request audio
  chunks++;
}

int main(int argc, char **argv) {
  assert(argc && argv[0] && !argv[argc] && getenv("PATH"));
  for (int i = 0; i < sizeof(bss); i++) assert(!bss[i]);
  volatile char *p = malloc(65537);
  assert(p);
  for (int i = 0; i <= 65536; i += 4096) p[i] = i/4096;
  for (int i = 0; i <= 65536; i += 4096) assert(p[i] == i/4096);
  free((void *)p);
  int a = open("/share/files/num", 0), b = open("/share/files/num", 0);
  char buf[8];
  assert(a >= 3 && b != a && lseek(a,-5,SEEK_END)==4995);
  assert(read(a, buf, 8)==5 && !memcmp(buf, "1000\n", 5));
  assert(read(a, buf, 8)==0 && lseek(a, 1, SEEK_END)<0);
  assert(lseek(b, 0, SEEK_CUR)==0 && read(b, buf, 5)==5 && !memcmp(buf, "1001\n", 5));
  close(a); close(b);
  assert(execvp("no-such-program", argv)==-1 && errno==ENOENT);
  printf("argv/env, bss, heap, fd, errno PASS\n");
  assert(fixedpt_floor(-257)==-512 && fixedpt_ceil(-257)==-256 && fixedpt_ceil(256)==256);
  assert(fixedpt_div(-384,512)==-192 && fixedpt_mul(-384,512)==-768);
  assert(fixedpt_abs(-256)==256 && fixedpt_divi(512,2)==256 && fixedpt_muli(128,3)==384);
  assert(SDL_Init(0)==0);
  SDL_Surface *s = SDL_SetVideoMode(80, 60, 8, SDL_HWSURFACE);
  SDL_Color colors[2] = {{{1,2,3}}, {{255,0,0}}};
  SDL_FillRect(s, NULL, 0);
  SDL_Rect rect = {-5, -3, 12, 10};
  SDL_FillRect(s, &rect, 1);
  assert(s->pixels[6]==1 && !s->pixels[7] && !s->pixels[7*s->pitch]);
  SDL_SetPalette(s, SDL_PHYSPAL, colors, 0, 2);
  SDL_UpdateRect(s, 0, 0, 0, 0);
  SDL_FreeSurface(s);
  s = IMG_Load("/share/pictures/projectn.bmp");
  assert(s && s->w && s->h);
  SDL_FreeSurface(s);
  SDL_RWops *rw = SDL_RWFromMem(buf, sizeof(buf));
  assert(SDL_RWwrite(rw, "abcd", 2, 2)==2 && SDL_RWseek(rw,-2,SEEK_CUR)==2);
  char t[2];
  assert(SDL_RWread(rw,t,2,1)==1 && !memcmp(t,"cd",2));
  SDL_RWclose(rw);
  SDL_Event e = {.user = {SDL_USEREVENT, 42}};
  assert(SDL_PushEvent(&e)==0);
  assert(SDL_PeepEvents(&e,1,SDL_PEEKEVENT,SDL_EVENTMASK(SDL_USEREVENT))==1);
  assert(SDL_PollEvent(&e)==1 && e.user.code==42);
  assert(SDL_AddTimer(5,tick,NULL));
  SDL_TimerID cancelled = SDL_AddTimer(1,tick,NULL);
  assert(SDL_RemoveTimer(cancelled));
  int16_t dst[] = {31000,-31000}, src[] = {4000,-4000};
  SDL_MixAudio((void *)dst,(void *)src,4,128);
  assert(dst[0]==32767 && dst[1]==-32768);
  SDL_AudioSpec spec = {8000, AUDIO_S16, 1, 256, 0, stream, NULL};
  assert(!SDL_OpenAudio(&spec,NULL));
  SDL_PauseAudio(0);
  SDL_Delay(120);
  SDL_Quit();
  assert(ticks==2 && chunks>=2);
  printf("fixedpt, palette, image, RWops, events, timer, audio PASS (%d callbacks)\n", chunks);
  return 0;
}
