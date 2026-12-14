#include "olo_error.h"
#include <stdarg.h>
#include <stdio.h>

void olo_report_error(const char *file, size_t line, const char *format, ...) {
  va_list args;
  va_start(args, format);
  olo_vreport_error(file, line, format, args);
  va_end(args);
}

void olo_vreport_error(const char *file, size_t line, const char *format,
                       va_list args) {
  fprintf(stderr, "ollo: ");
  if (file) {
    fprintf(stderr, "%s", file);
    if (line > 0) {
      fprintf(stderr, ":%zu", line);
    }
    fprintf(stderr, ": ");
  }
  fputs("error: ", stderr);
  vfprintf(stderr, format, args);
}
