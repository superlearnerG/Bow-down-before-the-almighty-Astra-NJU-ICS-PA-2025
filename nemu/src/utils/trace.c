#include <isa.h>
#include <cpu/cpu.h>

#ifdef CONFIG_IRINGBUF
static struct { vaddr_t pc; uint32_t inst; } ring[16];
static unsigned cursor, valid;

void ring_push(vaddr_t pc, uint32_t inst) {
  ring[cursor].pc = pc;
  ring[cursor].inst = inst;
  cursor = (cursor + 1) % ARRLEN(ring);
  if (valid < ARRLEN(ring)) valid++;
}

void ring_dump(void) {
  for (unsigned i = valid; i; i--) {
    unsigned j = (cursor + ARRLEN(ring) - i) % ARRLEN(ring);
    fprintf(stderr, "%s " FMT_WORD ": %08x\n", i == 1 ? "-->" : "   ", ring[j].pc, ring[j].inst);
  }
}
#endif

#ifdef CONFIG_FTRACE
#include <elf.h>
static struct symbol {
  uint32_t start, size;
  const char *name;
} *functions;
static size_t count, depth;

static void *section(FILE *fp, long length, size_t offset, size_t size) {
  if (offset > length || !size || size > length - offset || fseek(fp, offset, SEEK_SET)) return NULL;
  void *buf = malloc(size);
  if (buf && fread(buf, 1, size, fp) == size) return buf;
  free(buf);
  return NULL;
}

void ftrace_load(const char *path) {
  FILE *fp = fopen(path, "rb");
  if (!fp) { perror(path); exit(1); }
  fseek(fp, 0, SEEK_END);
  long len = ftell(fp);
  rewind(fp);
  Elf32_Ehdr e;
  Assert(len > 0 && fread(&e, sizeof(e), 1, fp) == 1 &&
    !memcmp(e.e_ident, ELFMAG, SELFMAG) && e.e_ident[EI_CLASS] == ELFCLASS32 &&
    e.e_machine == EM_RISCV && e.e_shentsize == sizeof(Elf32_Shdr), "Invalid RV32 ELF: %s", path);
  Elf32_Shdr *sh = section(fp, len, e.e_shoff, e.e_shnum * sizeof(*sh));
  Assert(sh, "Invalid section table");
  for (int i = 0; i < e.e_shnum; i++) {
    if (sh[i].sh_type != SHT_SYMTAB || sh[i].sh_link >= e.e_shnum) continue;
    Elf32_Shdr names = sh[sh[i].sh_link];
    Elf32_Sym *syms = section(fp, len, sh[i].sh_offset, sh[i].sh_size);
    char *strings = section(fp, len, names.sh_offset, names.sh_size);
    Assert(syms && strings && strings[names.sh_size-1] == 0, "Bad symbol/string table");
    size_t n = sh[i].sh_size / sizeof(*syms);
    functions = realloc(functions, (count + n) * sizeof(*functions));
    assert(functions);
    for (size_t k = 0; k < n; k++) {
      Elf32_Sym f = syms[k];
      if (ELF32_ST_TYPE(f.st_info) != STT_FUNC || !f.st_shndx || f.st_name >= names.sh_size) continue;
      functions[count++] = (struct symbol){f.st_value, f.st_size, strings + f.st_name};
    }
    free(syms); // strings stay alive for the lifetime of the monitor
  }
  free(sh);
  fclose(fp);
}

void ftrace_step(vaddr_t pc, uint32_t inst, vaddr_t target) {
  unsigned op = inst & 127, rd = (inst >> 7) & 31, rs = (inst >> 15) & 31;
  if (!count || (op != 0x6f && op != 0x67)) return;
  bool call = rd == 1 || rd == 5;
  bool ret = op == 0x67 && !rd && (rs == 1 || rs == 5) && !(inst >> 20);
  if (!call && !ret) return;
  if (ret && depth) depth--;
  if (log_enable()) {
    const char *name = "???";
    for (size_t j = 0; j < count; j++) {
      struct symbol *f = &functions[j];
      uint32_t d = (call ? target : pc) - f->start;
      if (!d || d < f->size) { name = f->name; break; }
    }
    log_write("ftrace " FMT_WORD ": %*s%s [%s] -> " FMT_WORD "\n", pc,
              (int)(depth > 40 ? 80 : 2*depth), "", call ? "call" : "ret", name, target);
  }
  if (call) depth++;
}
#endif
