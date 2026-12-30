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

#include "sdb.h"
#include <utils.h>

#define NR_WP 32
#define WP_EXPR_MAX 256

typedef struct watchpoint {
  int NO;
  struct watchpoint *next;
  char expression[WP_EXPR_MAX];
  word_t value;
} WP;

static WP wp_pool[NR_WP] = {};
static WP *head = NULL, *free_ = NULL;

void init_wp_pool() {
  for (int i = 0; i < NR_WP; i++) {
    wp_pool[i].NO = i;
    wp_pool[i].next = (i == NR_WP - 1 ? NULL : &wp_pool[i + 1]);
  }
  head = NULL;
  free_ = wp_pool;
}

static WP *new_wp() {
  if (free_ == NULL) return NULL;
  WP *wp = free_;
  free_ = free_->next;
  wp->next = NULL;
  return wp;
}

static void free_wp(WP *wp) {
  wp->next = free_;
  free_ = wp;
}

bool create_watchpoint(const char *expression) {
  if (expression == NULL || *expression == '\0') return false;
  WP *wp = new_wp();
  if (wp == NULL) {
    printf("No free watchpoint is available\n");
    return false;
  }
  bool success = false;
  word_t value = expr((char *)expression, &success);
  if (!success) {
    free_wp(wp);
    printf("Invalid watchpoint expression: %s\n", expression);
    return false;
  }
  if (strlen(expression) >= sizeof(wp->expression)) {
    free_wp(wp);
    printf("Watchpoint expression is too long\n");
    return false;
  }
  strcpy(wp->expression, expression);
  wp->value = value;
  wp->next = head;
  head = wp;
  printf("Watchpoint %d: %s = " FMT_WORD "\n", wp->NO, wp->expression, wp->value);
  return true;
}

bool delete_watchpoint(int no) {
  WP **link = &head;
  while (*link != NULL) {
    if ((*link)->NO == no) {
      WP *wp = *link;
      *link = wp->next;
      free_wp(wp);
      return true;
    }
    link = &(*link)->next;
  }
  return false;
}

void print_watchpoints() {
  if (head == NULL) {
    printf("No watchpoints.\n");
    return;
  }
  for (WP *wp = head; wp != NULL; wp = wp->next) {
    printf("%d: %s = " FMT_WORD "\n", wp->NO, wp->expression, wp->value);
  }
}

void check_watchpoints() {
  for (WP *wp = head; wp != NULL; wp = wp->next) {
    bool success = false;
    word_t value = expr(wp->expression, &success);
    if (!success) {
      printf("Watchpoint %d could not be evaluated: %s\n", wp->NO, wp->expression);
      nemu_state.state = NEMU_STOP;
      continue;
    }
    if (value != wp->value) {
      printf("Watchpoint %d triggered: %s\n", wp->NO, wp->expression);
      printf("Old value = " FMT_WORD ", new value = " FMT_WORD "\n",
             wp->value, value);
      wp->value = value;
      nemu_state.state = NEMU_STOP;
    }
  }
}
