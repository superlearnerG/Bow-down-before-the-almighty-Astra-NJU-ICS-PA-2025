#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/time.h>
#include <fcntl.h>
#include <assert.h>
#include <NDL.h>

static int evtdev = -1;
static int fbdev = -1;
static int screen_w = 0, screen_h = 0;
static int cw, ch, sb = -1, sbctl = -1;
static char pending[1024];
static int used;

uint32_t NDL_GetTicks() {
  struct timeval tv;
  if (gettimeofday(&tv, NULL)) return 0;
  return (uint32_t)tv.tv_sec * 1000u + tv.tv_usec / 1000;
}

int NDL_PollEvent(char *buf, int len) {
  if (!buf || len < 2 || evtdev < 0) return 0;
  char *end = memchr(pending, '\n', used);
  if (!end) {
    if (used == sizeof(pending)) used = 0;
    int n = read(evtdev, pending + used, sizeof(pending) - used);
    if (n <= 0) return 0;
    used += n;
    end = memchr(pending, '\n', used);
    if (!end) return 0;
  }
  int bytes = end - pending + 1, n = bytes < len ? bytes : len - 1;
  memcpy(buf, pending, n);
  buf[n] = 0;
  used -= bytes;
  memmove(pending, end + 1, used);
  return 1;
}

void NDL_OpenCanvas(int *w, int *h) {
  if (getenv("NWM_APP")) {
    int fbctl = 4;
    fbdev = 5;
    screen_w = *w; screen_h = *h;
    char buf[64];
    int len = sprintf(buf, "%d %d", screen_w, screen_h);
    // let NWM resize the window and create the frame buffer
    write(fbctl, buf, len);
    while (1) {
      // 3 = evtdev
      int nread = read(3, buf, sizeof(buf) - 1);
      if (nread <= 0) continue;
      buf[nread] = '\0';
      if (strcmp(buf, "mmap ok") == 0) break;
    }
    close(fbctl);
  } else {
    int fd = open("/proc/dispinfo", O_RDONLY);
    char text[128];
    int n = read(fd, text, sizeof(text) - 1);
#ifndef __ISA_NATIVE__
    close(fd);
#endif
    assert(n > 0);
    text[n] = 0;
    int rc = sscanf(text, "WIDTH : %d HEIGHT : %d", &screen_w, &screen_h);
    assert(rc == 2);
    if (!*w && !*h) { *w = screen_w; *h = screen_h; }
    if (fbdev < 0) fbdev = open("/dev/fb", O_WRONLY);
  }
  assert(fbdev >= 0 && *w > 0 && *w <= screen_w && *h > 0 && *h <= screen_h);
  cw = *w;
  ch = *h;
}

void NDL_DrawRect(uint32_t *pixels, int x, int y, int w, int h) {
  if (!pixels || w <= 0 || h <= 0 || x >= cw || y >= ch) return;
  int stride = w;
  if (x < 0) { if (x <= -w) return; pixels -= x; w += x; x = 0; }
  if (y < 0) { if (y <= -h) return; pixels -= y * stride; h += y; y = 0; }
  if (w > cw - x) w = cw - x;
  if (h > ch - y) h = ch - y;
  x += (screen_w - cw) / 2;
  y += (screen_h - ch) / 2;
  int step = w == screen_w && w == stride ? h : 1;
  for (int row = 0; row < h; row += step) {
    if (lseek(fbdev, ((y + row)*screen_w+x)*4, SEEK_SET) < 0) return;
    if (write(fbdev, pixels + row*stride, 4*w*step) != 4*w*step) return;
  }
}

void NDL_OpenAudio(int freq, int channels, int samples) {
  if (sbctl < 0) sbctl = open("/dev/sbctl", O_RDWR);
  if (sb < 0) sb = open("/dev/sb", O_WRONLY);
  int ctl[3] = {freq, channels, samples};
  if (sbctl >= 0) write(sbctl, ctl, sizeof(ctl));
}

void NDL_CloseAudio() {
  if (sbctl >= 0) {
    int ctl[3] = {0};
    write(sbctl, ctl, sizeof(ctl));
#ifndef __ISA_NATIVE__
    close(sbctl);
#endif
  }
#ifndef __ISA_NATIVE__
  if (sb >= 0) close(sb);
#endif
  sbctl = sb = -1;
}

int NDL_PlayAudio(void *buf, int len) {
  return sb < 0 || len < 0 ? 0 : write(sb, buf, len);
}

int NDL_QueryAudio() {
  int bytes;
  return sbctl >= 0 && read(sbctl, &bytes, sizeof(bytes)) == sizeof(bytes) ? bytes : 0;
}

int NDL_Init(uint32_t flags) {
  if (getenv("NWM_APP")) {
    evtdev = 3;
  } else if (evtdev < 0) evtdev = open("/dev/events", O_RDONLY);
  return 0;
}

void NDL_Quit() {
  NDL_CloseAudio();
#ifndef __ISA_NATIVE__
  if (evtdev >= 0) close(evtdev);
  if (fbdev >= 0) close(fbdev);
#endif
  evtdev = fbdev = -1;
  used = 0;
}
