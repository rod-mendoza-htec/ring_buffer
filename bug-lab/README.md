# Ring Buffer Memory-Bug Lab

Intentional memory failures live only in the standalone `bug-lab` programs.
They are not CMake targets and are not run by CTest. The regular regression
tests use Unity and run as the `regression_test` CTest target.

## Tool versions used

- Clang 18.1.3 (primary ASan/UBSan compiler)
- GCC 13.3.0 (CMake compiler for the regular builds)
- GDB 15.1
- Valgrind Memcheck 3.22.0
- CMake 3.28.3
- Unity 2.6.1

Check installed versions with:
```sh
clang --version
gcc --version
gdb --version
valgrind --version
cmake --version
```

## Sanitizer test build

The project option applies `-fsanitize=address,undefined` and
`-fno-omit-frame-pointer` during compilation and
`-fsanitize=address,undefined` during linking. The Debug configuration supplies
`-g`.

```sh
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug \
  -DRING_ENABLE_SANITIZERS=ON
cmake --build build-sanitize
ctest --test-dir build-sanitize --output-on-failure
```

On Linux, LeakSanitizer is normally enabled through AddressSanitizer. To
request it explicitly for a standalone reproducer:
```sh
ASAN_OPTIONS=detect_leaks=1 /tmp/01_heap_overflow
```

## Standalone reproducer commands

These compile commands use Clang, debug symbols, frame pointers, and ASan/UBSan.
An expected sanitizer finding makes the corresponding reproducer exit
nonzero.

```sh
clang -std=c17 -g -O0 -fno-omit-frame-pointer \
  -fsanitize=address,undefined \
  bug-lab/01_heap_overflow.c -o /tmp/01_heap_overflow

clang -std=c17 -g -O0 -fno-omit-frame-pointer \
  -fsanitize=address,undefined -Iinclude \
  bug-lab/02_use_after_free.c src/ring_buffer.c \
  -o /tmp/02_use_after_free

clang -std=c17 -g -O0 -fno-omit-frame-pointer \
  -fsanitize=address,undefined -Iinclude \
  bug-lab/03_double_free.c src/ring_buffer.c \
  -o /tmp/03_double_free

clang -std=c17 -g -O0 -fno-omit-frame-pointer \
  -fsanitize=address,undefined -Iinclude \
  bug-lab/04_uninitialized_read.c src/ring_buffer.c \
  -o /tmp/04_uninitialized_read_asan

clang -std=c17 -g -O0 -fno-omit-frame-pointer \
  -fsanitize=address,undefined -Iinclude \
  bug-lab/05_wraparound_underflow.c src/ring_buffer.c \
  -o /tmp/05_wraparound_underflow

clang -std=c17 -g -O0 -fno-omit-frame-pointer \
  -fsanitize=address,undefined \
  bug-lab/06_allocation_overflow.c -o /tmp/06_allocation_overflow
```

Run each ASan/UBSan executable separately:
```sh
ASAN_OPTIONS=detect_leaks=1 /tmp/01_heap_overflow
ASAN_OPTIONS=detect_leaks=1 /tmp/02_use_after_free
ASAN_OPTIONS=detect_leaks=1 /tmp/03_double_free
ASAN_OPTIONS=detect_leaks=1 /tmp/04_uninitialized_read_asan
ASAN_OPTIONS=detect_leaks=1 /tmp/05_wraparound_underflow
ASAN_OPTIONS=detect_leaks=1 /tmp/06_allocation_overflow
```

The fourth program is expected to exit without an ASan/UBSan finding:
AddressSanitizer does not track whether a normal heap byte was initialized.
Build a separate, non-sanitized debug executable and use Memcheck for that
case:
```sh
clang -std=c17 -g -O0 -fno-omit-frame-pointer -Iinclude \
  bug-lab/04_uninitialized_read.c src/ring_buffer.c \
  -o /tmp/04_uninitialized_read_memcheck
valgrind --track-origins=yes --error-exitcode=99 \
  /tmp/04_uninitialized_read_memcheck
```

Use GDB on the corresponding standalone executable to stop at the locations
and inspect the values described in each report, for example:
```sh
gdb --args /tmp/05_wraparound_underflow
```

The exact breakpoints, inspected values, and relevant stack frames are recorded
in reports `01`–`06`. Do not run Valgrind on any ASan-instrumented executable.

## Regular non-sanitized Valgrind suite

This is a separate Debug build without sanitizer instrumentation. Run Valgrind
on each regular test executable; do not use the intentionally failing
reproducers here.

```sh
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug \
  -DRING_ENABLE_SANITIZERS=OFF
cmake --build build-debug
ctest --test-dir build-debug --output-on-failure
for test in int_ring_test int_ring_error_test ring_buffer_test regression_test; do
  valgrind --quiet --leak-check=full --error-exitcode=1 "build-debug/$test"
done
```

The regular CTest suite and each Valgrind invocation completed without errors
in the recorded environment.

## Investigation questions

1. **Which bugs were detected at the invalid access and which were detected
   later?** 
- ASan reports the invalid heap write (01), stale read (02), and second free (03) at those operations. Memcheck tracks the uninitialized byte in (04) and reports when its value is used by `printf`. In (05), unsigned subtraction wraps without a sanitizer error; ASan reports the invalid transfer length at `memcpy`. In (06), the unsigned product itself is defined modulo arithmetic; ASan reports the later out-of-bounds write, not the multiplication.

2. **Why can undefined behavior appear to work without sanitizers?** 
- C does not prescribe what happens after undefined behavior. A bad access may land in mapped memory, appear to preserve the expected value, or corrupt state that is only used later. Compiler optimizations can also rely on the assumption that undefined behavior does not occur, so symptoms vary by build and run.

3. **What information in an AddressSanitizer report identifies the allocation
   and invalid access sites?** 
- The top access stack frames identify the operation and its caller. The report's allocation (or free) stack identifies where the affected object was allocated (or released). The reported address and region bounds show whether the access was inside, before, or after that region.

4. **Why is setting a pointer to null helpful but insufficient to prevent all
   use-after-free bugs?** 
- It prevents accidental reuse through that particular pointer and supports validation of the owning ring. It cannot change other aliases copied before the free; those still point to the freed address.

5. **What kinds of memory bugs can runtime sanitizers miss?** 
- They can miss paths that tests never execute, uninitialized-value use under ASan/UBSan, unsigned arithmetic wrap that later causes a bad size, and invalid accesses that do not cross a boundary tracked by the sanitizer (for example some intra-object overflows). Custom allocators or unsupported instrumentation can also reduce detection. Sanitizers do not prove general program logic or concurrency correctness.