# 04 — Uninitialized read

## Bug class:
Uninitialized read: returning and using a byte from allocated storage before
any value has been written to that slot.

## Trigger:
`bug-lab/04_uninitialized_read.c` creates an empty ring and calls a deliberately
faulty `buggy_pop_byte` that reads `ring->data[ring->head]` without checking
`ring->used`. The value is formatted for output to make Memcheck observe its
use. This reproducer is not registered with CTest.

Build and run with ASan/UBSan:
```sh
clang -std=c17 -g -O0 -fno-omit-frame-pointer \
  -fsanitize=address,undefined -Iinclude \
  bug-lab/04_uninitialized_read.c src/ring_buffer.c \
  -o /tmp/04_uninitialized_read_asan
ASAN_OPTIONS=detect_leaks=1 /tmp/04_uninitialized_read_asan
```

Build a separate, non-sanitized debug executable for Memcheck:
```sh
clang -std=c17 -g -O0 -fno-omit-frame-pointer -Iinclude \
  bug-lab/04_uninitialized_read.c src/ring_buffer.c \
  -o /tmp/04_uninitialized_read_memcheck
valgrind --track-origins=yes --error-exitcode=99 \
  /tmp/04_uninitialized_read_memcheck
```

## Prediction:
Before running it, I expected ASan/UBSan not to identify the uninitialized
value, because they do not track definedness of ordinary heap bytes. I expected
Valgrind Memcheck to report that the value originated in the `malloc` call and
was later used by `printf`.

## Observed symptom:
ASan/UBSan exited successfully and printed a byte value; it did not report the
uninitialized read. Memcheck reported both use of an uninitialized value and
conditional branches depending on it while `printf` formatted the value. The
origin trace pointed to the backing allocation in `ring_buffer_create`.

## Relevant sanitizer output:
ASan/UBSan produced no diagnostic for this bug (exit status 0). The
complementary Memcheck output was:
```text
Use of uninitialised value of size 8
 at ...: _itoa_word
 by ...: printf
 by ...: main (bug-lab/04_uninitialized_read.c:18)
Uninitialised value was created by a heap allocation
 at ...: malloc
 by ...: ring_buffer_create (src/ring_buffer.c:22)
 by ...: main (bug-lab/04_uninitialized_read.c:13)
```

Memcheck reports when the undefined byte affects formatting/control flow; it
also traces the byte back to its allocation.

## Allocation or initialization site:
`ring_buffer_create` in `src/ring_buffer.c:22` allocates the backing bytes with
`malloc`; it does not initialize them. The faulty pop runs while the ring is
empty, so no push has initialized the byte.

## Invalid operation site:
`buggy_pop_byte` in `bug-lab/04_uninitialized_read.c:7` reads
`ring->data[ring->head]` despite `ring->used == 0`. `printf` later makes the
undefined value observable.

## Violated invariant:
A ring may expose only the `used` bytes that have been written and not yet
removed. When `used == 0`, pop must return `RING_ERROR_EMPTY` without reading
the backing storage or changing the output value.

## Root cause:
The faulty pop bypasses the empty-state check. `malloc` supplies storage but
does not initialize its contents; allocating a byte does not make it valid
queue data.

## Correction:
The production `ring_buffer_pop_byte` checks `ring->used == 0` and returns
`RING_ERROR_EMPTY` before reading `ring->data`. It also leaves the caller's
output unchanged. No production change was needed.

## Regression test:
Added Unity test `test_empty_pop_does_not_expose_uninitialized_data` to
`tests/regression_test.c`. It pops from an empty ring, expects
`RING_ERROR_EMPTY`, verifies the output sentinel was not changed, and confirms
the ring remains empty. It passes in the regular sanitizer test suite.

## Debugger evidence:
The reproducer was inspected with GDB 15.1 at `buggy_pop_byte`:
```gdb
break bug-lab/04_uninitialized_read.c:7
run
print ring->used
print ring->head
print ring->data
bt
```

Before the invalid read, GDB showed `ring->used == 0` and `ring->head == 0`.
The relevant stack was:
```text
#0 buggy_pop_byte (...) at bug-lab/04_uninitialized_read.c:7
#1 main (...) at bug-lab/04_uninitialized_read.c:17
```