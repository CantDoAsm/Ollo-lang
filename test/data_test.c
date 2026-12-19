#define _POSIX_C_SOURCE 199309L   // must come before any #include, needed for clock_gettime with -std=c11
#include "data_test.h"
#include "olo_da.h"
#include "olo_ht.h"
#include <stdio.h>
#include <time.h>

#define DA_TEST_SIZE 1000000
#define HT_TEST_SIZE 100000

static double now_ms(void){
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

GEN_DA(int, IntArray)
static bool test_da(void){
    puts("testing dynamic arrays...");
    IntArray arr = {0};
    double total_start = now_ms();
    double t;

    // Phase 1: append
    t = now_ms();
    for (int i = 0; i < DA_TEST_SIZE; ++i){
        append_int_da(&arr, i);
    }
    printf("  append %d items:        %8.3f ms\n", DA_TEST_SIZE, now_ms() - t);
    if (arr.count != DA_TEST_SIZE) goto fail;
    printf("capacity of dynamic array after one million insertions is: %zu\n", arr.capacity);

    // Phase 2: pop
    t = now_ms();
    for (int i = 0; i < DA_TEST_SIZE; ++i){
        pop_int_da(&arr);
    }
    printf("  pop %d items:           %8.3f ms\n", DA_TEST_SIZE, now_ms() - t);
    if (arr.count != 0) goto fail;

    // Phase 3: interleaved append/pop
    t = now_ms();
    for (int i = 0; i < DA_TEST_SIZE; ++i){
        append_int_da(&arr, i);
        pop_int_da(&arr);
    }
    printf("  append+pop x%d:         %8.3f ms\n", DA_TEST_SIZE, now_ms() - t);
    if (arr.count != 0) goto fail;

    puts("all test passed");
    printf("  dynamic array total:       %8.3f ms\n", now_ms() - total_start);
    deinit_int_da(&arr);
    return true;

fail:
    printf("  dynamic array FAILED after %.3f ms\n", now_ms() - total_start);
    deinit_int_da(&arr);
    return false;
}

GEN_HT(int, IntEntry, IntTable)
static bool test_ht(void){
    puts("testing hash maps");
    IntTable table = {0};
    char key[32];
    int value;
    double total_start = now_ms();
    double t;

    // Phase 1: insert
    t = now_ms();
    for (int i = 0; i < HT_TEST_SIZE; i++) {
        snprintf(key, sizeof(key), "key_%d", i);
        if (int_table_set(&table, key, i) == NULL) goto fail;
    }
    printf("  insert %d entries:    %8.3f ms\n", HT_TEST_SIZE, now_ms() - t);
    printf("Inserted %d entries. Capacity: %zu\n", HT_TEST_SIZE, table.capacity);

    // Phase 2: lookup
    t = now_ms();
    for (int i = 0; i < HT_TEST_SIZE; i++) {
        snprintf(key, sizeof(key), "key_%d", i);
        if (!int_table_get(&table, key, &value)) goto fail;
        if (value != i) goto fail;
    }
    printf("  lookup %d entries:    %8.3f ms\n", HT_TEST_SIZE, now_ms() - t);

    // Phase 3: update existing
    t = now_ms();
    for (int i = 0; i < HT_TEST_SIZE; i++) {
        snprintf(key, sizeof(key), "key_%d", i);
        if (int_table_set(&table, key, i * 2) == NULL) goto fail;
    }
    printf("  update %d entries:    %8.3f ms\n", HT_TEST_SIZE, now_ms() - t);

    // Phase 4: verify updates
    t = now_ms();
    for (int i = 0; i < HT_TEST_SIZE; i++) {
        snprintf(key, sizeof(key), "key_%d", i);
        if (!int_table_get(&table, key, &value)) goto fail;
        if (value != i * 2) goto fail;
    }
    printf("  verify updates:            %8.3f ms\n", now_ms() - t);

    // Phase 5: missing keys
    t = now_ms();
    for (int i = HT_TEST_SIZE; i < HT_TEST_SIZE + 1000; i++) {
        snprintf(key, sizeof(key), "key_%d", i);
        if (int_table_get(&table, key, &value)) goto fail;
    }
    printf("  1000 missing lookups:      %8.3f ms\n", now_ms() - t);

    puts("all tests passed");
    printf("  hash table total:          %8.3f ms\n", now_ms() - total_start);
    deinit_int_table(&table);
    return true;

fail:
    printf("  hash table FAILED after %.3f ms\n", now_ms() - total_start);
    deinit_int_table(&table);
    return false;
}

DataResult test_data(void){
    bool da_result = test_da();
    bool ht_result = test_ht();
    return (DataResult){da_result, ht_result};
}