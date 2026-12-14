#ifndef OLO_SEMA_H
#define OLO_SEMA_H

#include "olo_parse.h"

/* Checks types and annotates expressions; mixed types require explicit casts. */
bool analyze_program(Node *program, const char *source_path);
#endif
