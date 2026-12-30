#include <am.h>
#include <nemu.h>
#include <klib.h>

#define SYNC_ADDR (VGACTL_ADDR + 4)

void __am_gpu_init() {
}

void __am_gpu_config(AM_GPU_CONFIG_T *cfg) {
  uint32_t ctl = inl(VGACTL_ADDR);
  *cfg = (AM_GPU_CONFIG_T) {
    .present = true, .has_accel = false,
    .width = ctl >> 16, .height = ctl & 0xffff,
    .vmemsz = (ctl >> 16) * (ctl & 0xffff) * sizeof(uint32_t)
  };
}

void __am_gpu_fbdraw(AM_GPU_FBDRAW_T *ctl) {
  AM_GPU_CONFIG_T cfg;
  __am_gpu_config(&cfg);
  volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)FB_ADDR;
  uint32_t *pixels = ctl->pixels;
  if (pixels && ctl->x < cfg.width && ctl->y < cfg.height && ctl->w > 0 && ctl->h > 0 &&
      ctl->x > -ctl->w && ctl->y > -ctl->h) {
    for (int y = ctl->y < 0 ? -ctl->y : 0; y < ctl->h && ctl->y + y < cfg.height; y++) {
      for (int x = ctl->x < 0 ? -ctl->x : 0; x < ctl->w && ctl->x + x < cfg.width; x++)
        fb[(ctl->y + y) * cfg.width + ctl->x + x] = pixels[(size_t)y * ctl->w + x];
    }
  }
  if (ctl->sync) {
    outl(SYNC_ADDR, 1);
  }
}

void __am_gpu_status(AM_GPU_STATUS_T *status) {
  status->ready = true;
}

// devscan also exercises the AM 2-D canvas API. Use a software fallback
// for this framebuffer-only machine. Offsets refer to the upload buffer.
static uint8_t upload[512 << 10];
void __am_gpu_memcpy(AM_GPU_MEMCPY_T *ctl) {
  assert(ctl->dest <= sizeof(upload) && (unsigned)ctl->size <= sizeof(upload)-ctl->dest);
  memcpy(upload + ctl->dest, ctl->src, ctl->size);
}

static void draw(gpuptr_t ptr, unsigned x, unsigned y, unsigned w, unsigned h,
                 unsigned sw, unsigned sh, unsigned depth) {
  assert(depth < 16 && ptr <= sizeof(upload)-sizeof(struct gpu_canvas));
  struct gpu_canvas c;
  memcpy(&c, upload + ptr, sizeof(c));
  if (c.type == AM_GPU_SUBTREE) {
    assert(c.w && c.h);
    gpuptr_t child = c.child;
    for (unsigned i = 0; child != AM_GPU_NULL; i++) {
      assert(i < 1024 && child <= sizeof(upload)-sizeof(c));
      struct gpu_canvas sub;
      memcpy(&sub, upload + child, sizeof(sub));
      draw(child, x + sub.x1*w/c.w, y + sub.y1*h/c.h, sub.w1*w/c.w,
           sub.h1*h/c.h, sw, sh, depth+1);
      child = sub.sibling;
    }
    return;
  }
  unsigned tw = c.texture.w, th = c.texture.h, start = c.texture.pixels;
  assert(c.type == AM_GPU_TEXTURE && tw && th && start < sizeof(upload));
  assert(th <= (sizeof(upload)-start)/(3*tw));
  volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)FB_ADDR;
  for (unsigned j = 0; j < h && y+j < sh; j++)
    for (unsigned i = 0; i < w && x+i < sw; i++) {
      const uint8_t *p = upload + start + 3*((j*th/h)*tw + i*tw/w);
      fb[(y+j)*sw+x+i] = p[0] | (p[1]<<8) | (p[2]<<16);
    }
}

void __am_gpu_render(AM_GPU_RENDER_T *ctl) {
  assert(ctl->root <= sizeof(upload)-sizeof(struct gpu_canvas));
  struct gpu_canvas c;
  memcpy(&c, upload + ctl->root, sizeof(c));
  uint32_t size = inl(VGACTL_ADDR);
  draw(ctl->root, c.x1, c.y1, c.w1, c.h1, size>>16, size&65535, 0);
  outl(SYNC_ADDR, 1);
}
