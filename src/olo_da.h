// ollo language dynamic arrays
// C doesn't provide dynamic arrays
// below is an implementation using macro code
// generation to be reusable for multiple types

#ifndef DA_H
#define DA_H
#include <stddef.h>
#include <stdlib.h>
#define DA_INIT_SIZE 16
#define DA_GROWTH_FACTOR 2

// Generate the definitions of a dynamic array of type 'type' and name 'Type'
#define GEN_DA_HEAD(type, Type)                                                \
  typedef struct {                                                             \
    type *items;                                                               \
    size_t count, capacity;                                                    \
                                                                               \
  } Type;                                                                      \
  void init_##type##_da(Type *arr);                                            \
  void append_##type##_da(Type *arr, type item);                               \
  void pop_##type##_da(Type *arr);                                             \
  void pop_##type##_da(Type *arr);                                             \
  void deinit_##type##_da(Type *arr);

// Generate the implementation of a dynamic array of type 'type' and name 'Type'
#define GEN_DA_IMPL(type, Type)                                                \
  void init_##type##_da(Type *arr) {                                           \
    arr->count = 0;                                                            \
    arr->capacity = DA_INIT_SIZE;                                              \
    arr->items = malloc(sizeof(type) * arr->capacity);                         \
  }                                                                            \
  void append_##type##_da(Type *arr, type item) {                              \
    if (arr->items == NULL) {                                                  \
      init_##type##_da(arr);                                                   \
    }                                                                          \
    if (arr->count == arr->capacity) {                                         \
      arr->capacity *= DA_GROWTH_FACTOR;                                       \
      arr->items = realloc(arr->items, sizeof(type) * arr->capacity);          \
    }                                                                          \
    arr->items[arr->count++] = item;                                           \
  }                                                                            \
  void pop_##type##_da(Type *arr) {                                            \
    if (arr->count > 0)                                                        \
      arr->count--;                                                            \
  }                                                                            \
  void deinit_##type##_da(Type *arr) { free(arr->items); }
// Generate a dynamic array of type 'type' and name 'Type'
#define GEN_DA(type, Type) GEN_DA_HEAD(type, Type) GEN_DA_IMPL(type, Type)
#endif
