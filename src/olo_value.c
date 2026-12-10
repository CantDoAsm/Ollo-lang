#include "olo_value.h"
#include "common.h"

olo_i64 int_to_dec(Value val) { return (olo_i64)val.as.decimal; }
double dec_to_int(Value val) { return (double)val.as.integer; }
