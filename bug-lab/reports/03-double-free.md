# 03 — Double free

## Bug class:
Double free: releasing the same heap allocation twice.

## Trigger:
The isolated reproducer `bug-lab/03_double_free.c` creates a ring and calls a
faulty destruction function. That function calls `free(ring->data)` twice
without clearing or otherwise relinquishing the pointer after the first free.
The executable is intentionally not registered with CTest.

Build and run it with:
```sh
clang -std=c17 -g -O0 -fno-omit-frame-pointer \
  -fsanitize=address,undefined -Iinclude \
  bug-lab/03_double_free.c src/ring_buffer.c \
  -o /tmp/03_double_free
ASAN_OPTIONS=detect_leaks=1 /tmp/03_double_free
```

## Prediction:
Before running it, I expected ASan to report an attempt to free the same
allocation twice. The first free should be attributed to the first `free` in
`buggy_destroy`; the invalid operation should be the second one.

## Observed symptom:
ASan reported `attempting double-free` at the second `free` in
`buggy_destroy`. Its report showed the same 8-byte address was freed first at
line 6 and then again at line 7. The process aborted with a nonzero status.

## Relevant sanitizer output:
```text
ERROR: AddressSanitizer: attempting double-free on 0x502000000010
#1 buggy_destroy .../bug-lab/03_double_free.c:7
freed by thread T0 here:
#1 buggy_destroy .../bug-lab/03_double_free.c:6
previously allocated by thread T0 here:
#1 ring_buffer_create .../src/ring_buffer.c:22
SUMMARY: AddressSanitizer: attempting double-free
```

The allocation and both free frames identify the exact allocation lifetime and
the second release that violates it.

## Allocation or initialization site:
`ring_buffer_create` in `src/ring_buffer.c:22` allocates the ring's backing
storage.

## Invalid operation site:
The second `free(ring->data)` in `bug-lab/03_double_free.c:7` attempts to
release an allocation that was already freed at line 6.

## Violated invariant:
Each live allocation has one owner responsible for releasing it exactly once.
After release, the owner must no longer treat that allocation as live.

## Root cause:
The faulty destruction path calls `free` twice using the same unchanged
pointer. It fails to clear the owning pointer or make the second release
conditional on the allocation still being live.

## Correction:
The production `ring_buffer_destroy` frees the allocation once, sets
`ring->data` to `NULL`, and resets the ring state. Calling it again is safe
because `free(NULL)` is valid. No production change was needed.

## Regression test:
Added Unity test `test_destroy_can_be_called_twice_without_double_free` to
`tests/regression_test.c`. It destroys the ring twice and verifies its owner
pointer remains null and capacity remains zero. The test passes under
ASan/UBSan, so a future non-idempotent destruction regression is caught
without putting the intentional double-free executable in CTest.

## Debugger evidence:
The reproducer was built with Clang 18.1.3 and inspected with GDB 15.1:
```sh
gdb --args /tmp/03_double_free
```

At the GDB prompt:
```gdb
break bug-lab/03_double_free.c:7
run
print ring->data
bt
```

GDB stopped at the second `free` with `ring->data` still equal to
`0x502000000010`. The relevant stack was:
```text
#0 buggy_destroy (...) at bug-lab/03_double_free.c:7
#1 main (...) at bug-lab/03_double_free.c:17
```