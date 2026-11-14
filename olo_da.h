#ifndef DA_H
#define DA_H
#include <stddef.h>
#include <stdlib.h>
#define DA_INIT_SIZE 16
#define DA_GROWTH_FACTOR 2 // can be adjusted
// miserable attempt at C metaprogramming
#define GEN_DA(type, Type)                                                     \
  typedef struct {                                                             \
    size_t capacity, count;                                                    \
    type *items;                                                               \
  } Type##Array;                                                               \
  static void init_##type##_da(Type##Array *arr) {                             \
    arr->count = 0;                                                            \
    arr->capacity = DA_INIT_SIZE;                                              \
    arr->items = malloc(sizeof(type) * arr->capacity);                         \
  }                                                                            \
  static void append_##type##_da(Type##Array *arr, type item) {                \
    if (arr->count == arr->capacity) {                                         \
      arr->capacity *= DA_GROWTH_FACTOR;                                       \
      arr->items = realloc(arr->items, sizeof(type) * arr->capacity);          \
    }                                                                          \
    arr->items[arr->count++] = item;                                           \
  }                                                                            \
  static void pop_##type##_da(Type##Array *arr) {                              \
    if (arr->count > 0)                                                        \
      arr->count--;                                                            \
  }                                                                            \
  static void deinit_##type##_da(Type##Array *arr) { free(arr->items); }

#define GEN_DA_HEAD(type, Type)                                                \
  typedef struct {                                                             \
    size_t capacity, count;                                                    \
    type *items;                                                               \
  } Type##Array;

#define GEN_DA_IMPL(type, Type)                                                \
  static void init_##type##_da(Type##Array *arr) {                             \
    arr->count = 0;                                                            \
    arr->capacity = DA_INIT_SIZE;                                              \
    arr->items = malloc(sizeof(type) * arr->capacity);                         \
  }                                                                            \
  static void append_##type##_da(Type##Array *arr, type item) {                \
    if (arr->count == arr->capacity) {                                         \
      arr->capacity *= DA_GROWTH_FACTOR;                                       \
      arr->items = realloc(arr->items, sizeof(type) * arr->capacity);          \
    }                                                                          \
    arr->items[arr->count++] = item;                                           \
  }                                                                            \
  static void pop_##type##_da(Type##Array *arr) {                              \
    if (arr->count > 0)                                                        \
      arr->count--;                                                            \
  }                                                                            \
  static void deinit_##type##_da(Type##Array *arr) { free(arr->items); }
#endif
