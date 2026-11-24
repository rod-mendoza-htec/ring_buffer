# 05 — Wraparound arithmetic underflow

## Bug class:
Unsigned `size_t` underflow in a ring-buffer transfer-length calculation.

## Trigger:
The isolated reproducer `bug-lab/05_wraparound_underflow.c` prepares a ring
with capacity 8, head at 7, and 2 readable bytes spanning the end and start of
the backing array. Its faulty second-chunk calculation is
`capacity - (head + requested)`, which evaluates to `8 - (7 + 2)`. The unsigned
subtraction wraps to `SIZE_MAX`; the result is then passed as a `memcpy` length.
This intentionally failing executable is not registered with CTest.

Build and run with:
```sh
clang -std=c17 -g -O0 -fno-omit-frame-pointer \
  -fsanitize=address,undefined -Iinclude \
  bug-lab/05_wraparound_underflow.c src/ring_buffer.c \
  -o /tmp/05_wraparound_underflow
ASAN_OPTIONS=detect_leaks=1 /tmp/05_wraparound_underflow
```

## Prediction:
Before running it, I expected the subtraction to wrap because the requested
range crosses the physical end of the array. ASan should catch the resulting
invalid copy length when `memcpy` receives it.

## Observed symptom:
ASan reported `negative-size-param: (size=-1)` at the second `memcpy`. On this
64-bit system the computed `size_t` was `18446744073709551615`
(`SIZE_MAX`). The process aborted.

## Relevant sanitizer output:
```text
ERROR: AddressSanitizer: negative-size-param: (size=-1)
#0 __asan_memcpy
#1 buggy_read .../bug-lab/05_wraparound_underflow.c:16
#2 main .../bug-lab/05_wraparound_underflow.c:47
SUMMARY: AddressSanitizer: negative-size-param
```

The report points to the transfer operation that consumed the invalid length.
The arithmetic underflow itself is defined unsigned arithmetic, so UBSan does
not diagnose it as signed overflow.

## Allocation or initialization site:
`ring_buffer_create` in `src/ring_buffer.c:22` allocates the 8-byte backing
array. The reproducer initializes ring contents through normal push/pop
operations so the copy failure is isolated to the faulty length calculation.

## Invalid operation site:
`buggy_read` in `bug-lab/05_wraparound_underflow.c:16` passes
`second_chunk == SIZE_MAX` to `memcpy`.

## Violated invariant:
For a read split across the physical end of the ring, the sum of the first and
second copy lengths must equal the requested readable length. Each length
must be bounded by the bytes available in its corresponding contiguous region.

## Root cause:
The faulty expression subtracts the end position from the capacity after
adding `head + requested`. For a request that wraps, that sum exceeds capacity,
so unsigned subtraction produces a very large transfer length. The wrapped
remainder should instead be calculated from the requested length minus the
first contiguous chunk.

## Correction:
The production `ring_buffer_read` computes `read` as no greater than the
number of used bytes, computes the first contiguous span as
`capacity - head`, and uses `read - span` for the second copy only when the
read crosses the boundary. This keeps both `memcpy` lengths bounded. No
production change was needed.

## Regression test:
Added Unity test `test_read_across_wraparound_uses_valid_transfer_length` to
`tests/regression_test.c`. It positions the read cursor at index 7, leaves two
logical bytes spanning indices 7 and 0, reads both, and checks the byte count
and FIFO values. It passes under ASan/UBSan.

## Debugger evidence:
The reproducer was inspected with GDB 15.1 immediately before the second
`memcpy`:
```gdb
break bug-lab/05_wraparound_underflow.c:16
run
print ring->head
print ring->capacity
print requested
print second_chunk
bt
```

GDB showed `head = 7`, `capacity = 8`, `requested = 2`, and
`second_chunk = 18446744073709551615`. The relevant stack was:
```text
#0 buggy_read (...) at bug-lab/05_wraparound_underflow.c:16
#1 main (...) at bug-lab/05_wraparound_underflow.c:47
```