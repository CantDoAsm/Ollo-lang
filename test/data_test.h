#ifndef DATA_TEST
#define DATA_TEST
#include <stdbool.h>
typedef struct {
    bool da_result;
    bool ht_result;
} DataResult;
DataResult test_data(void);
#endif 