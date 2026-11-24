# 01 — Heap buffer overflow

## Bug class:
Heap buffer overflow caused by dereferencing a physical index equal to the ring
capacity.

## Trigger:
The isolated reproducer `bug-lab/01_heap_overflow.c` creates an 8-byte ring and
pushes 8 values. Its faulty push operation increments `tail` to 8 but wraps it
only when `tail > capacity`. It then pops one value and pushes `0xAA`. That
push uses `data + tail`, which points one byte past the 8-byte allocation.
This intentionally failing executable is not registered with CTest.

Reproduce the failure with:
```sh
clang -std=c17 -g -O0 -fno-omit-frame-pointer \
  -fsanitize=address,undefined \
  bug-lab/01_heap_overflow.c -o /tmp/01_heap_overflow
ASAN_OPTIONS=detect_leaks=1 /tmp/01_heap_overflow
```

## Prediction:
Before running the reproducer, I expected AddressSanitizer to report a
one-byte heap-buffer-overflow on the final push. The invalid address should be
exactly one byte past the allocation: `tail == capacity == 8`.

## Observed symptom:
AddressSanitizer reported `heap-buffer-overflow` for a one-byte write, located
0 bytes after the allocated 8-byte region. The report's stack identifies the
write in `ring_buffer_push_byte` and the allocation in `ring_buffer_create`.
The process aborted, as expected for this intentionally failing executable.

## Relevant sanitizer output:
```text
ERROR: AddressSanitizer: heap-buffer-overflow on address 0x502000000018
WRITE of size 1
#0 ring_buffer_push_byte .../bug-lab/01_heap_overflow.c:67
#1 main .../bug-lab/01_heap_overflow.c:102
0x502000000018 is located 0 bytes after 8-byte region
[0x502000000010,0x502000000018)
allocated by thread T0 here:
#0 malloc
#1 ring_buffer_create .../bug-lab/01_heap_overflow.c:41
SUMMARY: AddressSanitizer: heap-buffer-overflow
```

The write stack frame pinpoints the invalid operation; the allocation stack
frame identifies where the affected heap region was created and its bounds.

## Allocation or initialization site:
`ring_buffer_create` in `bug-lab/01_heap_overflow.c:41` allocates
`capacity * sizeof(uint8_t)` bytes. With capacity 8, valid byte indices are
0 through 7.

## Invalid operation site:
`ring_buffer_push_byte` in `bug-lab/01_heap_overflow.c:67` writes through
`data + tail`. On the triggering call, `tail` is 8, so the write is outside the
allocation.

## Violated invariant:
Every physical index dereferenced in the backing array must satisfy
`0 <= index < capacity`. The cursor used to address the next physical slot
must therefore be less than `capacity`.

## Root cause:
The reproducer checks `tail > capacity` after incrementing `tail`. This leaves
`tail == capacity` unchanged, although that value is not a valid array index.
The invalid cursor is created on the eighth push; the actual out-of-bounds
access occurs on the following push.

## Correction:
The defect was isolated to the intentional mutant in
`bug-lab/01_heap_overflow.c`; production `src/ring_buffer.c` did not have this
bug. Production validates that `tail < capacity` and advances it with
`(tail + 1) % capacity`, so it wraps to index 0 before another push can use it.
No production change was needed.

## Regression test:
Added Unity test
`test_push_after_full_pop_wraps_tail_and_preserves_fifo` in
`tests/regression_test.c`, registered as the regular CTest target
`regression_test`. It fills an 8-byte ring, pops the first byte, pushes another
byte, then reads and checks the full queue in FIFO order. This exercises the
boundary state with the production implementation without intentionally
crashing.

Verified with:
```sh
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug \
  -DRING_ENABLE_SANITIZERS=ON
cmake --build build-sanitize
ctest --test-dir build-sanitize --output-on-failure
```

All four CTest tests passed, including the regression test, with ASan/UBSan
enabled.

## Debugger evidence:
The reproducer was compiled with Clang 18.1.3 using debug information and
AddressSanitizer/UndefinedBehaviorSanitizer, then inspected with GDB 15.1.
GDB stopped at the write before it executed:

```sh
gdb --args /tmp/01_heap_overflow
```

At the GDB prompt, I used:
```gdb
break bug-lab/01_heap_overflow.c:67 if ring->tail == ring->capacity
run
print ring->tail
print ring->capacity
print ring->data + ring->tail
bt
```

The observed values and relevant frames were:
```text
Breakpoint at bug-lab/01_heap_overflow.c:67
ring_buffer_push_byte (..., value=170) at bug-lab/01_heap_overflow.c:67
$1 = 8    (ring->tail)
$2 = 8    (ring->capacity)
$3 = 0x502000000018 (ring->data + ring->tail)
#0 ring_buffer_push_byte (...) at bug-lab/01_heap_overflow.c:67
#1 main (...) at bug-lab/01_heap_overflow.c:102
```

The computed pointer is the first address after the 8-byte allocation,
consistent with AddressSanitizer's report.
