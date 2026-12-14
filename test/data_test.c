#include "data_test.h"
#include "olo_da.h"
#include "olo_ht.h"
#include <stdio.h>
#define DA_TEST_SIZE 1000000
#define HT_TEST_SIZE 100000
GEN_DA(int, IntArray)
static bool test_da(void){
    puts("testing dynamic arrays...");
    IntArray arr = {0};
    for (int i = 0; i < DA_TEST_SIZE; ++i){
        append_int_da(&arr, i);
    }
    if (arr.count != DA_TEST_SIZE){
        deinit_int_da(&arr);
        return false;
    }
    printf("capacity of dynamic array after one million insertions is: %zu\n", arr.capacity);
    for (int i = 0; i < DA_TEST_SIZE; ++i){
        pop_int_da(&arr);
    }   
    if (arr.count != 0){
        deinit_int_da(&arr);
        return false;
    }
    for (int i = 0; i < DA_TEST_SIZE; ++i){
        append_int_da(&arr, i);
        pop_int_da(&arr);
    }
    puts("all test passed");
    deinit_int_da(&arr);
    return true;
}
GEN_HT(int, IntEntry, IntTable)
static bool test_ht(){
  puts("testing dynamic arrays");
  IntTable table = {0};
  char key[32];
  int value;

  // Insert 100,000 entries.
  for (int i = 0; i < HT_TEST_SIZE; i++) {
    snprintf(key, sizeof(key), "key_%d", i);

    const char *result = int_table_set(&table, key, i);
    if(result == NULL){
        return false;
    }
  }

  printf("Inserted %d entries. Capacity: %zu\n", HT_TEST_SIZE, table.capacity);
  for (int i = 0; i < HT_TEST_SIZE; i++) {
    snprintf(key, sizeof(key), "key_%d", i);

    if(!int_table_get(&table, key, &value)){
        return false;
    }
    if(!(value == i)){
        return false;
    }
  }
  // Update existing entries.
  for (int i = 0; i < HT_TEST_SIZE; i++) {
    snprintf(key, sizeof(key), "key_%d", i);

    if(int_table_set(&table, key, i * 2) == NULL){
        return false;
    }
  }

  // Verify updated values.
  for (int i = 0; i < HT_TEST_SIZE; i++) {
    snprintf(key, sizeof(key), "key_%d", i);

    if(!int_table_get(&table, key, &value)){
        return false;
    }
    if(!(value == i * 2)){
        return false;
    }
  }

  // Verify missing keys.
  for (int i = HT_TEST_SIZE; i < HT_TEST_SIZE + 1000; i++) {
    snprintf(key, sizeof(key), "key_%d", i);

    if(int_table_get(&table, key, &value)){
        return false;
    }
  }
  deinit_int_table(&table);
  puts("all tests passed");
  return true;
}
DataResult test_data(void){
    bool da_result = test_da();
    bool ht_result = test_ht();
    return (DataResult){da_result, ht_result};
}