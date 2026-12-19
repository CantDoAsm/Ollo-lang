// ollo language bulitin hash table
// using the builtin dynamic array and
// special set/get functions this implementation
// can be used for more than one type and is compile
// time genrated. Similar idea to C++ templates

#ifndef HT_H
#define HT_H
#include "olo_error.h"
#include "common.h"
#include "olo_da.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#define FNV_OFFSET 14695981039346656037UL
#define FNV_PRIME 1099511628211UL
// Generate the definitions of a hash table named 'Table' with the
// value type 'type' and Entry name 'Entry'
static char *ht_strdup(const char *s) {
  size_t len = strlen(s) + 1;
  char *buf = (char *)malloc(len);
  if (!buf) {
    //olo_report_error(NULL, 0, "hash-table string allocation failed\n");
    return NULL;
  }
  memcpy(buf, s, len);
  return buf;
}
#define GEN_HT_HEAD(type, Entry, Table)                                        \
  typedef struct {                                                             \
    const char *key;                                                           \
    type value;                                                                \
  } Entry;                                                                     \
  GEN_DA_HEAD(Entry, Table)                                                    \
                                                                               \
  void deinit_##type##_table(Table *table);                                    \
  const char *type##_table_set_entry(Entry *entries, size_t capacity,          \
                                     const char *key, type value,              \
                                     size_t *p_len);                           \
  bool type##_table_expand(Table *table);                                      \
  const char *type##_table_set(Table *table, const char *key, type value);     \
  bool type##_table_get(Table *table, const char *key, type *value);

// Generate the implementation of a hash table named 'Table' with the
// value type 'type' and Entry name 'Entry'
#define GEN_HT_IMPL(type, Entry, Table)                                        \
  GEN_DA_IMPL(Entry, Table)                                                    \
  void init_##type##_table(Table *table) {                                     \
    init_##Entry##_da(table);                                                  \
    memset(table->items, '\0', table->capacity * sizeof(Entry));               \
  }                                                                            \
  void deinit_##type##_table(Table *table) {                                   \
    for (size_t i = 0; i < table->capacity; i++) {                             \
      free((char *)table->items[i].key);                                       \
    }                                                                          \
    deinit_##Entry##_da(table);                                                \
  }                                                                            \
  olo_u64 hash_##Entry##_key(const char *key) {                                \
    olo_u64 hash = FNV_OFFSET;                                                 \
    for (const char *p = key; *p; p++) {                                       \
      hash ^= (olo_u64)(olo_u8)(*p);                                           \
      hash *= FNV_PRIME;                                                       \
    }                                                                          \
    return hash;                                                               \
  }                                                                            \
  const char *type##_table_set_entry(Entry *entries, size_t capacity,          \
                                     const char *key, type value,              \
                                     size_t *p_len) {                          \
    olo_u64 hash = hash_##Entry##_key(key);                                    \
    size_t index = (size_t)(hash & (olo_u64)(capacity - 1));                   \
    while (entries[index].key != NULL) {                                       \
      if (strcmp(key, entries[index].key) == 0) {                              \
        entries[index].value = value;                                          \
        return entries[index].key;                                             \
      }                                                                        \
      index++;                                                                 \
      if (index >= capacity) {                                                 \
        index = 0;                                                             \
      }                                                                        \
    }                                                                          \
    if (p_len != NULL) {                                                       \
      key = ht_strdup(key);                                                    \
      if (key == NULL)                                                         \
        return NULL;                                                           \
      (*p_len)++;                                                              \
    }                                                                          \
    entries[index].key = (char *)key;                                          \
    entries[index].value = value;                                              \
    return key;                                                                \
  }                                                                            \
  bool type##_table_expand(Table *table) {                                     \
    size_t new_capacity = table->capacity * DA_GROWTH_FACTOR;                  \
    if (table->capacity > new_capacity) {                                      \
      return false; /*overflow, too big!*/                                     \
    }                                                                          \
    Entry *new_entries = calloc(new_capacity, sizeof(Entry));                  \
    if (new_entries == NULL)                                                   \
      return false;                                                            \
    for (size_t i = 0; i < table->capacity; ++i) {                             \
      Entry entry = table->items[i];                                           \
      if (entry.key != NULL) {                                                 \
        type##_table_set_entry(new_entries, new_capacity, entry.key,           \
                               entry.value, NULL);                             \
      }                                                                        \
    }                                                                          \
    free(table->items);                                                        \
    table->items = new_entries;                                                \
    table->capacity = new_capacity;                                            \
    return true;                                                               \
  }                                                                            \
  const char *type##_table_set(Table *table, const char *key, type value) {    \
    if (table->items == NULL) {                                                \
      init_##type##_table(table);                                              \
    }                                                                          \
    if (table->count >= table->capacity / 2) {                                 \
      if (!(type##_table_expand(table))) {                                     \
        return NULL;                                                           \
      }                                                                        \
    }                                                                          \
    return type##_table_set_entry(table->items, table->capacity, key, value,   \
                                  &table->count);                              \
  }                                                                            \
  bool type##_table_get(Table *table, const char *key, type *value) {          \
    olo_u64 hash = hash_##Entry##_key(key);                                    \
    size_t index = (size_t)(hash & (olo_u64)(table->capacity - 1));            \
    while (table->items[index].key != NULL) {                                  \
      if (strcmp(key, table->items[index].key) == 0) {                         \
        /* Key found! Return it*/                                              \
        *value = table->items[index].value;                                    \
        return true;                                                           \
      }                                                                        \
      index++;                                                                 \
      if (index >= table->capacity) {                                          \
        index = 0;                                                             \
      }                                                                        \
    }                                                                          \
    return false;                                                              \
  }
// Generate a hash table named 'Table' with the
// value type 'type' and Entry name 'Entry'
#define GEN_HT(type, Entry, Table)                                             \
  GEN_HT_HEAD(type, Entry, Table) GEN_HT_IMPL(type, Entry, Table)
#endif // HT_H
