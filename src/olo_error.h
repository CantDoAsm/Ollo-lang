#ifndef OLO_ERROR_H
#define OLO_ERROR_H

#include <stddef.h>
#include <stdarg.h>

void olo_report_error(const char *file, size_t line, const char *format, ...);
void olo_vreport_error(const char *file, size_t line, const char *format,
                       va_list args);

#endif
