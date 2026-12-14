#include "vm_test.h"
#include "olo_vm.h"

bool vm_test(void) {
    olo_VM vm;
    init_vm(&vm);

    olo_i64 two = add_const(&vm.chunk, NUM_AS_VAL(2));
    olo_i64 three = add_const(&vm.chunk, NUM_AS_VAL(3));
    emit_const(&vm.chunk, (size_t)two, 1);
    emit_const(&vm.chunk, (size_t)three, 1);
    add_opcode(&vm.chunk, OC_IADD, 1);

    bool passed = run_vm(&vm) == ER_NO_ERR &&
                  vm.stack.count == 1 &&
                  vm.stack.items[0].as.integer == 5;

    free_vm(&vm);
    return passed;
}
