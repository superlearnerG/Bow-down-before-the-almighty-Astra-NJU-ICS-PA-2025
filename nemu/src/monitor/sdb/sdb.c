/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of the License at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE NON-INFRINGEMENT,
* MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <isa.h>
#include <cpu/cpu.h>
#include <cpu/difftest.h>
#include <memory/paddr.h>
#include <errno.h>
#include <memory/vaddr.h>
#include <readline/readline.h>
#include <readline/history.h>
#include "sdb.h"

static int is_batch_mode = false;

void init_regex();
void init_wp_pool();

static char *rl_gets() {
  static char *line_read = NULL;
  if (line_read != NULL) {
    free(line_read);
    line_read = NULL;
  }
  line_read = readline("(nemu) ");
  if (line_read != NULL && *line_read != '\0') add_history(line_read);
  return line_read;
}

static char *next_word(char **input) {
  if (input == NULL || *input == NULL) return NULL;
  char *p = *input;
  while (*p == ' ' || *p == '\t') p++;
  if (*p == '\0') {
    *input = NULL;
    return NULL;
  }
  char *word = p;
  while (*p != '\0' && *p != ' ' && *p != '\t') p++;
  if (*p != '\0') {
    *p++ = '\0';
    while (*p == ' ' || *p == '\t') p++;
  }
  *input = *p == '\0' ? NULL : p;
  return word;
}

static int cmd_c(char *args) {
  (void)args;
  cpu_exec((uint64_t)-1);
  return 0;
}

static int cmd_q(char *args) {
  (void)args;
  if (nemu_state.state == NEMU_STOP) nemu_state.state = NEMU_QUIT;
  return -1;
}

static int cmd_si(char *args) {
  uint64_t count = 1;
  if (args != NULL && *args != '\0') {
    char *end = NULL;
    errno = 0;
    count = strtoull(args, &end, 10);
    if (errno || *args == '-' || end == args || *end != '\0' || count == 0) {
      printf("Usage: si [N]\n");
      return 0;
    }
  }
  cpu_exec(count);
  return 0;
}

static int cmd_info(char *args) {
  char *sub = next_word(&args);
  if (sub == NULL) {
    printf("Usage: info r|w\n");
  } else if (strcmp(sub, "r") == 0) {
    isa_reg_display();
  } else if (strcmp(sub, "w") == 0) {
    print_watchpoints();
  } else {
    printf("Unknown info subcommand '%s'\n", sub);
  }
  return 0;
}

static int cmd_x(char *args) {
  char *count_text = next_word(&args);
  if (count_text == NULL || args == NULL) {
    printf("Usage: x N EXPR\n");
    return 0;
  }
  char *end = NULL;
  unsigned long count = strtoul(count_text, &end, 0);
  if (end == count_text || *end != '\0' || !count || count > CONFIG_MSIZE/sizeof(word_t)) {
    printf("Invalid count '%s'\n", count_text);
    return 0;
  }
  bool success = false;
  word_t address = expr(args, &success);
  if (!success) {
    printf("Invalid address expression: %s\n", args);
    return 0;
  }
  for (unsigned long i = 0; i < count; i++) {
    vaddr_t current = (vaddr_t)(address + (word_t)(i * sizeof(word_t)));
    word_t data;
    if (!vaddr_peek(current, &data)) { printf("Unmapped address " FMT_WORD "\n", current); break; }
    printf(FMT_WORD ": " FMT_WORD "\n", current, data);
  }
  return 0;
}

static int cmd_p(char *args) {
  if (args == NULL || *args == '\0') {
    printf("Usage: p EXPR\n");
    return 0;
  }
  bool success = false;
  word_t value = expr(args, &success);
  if (success) printf(FMT_WORD "\n", value);
  else printf("Invalid expression: %s\n", args);
  return 0;
}

static int cmd_w(char *args) {
  if (args == NULL || *args == '\0') {
    printf("Usage: w EXPR\n");
    return 0;
  }
  IFDEF(CONFIG_WATCHPOINT, create_watchpoint(args));
  IFNDEF(CONFIG_WATCHPOINT, puts("Watchpoints disabled"));
  return 0;
}

static int cmd_d(char *args) {
  char *end = NULL;
  if (args == NULL || *args == '\0') {
    printf("Usage: d N\n");
    return 0;
  }
  long no = strtol(args, &end, 0);
  if (end == args || *end != '\0' || no < 0 || no >= 32 ||
      !delete_watchpoint((int)no)) {
    printf("Watchpoint %s does not exist\n", args);
  }
  return 0;
}

static int cmd_attach(char *args) {
  IFDEF(CONFIG_DIFFTEST, difftest_attach());
  IFNDEF(CONFIG_DIFFTEST, puts("DiffTest disabled in Kconfig"));
  return 0;
}

static int cmd_detach(char *args) {
  difftest_detach();
  puts("DiffTest detached");
  return 0;
}

extern uint64_t g_nr_guest_inst;
typedef struct {
  char magic[8];
  uint32_t size, base, cpu_size;
  uint64_t steps;
  CPU_state regs;
} Snapshot;

static int cmd_save(char *args) {
  if (!args) args = "nemu.snapshot";
  Snapshot snap = {"PA25RV1", CONFIG_MSIZE, CONFIG_MBASE, sizeof(cpu), g_nr_guest_inst, cpu};
  FILE *fp = fopen(args, "wb");
  if (!fp) { perror(args); return 0; }
  bool ok = fwrite(&snap, sizeof(snap), 1, fp) && fwrite(guest_to_host(PMEM_LEFT), CONFIG_MSIZE, 1, fp);
  if (fclose(fp) || !ok) perror(args);
  else puts("Snapshot saved");
  return 0;
}

static int cmd_load(char *args) {
  if (!args) args = "nemu.snapshot";
  FILE *fp = fopen(args, "rb");
  if (!fp) { perror(args); return 0; }
  Snapshot snap;
  void *buf = malloc(CONFIG_MSIZE);
  if (buf && fread(&snap, sizeof(snap), 1, fp) && !memcmp(snap.magic, "PA25RV1", 8) &&
      snap.size == CONFIG_MSIZE && snap.base == CONFIG_MBASE && snap.cpu_size == sizeof(cpu) &&
      fread(buf, CONFIG_MSIZE, 1, fp) && fgetc(fp) == EOF && !ferror(fp)) {
    memcpy(guest_to_host(PMEM_LEFT), buf, CONFIG_MSIZE);
    cpu = snap.regs;
    g_nr_guest_inst = snap.steps;
    nemu_state = (NEMUState){ .state = NEMU_STOP };
    IFDEF(CONFIG_DIFFTEST, if (difftest_active()) difftest_attach());
    init_wp_pool();
    puts("Snapshot restored (watchpoints cleared)");
  } else puts("Invalid snapshot");
  free(buf);
  fclose(fp);
  return 0;
}

static int cmd_ring(char *args) {
  IFDEF(CONFIG_IRINGBUF, ring_dump());
  return 0;
}

static int cmd_help(char *args);

#ifdef CONFIG_HAS_KEYBOARD
static int cmd_key(char *args) {
  extern bool inject_key(const char *);
  for (char *k; (k = next_word(&args)); )
    if (!inject_key(k)) printf("Invalid key or full FIFO: %s\n", k);
  return 0;
}
#endif
#ifdef CONFIG_HAS_VGA
static int cmd_screen(char *args) {
  extern bool vga_capture(const char *);
  if (!args || !vga_capture(args)) puts("Cannot write framebuffer");
  return 0;
}
#endif

static struct {
  const char *name;
  const char *description;
  int (*handler)(char *);
} cmd_table[] = {
  { "help", "Display information about all supported commands", cmd_help },
  { "c",    "Continue the execution of the program", cmd_c },
  { "q",    "Exit NEMU", cmd_q },
  { "si",   "Step through N instructions (default 1)", cmd_si },
  { "info", "Print registers or watchpoints: info r|w", cmd_info },
  { "x",    "Examine N words starting at an expression address", cmd_x },
  { "p",    "Evaluate an expression", cmd_p },
  { "w",    "Set a watchpoint on an expression", cmd_w },
  { "d",    "Delete a watchpoint by number", cmd_d },
  { "ring", "Display recent instructions", cmd_ring },
#ifdef CONFIG_HAS_KEYBOARD
  { "key", "Inject key taps (A), presses (+A) or releases (-A)", cmd_key },
#endif
#ifdef CONFIG_HAS_VGA
  { "screen", "Save guest framebuffer as a PPM file", cmd_screen },
#endif
  { "save", "Save CPU and RAM to [path]", cmd_save },
  { "load", "Restore CPU and RAM from [path]", cmd_load },
  { "detach", "Pause differential testing", cmd_detach },
  { "attach", "Synchronize and resume differential testing", cmd_attach },
};

#define NR_CMD ARRLEN(cmd_table)

static int cmd_help(char *args) {
  char *name = next_word(&args);
  if (name == NULL) {
    for (int i = 0; i < NR_CMD; i++) {
      printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
    }
    return 0;
  }
  for (int i = 0; i < NR_CMD; i++) {
    if (strcmp(name, cmd_table[i].name) == 0) {
      printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
      return 0;
    }
  }
  printf("Unknown command '%s'\n", name);
  return 0;
}

void sdb_set_batch_mode() {
  is_batch_mode = true;
}

void sdb_mainloop() {
  if (is_batch_mode) {
    cmd_c(NULL);
    return;
  }

  for (;;) {
    char *str = rl_gets();
    if (str == NULL) { cmd_q(NULL); return; }
    size_t len = strlen(str);
    while (len && (str[len-1] == ' ' || str[len-1] == '\t')) str[--len] = 0;

    char *p = str;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '\0') continue;
    char *cmd = p;
    while (*p != '\0' && *p != ' ' && *p != '\t') p++;
    if (*p != '\0') {
      *p++ = '\0';
      while (*p == ' ' || *p == '\t') p++;
    }
    char *args = *p == '\0' ? NULL : p;

#ifdef CONFIG_DEVICE
    extern void sdl_clear_event_queue();
    sdl_clear_event_queue();
#endif

    int i;
    for (i = 0; i < NR_CMD; i++) {
      if (strcmp(cmd, cmd_table[i].name) == 0) {
        if (cmd_table[i].handler(args) < 0) return;
        break;
      }
    }
    if (i == NR_CMD) printf("Unknown command '%s'\n", cmd);
  }
}

void init_sdb() {
  init_regex();
  init_wp_pool();
}
