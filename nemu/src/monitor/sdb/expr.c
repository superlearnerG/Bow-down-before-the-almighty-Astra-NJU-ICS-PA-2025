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
#include <memory/vaddr.h>

/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <regex.h>

enum {
  TK_NOTYPE = 256,
  TK_EQ,
  TK_NEQ,
  TK_AND,
  TK_DEC,
  TK_HEX,
  TK_REG,
  TK_DEREF,
  TK_NEG,
};

static struct rule {
  const char *regex;
  int token_type;
} rules[] = {
  {"^[[:space:]]+", TK_NOTYPE},
  {"^0[xX][0-9a-fA-F]+", TK_HEX},
  {"^[0-9]+", TK_DEC},
  {"^\\$[a-zA-Z0-9]+", TK_REG},
  {"==", TK_EQ},
  {"!=", TK_NEQ},
  {"&&", TK_AND},
  {"\\+", '+'},
  {"-", '-'},
  {"\\*", '*'},
  {"/", '/'},
  {"\\(", '('},
  {"\\)", ')'},
};

#define NR_REGEX ARRLEN(rules)

static regex_t re[NR_REGEX] = {};

void init_regex() {
  int i;
  char error_msg[128];
  int ret;

  for (i = 0; i < NR_REGEX; i ++) {
    ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
    if (ret != 0) {
      regerror(ret, &re[i], error_msg, 128);
      panic("regex compilation failed: %s\n%s", error_msg, rules[i].regex);
    }
  }
}

typedef struct token {
  int type;
  char str[32];
} Token;

static Token tokens[4096] __attribute__((used)) = {};
static int nr_token __attribute__((used)) = 0;

static bool make_token(char *e) {
  int position = 0;
  int i;
  regmatch_t pmatch;

  nr_token = 0;

  while (e[position] != '\0') {
    for (i = 0; i < NR_REGEX; i ++) {
      if (regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
        char *substr_start = e + position;
        int substr_len = pmatch.rm_eo;

        position += substr_len;

        if (rules[i].token_type != TK_NOTYPE) {
          if (nr_token >= (int)ARRLEN(tokens)) {
            printf("too many tokens in expression\n");
            return false;
          }
          if (substr_len >= (int)sizeof(tokens[nr_token].str)) {
            printf("token is too long at position %d\n", position - substr_len);
            return false;
          }
          tokens[nr_token].type = rules[i].token_type;
          memcpy(tokens[nr_token].str, substr_start, substr_len);
          tokens[nr_token].str[substr_len] = '\0';
          nr_token++;
        }
        break;
      }
    }

    if (i == NR_REGEX) {
      printf("no match at position %d\n%s\n%*.s^\n", position, e, position, "");
      return false;
    }
  }

  return true;
}

static int eval_pos;
static bool eval_error;
static bool skip_value;

static word_t parse_and(void);

static word_t parse_primary(void) {
  if (eval_pos >= nr_token) {
    eval_error = true;
    return 0;
  }

  Token *t = &tokens[eval_pos];
  if (t->type == TK_DEC || t->type == TK_HEX) {
    char *end = NULL;
    unsigned long long value = strtoull(t->str, &end, t->type == TK_DEC ? 10 : 16);
    if (end == t->str || *end != '\0') eval_error = true;
    eval_pos++;
    return (word_t)value;
  }

  if (t->type == TK_REG) {
    bool ok = false;
    word_t value = isa_reg_str2val(t->str + 1, &ok);
    if (!ok) eval_error = true;
    eval_pos++;
    return value;
  }

  if (t->type == '(') {
    eval_pos++;
    word_t value = parse_and();
    if (eval_pos >= nr_token || tokens[eval_pos].type != ')') {
      eval_error = true;
      return 0;
    }
    eval_pos++;
    return value;
  }

  eval_error = true;
  return 0;
}

static word_t parse_unary(void) {
  if (eval_pos < nr_token && tokens[eval_pos].type == TK_NEG) {
    eval_pos++;
    return (word_t)0 - parse_unary();
  }
  if (eval_pos < nr_token && tokens[eval_pos].type == TK_DEREF) {
    eval_pos++;
    word_t address = parse_unary();
    word_t data = 0;
    if (!eval_error && !skip_value && !vaddr_peek(address, &data)) eval_error = true;
    return data;
  }
  return parse_primary();
}

static word_t parse_mul(void) {
  word_t value = parse_unary();
  while (!eval_error && eval_pos < nr_token &&
         (tokens[eval_pos].type == '*' || tokens[eval_pos].type == '/')) {
    int op = tokens[eval_pos++].type;
    word_t rhs = parse_unary();
    if (skip_value) continue;
    if (op == '/') {
      if (rhs == 0) {
        eval_error = true;
        return 0;
      }
      value /= rhs;
    } else {
      value *= rhs;
    }
  }
  return value;
}

static word_t parse_add(void) {
  word_t value = parse_mul();
  while (!eval_error && eval_pos < nr_token &&
         (tokens[eval_pos].type == '+' || tokens[eval_pos].type == '-')) {
    int op = tokens[eval_pos++].type;
    word_t rhs = parse_mul();
    value = op == '+' ? value + rhs : value - rhs;
  }
  return value;
}

static word_t parse_eq(void) {
  word_t value = parse_add();
  while (!eval_error && eval_pos < nr_token &&
         (tokens[eval_pos].type == TK_EQ || tokens[eval_pos].type == TK_NEQ)) {
    int op = tokens[eval_pos++].type;
    word_t rhs = parse_add();
    value = op == TK_EQ ? (value == rhs) : (value != rhs);
  }
  return value;
}

static word_t parse_and(void) {
  word_t value = parse_eq();
  while (!eval_error && eval_pos < nr_token && tokens[eval_pos].type == TK_AND) {
    eval_pos++;
    bool saved = skip_value;
    skip_value = saved || !value;
    word_t rhs = parse_eq();
    skip_value = saved;
    value = (value != 0 && rhs != 0);
  }
  return value;
}

word_t expr(char *e, bool *success) {
  if (!e || !make_token(e) || !nr_token) {
    *success = false;
    return 0;
  }

  for (int i = 0; i < nr_token; i++) {
    if (tokens[i].type != '*' && tokens[i].type != '-') continue;
    bool unary = i == 0;
    if (!unary) {
      int prev = tokens[i - 1].type;
      unary = !(prev == TK_DEC || prev == TK_HEX || prev == TK_REG || prev == ')');
    }
    if (unary) tokens[i].type = tokens[i].type == '*' ? TK_DEREF : TK_NEG;
  }

  eval_pos = 0;
  eval_error = false;
  word_t value = nr_token == 0 ? 0 : parse_and();
  if (eval_pos != nr_token) eval_error = true;
  *success = !eval_error;
  return eval_error ? 0 : value;
}
