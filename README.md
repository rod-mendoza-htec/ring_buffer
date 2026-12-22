# Day 10 — Hardened Event Recorder

Integrate the library into a usable command-line event recorder and validate it with a randomized reference model. The capstone must demonstrate that the same library works across normal use, wrap-around, overflow, persistence, invalid input, and long operation sequences.

## Build and run tests

Unity v2.6.1 is used for the C tests and GoogleTest v1.14.0 is used for the
C++ tests. CMake fetches these pinned releases with FetchContent. All tests
are registered with CTest.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

The build uses C17 and C++17 with `-Wall -Wextra -Wpedantic`, plus
`-Wconversion` and `-Wshadow` on project targets.

## Sanitizers and diagnostics

Use Clang to run AddressSanitizer, UndefinedBehaviorSanitizer, and
LeakSanitizer (where supported):

```bash
CC=clang CXX=clang++ cmake -S . -B build-sanitize \
  -DCMAKE_BUILD_TYPE=Debug -DRING_ENABLE_SANITIZERS=ON
cmake --build build-sanitize
ctest --test-dir build-sanitize --output-on-failure
```

GCC can be used instead by setting `CC=gcc CXX=g++`. The sanitizer option
enables ASan, UBSan, and LSan at compile and link time.

Valgrind Memcheck is an optional, separate check. Do not combine it with an
ASan build:

```bash
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug \
  -DRING_ENABLE_SANITIZERS=OFF
cmake --build build-debug
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes \
  ./build-debug/event_buffer_cpp_test
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes \
  ./build-debug/event_file_test
```

GDB or LLDB can be used to investigate a failing executable, for example:
`gdb --args ./build-debug/randomized_test`.

## Command-line recorder

```text
eventrec record --capacity <bytes> --policy <reject|drop> --output <file>
eventrec dump <file>
eventrec stats <file>
eventrec verify <file>
eventrec help
eventrec --help
```

`record` reads newline-delimited UTF-8 events from standard input:

```text
<timestamp> <severity> <type> <message>
```

Timestamp is an unsigned 64-bit decimal integer. Severity is `debug`, `info`,
`warning`, or `error`. Type is an unsigned 16-bit decimal integer. The message
may contain spaces; the event library itself remains binary-safe.

For example:

```bash
printf '%s\n' \
  '100 info 7 compiler initialized' \
  '125 warning 12 suspicious pointer access' \
  '140 error 19 invalid memory read' \
  | ./build/eventrec record --capacity 4096 --policy reject \
      --output /tmp/eventrec-review.bin

./build/eventrec verify /tmp/eventrec-review.bin
./build/eventrec dump /tmp/eventrec-review.bin
./build/eventrec stats /tmp/eventrec-review.bin
```

`dump` prints events in FIFO order. `stats` reports capacity, event count,
used bytes, free bytes, and policy. `verify` loads and fully validates the
persisted file. With `reject`, a full buffer reports an error for the input
line that could not be stored. With `drop`, the oldest events are removed as
needed and the number dropped is reported to standard error.

## Tests

CTest runs the Unity C unit tests, GoogleTest C++ wrapper tests, the
deterministic randomized reference-model test, and CLI integration tests.
The randomized test prints its fixed seed and runs 120,000 operations over
multiple capacities and both overflow policies. Its operations include
push, peek, pop, save, and reload, with binary payloads.

The CLI tests exercise recording and dumping, statistics, verification,
overflow policies, empty input, malformed fields, invalid arguments,
corrupted files, and help output.

## Day 10 questions

1. **Which invariants are enforced by the raw byte ring, and which belong to the event layer?**
- Storage, capacity and FIFO invariants are enforced by the ring. Fields, record and overflow policies belong to the event layer.

2. **Where does ownership transfer in the C API, C++ wrapper, persistence layer, and CLI?**
- The C API owns the allocations. The wrapper transfers the ownership on moves. Persistence saves a copy or loads a new buffer. The CLI owns local objects.
   

3. **Why is a simple reference model useful even when it is slower than the real data structure?**

- A simple model makes easy to compare expected behavior and can expose bugs.

4. **Which test gives the strongest evidence that wrap-around is correct, and what can it still fail to prove?**

- The randomized and focused wrap-around test. 
- This test cannot cover every possible sequence.

5. **How did sanitizers influence the design or implementation?**

- Sanitizers detect many errors, undefined behavios and leaks, but cannot prove if the program is bug-free.

6. **If this recorder were used inside a compiler or analyzer, what kinds of events could it store?**

- It could record diagnostics, compilation phases, optimization decision and resource measurements.

7. **What changes would be necessary to make the buffer safe for concurrent producers and consumers?**
- Add synchronization, define current overflow behavior and write concurrency tests.