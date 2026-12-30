#include <nterm.h>
#include <stdarg.h>
#include <unistd.h>
#include <SDL.h>
#include <stdlib.h>
#include <string.h>

char handle_key(SDL_Event *ev);

static void sh_printf(const char *format, ...) {
  static char buf[256] = {};
  va_list ap;
  va_start(ap, format);
  int len = vsnprintf(buf, 256, format, ap);
  va_end(ap);
  if (len > 0) term->write(buf, len < 256 ? len : 255);
}

static void sh_banner() {
  sh_printf("Built-in Shell in NTerm (NJU Terminal)\n\n");
}

static void sh_prompt() {
  sh_printf("sh> ");
}

static void sh_handle_cmd(const char *cmd) {
  char line[256], *argv[33];
  if (strlen(cmd) >= sizeof(line)) { sh_printf("Line too long\n"); return; }
  strcpy(line, cmd);
  int n = 0;
  for (char *s = strtok(line, " \t\r\n"); s; s = strtok(NULL, " \t\r\n")) {
    if (n == 32) { sh_printf("Too many arguments\n"); return; }
    argv[n++] = s;
  }
  if (!n) return;
  argv[n] = nullptr;
  if (!strcmp(argv[0], "echo")) {
    for (int i = 1; i < n; i++) sh_printf("%s%s", i == 1 ? "" : " ", argv[i]);
    sh_printf("\n");
  } else if (!strcmp(argv[0], "exit")) {
    exit(0);
  } else {
    execvp(argv[0], argv);
    sh_printf("%s: cannot execute\n", argv[0]);
  }
}

void builtin_sh_run() {
  setenv("PATH", "/bin:/usr/bin", 0);
  sh_banner();
  sh_prompt();

  while (1) {
    SDL_Event ev;
    if (SDL_PollEvent(&ev)) {
      if (ev.type == SDL_KEYUP || ev.type == SDL_KEYDOWN) {
        const char *res = term->keypress(handle_key(&ev));
        if (res) {
          sh_handle_cmd(res);
          sh_prompt();
        }
      }
    }
    refresh_terminal();
  }
}
