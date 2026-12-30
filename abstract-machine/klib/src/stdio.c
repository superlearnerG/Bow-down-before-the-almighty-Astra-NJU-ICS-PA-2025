#include <am.h>
#include <klib.h>
#include <klib-macros.h>
#include <stdarg.h>
#include <stdint.h>

#if !defined(__ISA_NATIVE__) || defined(__NATIVE_USE_KLIB__)

typedef struct {
  char *out;
  size_t cap;
  size_t pos;
  bool console;
} FormatOutput;

static void emit_char(FormatOutput *o, char ch) {
  if (o->console) {
    putch(ch);
  } else if (o->cap != 0 && o->pos + 1 < o->cap) {
    o->out[o->pos] = ch;
  }
  o->pos++;
}

static void repeat(FormatOutput *o, int n, char ch) {
  while (n-- > 0) emit_char(o, ch);
}

static int format(FormatOutput *o, const char *fmt, va_list ap) {
  while (*fmt != '\0') {
    if (*fmt != '%') {
      emit_char(o, *fmt++);
      continue;
    }
    fmt++;
    if (*fmt == '%') {
      emit_char(o, '%');
      fmt++;
      continue;
    }

    bool zero_pad = false, left = false, alt = false;
    char sign = 0;
    while (*fmt == '-' || *fmt == '0' || *fmt == '#' || *fmt == '+' || *fmt == ' ') {
      if (*fmt == '-') left = true;
      else if (*fmt == '0') zero_pad = true;
      else if (*fmt == '#') alt = true;
      else if (!sign || *fmt == '+') sign = *fmt;
      fmt++;
    }
    int width = 0, precision = -1;
    if (*fmt == '*') { fmt++; width = va_arg(ap, int); }
    else while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
    if (width < 0) { left = true; width = -width; }
    if (*fmt == '.') {
      fmt++;
      precision = 0;
      if (*fmt == '*') { fmt++; precision = va_arg(ap, int); }
      else while (*fmt >= '0' && *fmt <= '9') precision = precision * 10 + (*fmt++ - '0');
    }
    int length = 0;
    if (*fmt == 'l') { fmt++; length++; if (*fmt == 'l') { fmt++; length++; } }
    else if (*fmt == 'z' || *fmt == 't') { fmt++; length = 3; }
    else if (*fmt == 'h') { fmt++; length--; if (*fmt == 'h') { fmt++; length--; } }
    char spec = *fmt;
    if (!spec) break;
    fmt++;
    if (spec == 's' || spec == 'c') {
      char c;
      const char *s;
      int n = 0;
      if (spec == 'c') { c = va_arg(ap, int); s = &c; n = 1; }
      else {
        s = va_arg(ap, const char *);
        if (!s) s = "(null)";
        while ((precision < 0 || n < precision) && s[n]) n++;
      }
      if (!left) repeat(o, width - n, ' ');
      for (int i = 0; i < n; i++) emit_char(o, s[i]);
      if (left) repeat(o, width - n, ' ');
      continue;
    }
    int base = spec == 'x' || spec == 'X' || spec == 'p' ? 16 : spec == 'o' ? 8 : 10;
    uint64_t value;
    if (spec == 'd' || spec == 'i') {
      int64_t v = length == 3 ? va_arg(ap, ptrdiff_t) : length == 2 ? va_arg(ap, long long) :
                  length == 1 ? va_arg(ap, long) : va_arg(ap, int);
      if (length == -1) v = (short)v;
      if (length == -2) v = (signed char)v;
      if (v < 0) sign = '-';
      value = v < 0 ? 0 - (uint64_t)v : (uint64_t)v;
    } else if (base != 10 || spec == 'u') {
      sign = 0;
      value = spec == 'p' ? (uintptr_t)va_arg(ap, void *) :
              length == 3 ? va_arg(ap, size_t) : length == 2 ? va_arg(ap, unsigned long long) :
              length == 1 ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
      if (length == -1) value = (unsigned short)value;
      if (length == -2) value = (unsigned char)value;
    } else {
      emit_char(o, '%'); emit_char(o, spec);
      continue;
    }
    bool prefix = spec == 'p' || (base == 16 && value && alt);
    char digits[24];
    const char *alphabet = spec == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
    int n = 0;
    if (value || precision != 0) do {
      digits[n++] = alphabet[value % base];
      value /= base;
    } while (value);
    if (alt && base == 8 && (!n || digits[n-1] != '0') && precision <= n) precision = n + 1;
    int zeros = precision > n ? precision - n : 0;
    int pad = width - n - zeros - (sign != 0) - 2*prefix;
    if (zero_pad && !left && precision < 0 && pad > 0) { zeros += pad; pad = 0; }
    if (!left) repeat(o, pad, ' ');
    if (sign) emit_char(o, sign);
    if (prefix) { emit_char(o, '0'); emit_char(o, spec == 'X' ? 'X' : 'x'); }
    repeat(o, zeros, '0');
    while (n) emit_char(o, digits[--n]);
    if (left) repeat(o, pad, ' ');
  }
  if (!o->console && o->cap != 0) {
    size_t end = o->pos < o->cap ? o->pos : o->cap - 1;
    o->out[end] = '\0';
  }
  return (int)o->pos;
}

int printf(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  FormatOutput output = { .out = NULL, .cap = 0, .pos = 0, .console = true };
  int ret = format(&output, fmt, ap);
  va_end(ap);
  return ret;
}

int vsprintf(char *out, const char *fmt, va_list ap) {
  FormatOutput output = { .out = out, .cap = (size_t)-1, .pos = 0, .console = false };
  return format(&output, fmt, ap);
}

int sprintf(char *out, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int ret = vsprintf(out, fmt, ap);
  va_end(ap);
  return ret;
}

int vsnprintf(char *out, size_t n, const char *fmt, va_list ap) {
  FormatOutput output = { .out = out, .cap = n, .pos = 0, .console = false };
  return format(&output, fmt, ap);
}

int snprintf(char *out, size_t n, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int ret = vsnprintf(out, n, fmt, ap);
  va_end(ap);
  return ret;
}

#endif
