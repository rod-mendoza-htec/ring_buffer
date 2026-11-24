# 06 — Allocation-size overflow

## Bug class:
Unsigned integer overflow while calculating `element_count * element_size`
for a heap allocation.

## Trigger:
The standalone reproducer `bug-lab/06_allocation_overflow.c` uses
`element_count = SIZE_MAX / sizeof(uint16_t) + 5`. On the tested 64-bit system,
the count is `9223372036854775812`; multiplying it by the 2-byte element size
wraps to an allocation size of 8 bytes. The program then writes to
`elements[4]`, which requires bytes beyond that undersized allocation. This
intentionally failing program is not registered with CTest.

Build and run with:
```sh
clang -std=c17 -g -O0 -fno-omit-frame-pointer \
  -fsanitize=address,undefined \
  bug-lab/06_allocation_overflow.c -o /tmp/06_allocation_overflow
ASAN_OPTIONS=detect_leaks=1 /tmp/06_allocation_overflow
```

## Prediction:
Before running it, I expected the multiplication to wrap to a small allocation
and the first write beyond those 8 allocated bytes to trigger ASan. I did not
expect UBSan to report unsigned wraparound, because unsigned overflow is
defined modulo arithmetic in C.

## Observed symptom:
ASan reported a 2-byte heap-buffer-overflow at `elements[4]`, exactly at the
end of the 8-byte allocation. GDB confirmed that the very large element count
produced `allocation_size == 8`. No UBSan arithmetic finding was emitted.

## Relevant sanitizer output:
```text
ERROR: AddressSanitizer: heap-buffer-overflow on address 0x502000000018
WRITE of size 2
#0 main .../bug-lab/06_allocation_overflow.c:14
0x502000000018 is located 0 bytes after 8-byte region
[0x502000000010,0x502000000018)
allocated by thread T0 here:
#0 malloc
#1 main .../bug-lab/06_allocation_overflow.c:9
SUMMARY: AddressSanitizer: heap-buffer-overflow
```

The sanitizer catches the later invalid write, not the unsigned multiplication
that created the undersized allocation.

## Allocation or initialization site:
`malloc(allocation_size)` in `bug-lab/06_allocation_overflow.c:9` receives 8
bytes after the `size_t` product wraps.

## Invalid operation site:
`elements[4] = 0xBEEF` in `bug-lab/06_allocation_overflow.c:14` writes two bytes
at offset 8, immediately beyond the allocation.

## Violated invariant:
The allocated byte count must be at least `element_count * element_size` in
mathematical (non-wrapping) arithmetic. Before multiplication, the count must
be no greater than `SIZE_MAX / element_size` for a nonzero element size.

## Root cause:
The example multiplies an untrusted, very large element count by the element
size without checking whether the product is representable in `size_t`. The
unsigned product wraps to 8, so `malloc` succeeds with far less storage than
the requested element count requires.

## Correction:
For a generic element allocation, reject the request before multiplication
when `element_size != 0 && element_count > SIZE_MAX / element_size`; only then
calculate the byte count. The production ring stores `uint8_t` elements, whose
size is exactly 1, so `capacity * sizeof(uint8_t)` cannot wrap. This standalone
generic allocation example does not reveal a production ring-buffer defect;
no production change was needed.

## Regression test:
The production API has no multi-byte element-count allocation path to exercise
with this reproducer: it allocates one byte per capacity slot. Existing Unity
test `test_create_and_destroy` covers normal ring allocation and capacity
state, but cannot trigger a generic `count * element_size` overflow. The
overflow case therefore remains a dedicated standalone lab example rather
than a misleading CTest crash or a test of arithmetic unrelated to production.

## Debugger evidence:
The reproducer was inspected with GDB 15.1 before the write:
```gdb
break bug-lab/06_allocation_overflow.c:14
run
print element_count
print allocation_size
bt
```

GDB showed `element_count = 9223372036854775812` and `allocation_size = 8`.
The relevant stack was:
```text
#0 main () at bug-lab/06_allocation_overflow.c:14
```