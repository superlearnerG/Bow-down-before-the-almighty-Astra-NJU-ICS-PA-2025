#include <am.h>
#include <klib.h>

int main(void) {
  unsigned char a[32], b[32];
  for (int i = 0; i < 32; i++) b[i] = i+1;
  for (int l = 0; l <= 32; l++) for (int r = l; r <= 32; r++) {
    assert(memcpy(a, b, 32) == a);
    assert(memset(a+l, 0xab, r-l) == a+l);
    for (int k = 0; k < 32; k++) assert(a[k] == (k < l || k >= r ? k+1 : 0xab));
    assert(memcmp(a, b, l) == 0);
    assert((memcmp(a,b,32)>0) == (r>l));
    memcpy(a+l, b+l, r-l);
    assert(!memcmp(a,b,32));
    for (int d = 0; d <= 32-(r-l); d++) {
      memcpy(a,b,32);
      assert(memmove(a+d,a+l,r-l) == a+d);
      for (int k = 0; k < 32; k++)
        assert(a[k] == (k >= d && k < d+r-l ? k-d+l+1 : k+1));
    }
  }
  char s[80];
  assert(strcpy(s, "ab") == s && strcat(s, "cd") == s && strlen(s) == 4);
  assert(!strncmp(s, "abcx", 3) && strcmp(s, "abcx") < 0);
  assert(strcmp("\xff", "\x01") > 0 && !strncmp("a","b",0));
  strncpy(s,"abc",6);
  assert(!memcmp(s,"abc\0\0\0",6));
  strncpy(s,"hello",3);
  assert(!strcmp(s,"hel"));
  sprintf(s,"%d,%d,%u,%08x", (-2147483647-1), 2147483647, 4294967295u, 42);
  assert(!strcmp(s, "-2147483648,2147483647,4294967295,0000002a"));
  sprintf(s,"%lld:%ld:%-5.3s:%+06d:%%", -9223372036854775807LL-1, 12L, "bytes", -4);
  assert(!strcmp(s, "-9223372036854775808:12:byt  :-00004:%"));
  assert(snprintf(s,4,"%40u",1u)==40 && !strcmp(s,"   "));
  assert(snprintf(NULL,0,"%s", "hello")==5);
  printf("klib PASS\n");
  return 0;
}
