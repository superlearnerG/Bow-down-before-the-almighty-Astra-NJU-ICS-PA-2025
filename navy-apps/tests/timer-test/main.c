#include <NDL.h>
#include <stdio.h>

int main(void) {
  NDL_Init(0);
  uint32_t start = NDL_GetTicks();
  for (int i = 1; i <= 4; i++) {
    while (NDL_GetTicks() - start < i * 500u) {}
    printf("timer %d: %u ms\n", i, (unsigned)(NDL_GetTicks()-start));
  }
  NDL_Quit();
  return 0;
}
