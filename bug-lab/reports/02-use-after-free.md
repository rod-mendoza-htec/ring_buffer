# 02 — Use after free

## Bug class:
Heap use after free: reading through a saved backing pointer after destroying
the ring that owned the allocation.

## Trigger:
The isolated reproducer `bug-lab/02_use_after_free.c` creates an 8-byte ring,
saves `ring.data`, writes an initialized byte through that pointer, destroys
the ring, and then reads through the saved pointer. Destruction frees the
allocation and sets `ring.data` to `NULL`, but it cannot change the separate
pointer value already copied into `saved_backing`.

Build and run the intentional reproducer with:
```sh
clang -std=c17 -g -O0 -fno-omit-frame-pointer \
  -fsanitize=address,undefined -Iinclude \
  bug-lab/02_use_after_free.c src/ring_buffer.c \
  -o /tmp/02_use_after_free
ASAN_OPTIONS=detect_leaks=1 /tmp/02_use_after_free
```

This executable is intentionally expected to fail and is not registered with
CTest.

## Prediction:
Before running it, I expected AddressSanitizer to report a one-byte
heap-use-after-free read at the final access through `saved_backing`. The
allocation should be attributed to `ring_buffer_create`, and the free to
`ring_buffer_destroy`.

## Observed symptom:
AddressSanitizer reported `heap-use-after-free` for a one-byte read at
`bug-lab/02_use_after_free.c:16`. It identified the block as an 8-byte
allocation, showed that it had been freed by `ring_buffer_destroy`, and traced
the original allocation to `ring_buffer_create`. The reproducer exited with
status 1 after ASan aborted it.

## Relevant sanitizer output:
```text
ERROR: AddressSanitizer: heap-use-after-free on address 0x502000000010
READ of size 1
#0 main .../bug-lab/02_use_after_free.c:16
0x502000000010 is located 0 bytes inside of 8-byte region
[0x502000000010,0x502000000018)
freed by thread T0 here:
#0 free
#1 ring_buffer_destroy .../src/ring_buffer.c:34
#2 main .../bug-lab/02_use_after_free.c:14
previously allocated by thread T0 here:
#0 malloc
#1 ring_buffer_create .../src/ring_buffer.c:22
#2 main .../bug-lab/02_use_after_free.c:7
SUMMARY: AddressSanitizer: heap-use-after-free
```

The access stack identifies where the stale pointer was used. The free and
allocation stacks show the lifetime interval that the invalid read violated.

## Allocation or initialization site:
`ring_buffer_create` in `src/ring_buffer.c:22` allocates the backing storage.
The reproducer stores `0x5A` at `saved_backing[0]` before destruction so the
trigger is specifically a stale read, not an uninitialized read.

## Invalid operation site:
`bug-lab/02_use_after_free.c:16` reads `saved_backing[0]` after
`ring_buffer_destroy` has freed the backing allocation at `src/ring_buffer.c:34`.

## Violated invariant:
The backing allocation may only be accessed while it is alive and owned by a
valid ring. After `ring_buffer_destroy` returns, no pointer to that allocation
may be dereferenced.

## Root cause:
The reproducer retained an alias to memory whose lifetime is controlled by the
ring, then dereferenced that alias after destruction. Setting `ring.data` to
`NULL` only clears the pointer stored in the `RingBuffer`; it does not update
other copies of the pointer.

## Correction:
No production change was needed for this reproducer. `ring_buffer_destroy`
frees the backing allocation, clears `ring.data`, and resets the ring state;
the public ring API then rejects later operations through that destroyed
`RingBuffer`. The caller must not retain or use a saved backing pointer after
destroying its owner. Since `RingBuffer.data` is publicly accessible, the
library cannot invalidate arbitrary aliases; making the representation opaque
would be a broader API change.

## Regression test:
Added Unity test `test_destroy_rejects_later_ring_api_operations` to
`tests/regression_test.c`. It verifies that the backing pointer in the ring
object is cleared, capacity is reset, and push/pop operations through that
destroyed ring return `RING_ERROR_NULL`. It deliberately does not dereference a
stale alias; that would itself be undefined behavior and is what the isolated
reproducer demonstrates.

Verified with:
```sh
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug \
  -DRING_ENABLE_SANITIZERS=ON
cmake --build build-sanitize
ctest --test-dir build-sanitize --output-on-failure
```

All four CTest tests passed with ASan/UBSan enabled. The intentionally
crashing reproducer is not part of the CTest suite.

## Debugger evidence:
The reproducer was compiled with Clang 18.1.3 and inspected with GDB 15.1:
```sh
gdb --args /tmp/02_use_after_free
```

At the GDB prompt, I stopped before the stale read and ran:
```gdb
break bug-lab/02_use_after_free.c:16
run
print saved_backing
print ring.data
bt
```

Observed values and relevant stack:
```text
Breakpoint at bug-lab/02_use_after_free.c:16
main () at bug-lab/02_use_after_free.c:16
$1 = (uint8_t *) 0x502000000010
$2 = (uint8_t *) 0x0
#0 main () at bug-lab/02_use_after_free.c:16
```

The saved pointer still has the address of the freed allocation, while the
ring's own pointer has been cleared. This demonstrates why nulling the owning
pointer helps prevent accidental reuse through the ring, but cannot protect
against an alias retained by a caller.