#ifndef VALUE_H
#define VALUE_H
#include "common.h"
#include "olo_da.h"
#include <string.h>
// Ollo lang values:
// As things stand, and per the statically typed goal of the language;
// I'll define six primitive main types, they are as follows:
// int: signed 64 bit integer, may support variable widths are signednesses
// later float: signed 64 bit float. boolean: one byte value, either 'true' or
// 'false' also representable as numeric 1 & 0 nil: no value: uninitialised or
// missing value string_view: non-owning two `word` strucure containing the
// `length` and a pointer of the first character of a string string: heap
// allocated, interned strings with dynamic sizes. With three properties: item:
// a pointer to the first character. Cap: the capacity of the current allocated
// memory block len: the actual number of stored characters
// typedef struct {} olo_String;
#define NUM_AS_VAL(num)                                                        \
  (Value) { .type = VT_INT, .as.integer = num }
#define DEC_AS_VAL(num)                                                        \
  (Value) { .type = VT_DEC, .as.decimal = num }
#define CSTR_AS_VAL(cstr_ptr)                                                  \
  (Value) {                                                                    \
    .type = VT_SV,                                                       \
    .as.sv = (olo_StringView){.str = (cstr_ptr), .len = strlen((cstr_ptr))},   \
  }
GEN_DA_HEAD(olo_c8, olo_String)
typedef struct {
  const char *str;
  size_t len;
} olo_StringView;
struct OlloStruct;
typedef struct OlloStruct OlloStruct;
typedef enum {
  VT_STR,
  VT_SV,
  VT_INT,
  VT_DEC,
  VT_BOOLEAN,
  VT_STRUCT,
  VT_NIL,
  VT_INVALID, // used in semantic analysis
} ValueType;
typedef struct {
  ValueType type; // storing the type even though it is supposed to be dynamic,
                  // this is because i am lazy.
  union as {
    olo_String string;
    olo_StringView sv;
    olo_i64 integer;
    double decimal;
    olo_u8 boolean;
    olo_u8 *nil; // should be always NULL
    OlloStruct *structure;
  } as;
} Value;
struct OlloStruct {
  size_t field_count;
  Value fields[];
};
olo_i64 int_to_dec(Value val);
double dec_to_int(Value val);
#endif
