/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <assert.h>
#include <string.h>

#include <unistd.h>

// A full depth-8 tree has at most 256 literals and 255 internal nodes.
static char buf[8192];
static size_t used;

static void token(char c) {
  assert(used + 3 < sizeof(buf));
  if (rand() % 3 == 0) buf[used++] = ' ';
  buf[used++] = c;
}

static void gen_rand_expr(unsigned depth) {
  if (!depth || rand() % 3 == 0) {
    assert(used + 16 < sizeof(buf));
    used += sprintf(buf + used, "%uu", (unsigned)rand());
    return;
  }
  bool parens = rand() & 1;
  if (parens) token('(');
  gen_rand_expr(depth-1);
  char op = "+-*/"[rand()%4];
  token(op);
  // The divisor is a nonzero uint32 literal. Factor and term precedence
  // is still decided independently by the host C compiler and SDB.
  if (op == '/') used += sprintf(buf+used, "%uu", (unsigned)rand()%1024 + 1);
  else gen_rand_expr(depth-1);
  if (parens) token(')');
}

int main(int argc, char **argv) {
  int n = argc > 1 ? atoi(argv[1]) : 1;
  srand(argc > 2 ? strtoul(argv[2], NULL, 0) : time(NULL));
  char dir[] = "./expr-XXXXXX";
  if (!mkdtemp(dir) || chdir(dir)) return 1;
  // Batch cases to amortize process startup. No input is passed to the shell.
  while (n > 0) {
    int batch = n > 512 ? 512 : n;
    FILE *fp = fopen("oracle.c", "w");
    if (!fp) return 1;
    fputs("#include <stdio.h>\nint main(void){\n", fp);
    for (int i = 0; i < batch; i++) {
      used = 0;
      gen_rand_expr(8);
      buf[used] = 0;
      fprintf(fp, "printf(\"%%u \", (unsigned)(%s));puts(\"", buf);
      for (char *p = buf; *p; p++) if (*p != 'u') fputc(*p, fp);
      fputs("\");\n", fp);
    }
    fputs("}\n", fp);
    if (fclose(fp) || system("gcc -Werror -O0 oracle.c -o oracle") || system("./oracle")) return 1;
    n -= batch;
  }
  unlink("oracle.c");
  unlink("oracle");
  if (chdir("..") || rmdir(dir)) return 1;
  return 0;
}
