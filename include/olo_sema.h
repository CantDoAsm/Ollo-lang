#ifndef OLO_SEMA_H
#define OLO_SEMA_H

#include "olo_parse.h"

/* Checks types, function declarations/calls, and annotates expressions. */
bool analyze_program(Node *program, const char *source_path);
#endif
