#ifndef OLO_SEMA_H
#define OLO_SEMA_H

// ollo type system:
// ollo's has six primitive types:
// int: 64 bit wide integer
// float: 64 bit float point
// String: a collection of a pointer of a character, the string's length, and
// the size of the allocated memory(heap allocated) String_View: non-owning view
// of a string, storing the a pointer to the first character and the size. bool:
// boolean value that represents either true or false. 0 or 1 are accepted as
// well nil: no value

// binary expressions must have the two sides of the same numerical type
// ollo will have no type coercion. mixed int and float in a binary expression
// must have one side casted into the other to make them of the same type. even
// though booleans can be represnted with numerical 1 or 0. they must not be
// used in mathematical operations nor can they store results thereof

// every variable declaration must be initialised with the type and an initial
// value. 'x: int' or 'b: String' is invalid syntax. No implicit 'zero-values'
// should be assigned when an initial value is missing.

#endif
