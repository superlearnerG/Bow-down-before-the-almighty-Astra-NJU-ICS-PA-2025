#include <proc.h>

#if defined(MULTIPROGRAM) && !defined(TIME_SHARING)
# define MULTIPROGRAM_YIELD() yield()
#else
# define MULTIPROGRAM_YIELD() do { if (cooperative) yield(); } while (0)
#endif

#define NAME(key) \
  [AM_KEY_##key] = #key,

static const char *keyname[256] __attribute__((used)) = {
  [AM_KEY_NONE] = "NONE",
  AM_KEYS(NAME)
};

size_t serial_write(const void *buf, size_t offset, size_t len) {
  MULTIPROGRAM_YIELD();
  for (size_t i = 0; i < len; i++) putch(((char *)buf)[i]);
  return len;
}

static int width, height;

// A key can be released while the game is suspended. Cancel every press
// delivered to the old foreground task before it next reads /dev/events.
void release_keys(PCB *p) {
  KeyQueue *q = &p->input;
  q->front = q->back = 0;
  for (int i = 1; i < LENGTH(q->held); i++) {
    if (q->held[i]) {
      assert(q->back < LENGTH(q->keys));
      q->keys[q->back++] = (AM_INPUT_KEYBRD_T){.keycode = i, .keydown = false};
    }
  }
}

void poll_input(void) {
  // Also drain the controller on timer ticks: even a CPU-bound task
  // that never opens /dev/events must be switchable.
  AM_INPUT_KEYBRD_T k = io_read(AM_INPUT_KEYBRD);
  if (!k.keycode || k.keycode >= LENGTH(keyname) || !keyname[k.keycode]) return;
  if (k.keycode >= AM_KEY_F1 && k.keycode <= AM_KEY_F3) {
    if (k.keydown) select_fg(k.keycode - AM_KEY_F1 + 1);
    return;
  }
  KeyQueue *q = &foreground_task()->input;
  if (q->back - q->front < LENGTH(q->keys)) q->keys[q->back++ % LENGTH(q->keys)] = k;
}

size_t events_read(void *buf, size_t offset, size_t len) {
  MULTIPROGRAM_YIELD();
  KeyQueue *q = &current->input;
  if (q->front == q->back) poll_input();
  if (current != foreground_task() || q->front == q->back) return 0;
  AM_INPUT_KEYBRD_T k = q->keys[q->front++ % LENGTH(q->keys)];
  q->held[k.keycode] = k.keydown;
  char text[40];
  size_t n = snprintf(text, sizeof(text), "k%c %s\n", k.keydown ? 'd' : 'u', keyname[k.keycode]);
  if (n > len) n = len;
  memcpy(buf, text, n);
  return n;
}

size_t dispinfo_read(void *buf, size_t offset, size_t len) {
  char text[64];
  size_t n = snprintf(text, sizeof(text), "WIDTH : %d\nHEIGHT : %d\n", width, height);
  if (offset >= n) return 0;
  if (len > n - offset) len = n - offset;
  memcpy(buf, text + offset, len);
  return len;
}

void restore_screen(PCB *p) {
  if (!p->screen) p->screen = new_page(ROUNDUP(width*height*4, PGSIZE) / PGSIZE);
  assert(p->screen);
  io_write(AM_GPU_FBDRAW, 0, 0, p->screen, width, height, true);
}

size_t fb_write(const void *buf, size_t offset, size_t len) {
  MULTIPROGRAM_YIELD();
  if (!current->screen) restore_screen(current);
  memcpy((uint8_t *)current->screen+offset, buf, len);
  if (current != foreground_task()) return len;
  size_t i = offset / 4, end = (offset + len + 3) / 4;
  while (i < end) {
    int x = i % width, y = i / width;
    size_t n = width - x;
    if (n > end-i) n = end-i;
    io_write(AM_GPU_FBDRAW, x, y, current->screen+i, n, 1, i+n == end);
    i += n;
  }
  return len;
}

size_t sound_ctrl(const void *buf, size_t offset, size_t len) {
  int a[3];
  if (len != sizeof(a)) return -22;
  memcpy(a, buf, len);
  if (a[0] && (a[0] < 1000 || a[0] > 192000 || (a[1] != 1 && a[1] != 2) ||
              a[2] < 1 || a[2] > 16384)) return -22;
  io_write(AM_AUDIO_CTRL, a[0], a[1], a[2]);
  return len;
}

size_t sound_free(void *buf, size_t offset, size_t len) {
  if (len < sizeof(int)) return -22;
  int n = io_read(AM_AUDIO_CONFIG).bufsize - io_read(AM_AUDIO_STATUS).count;
  memcpy(buf, &n, sizeof(n));
  return sizeof(n);
}

size_t sound_play(const void *buf, size_t offset, size_t len) {
  io_write(AM_AUDIO_PLAY, RANGE(buf, (uint8_t *)buf + len));
  return len;
}

void init_device() {
  Log("Initializing devices...");
  ioe_init();
  AM_GPU_CONFIG_T cfg = io_read(AM_GPU_CONFIG);
  width = cfg.width;
  height = cfg.height;
}
