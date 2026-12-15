# Day 9 — C++ RAII Wrapper and Ownership

Provide a C++17 interface over the existing C17 event-buffer library. The C
implementation remains the source of truth for storage and event operations;
the wrapper does not reimplement ring-buffer logic.

## C++ interface

The public types are in namespace `ring`:

- `Severity` and `Event` represent event metadata and payload.
- `Error` derives from `std::runtime_error` and retains the originating
  `RingResult`, available through `result()`.
- `EventBuffer` owns and manages a C `::EventBuffer`.

The C declarations are included with C linkage. C++ operations translate
non-success C results into `ring::Error`. `pop()` and `peek()` return
`std::nullopt` when the buffer is empty; otherwise, they return an event
including its payload.

## Ownership and moves

`EventBuffer` is non-copyable so two C++ objects cannot accidentally own the
same C allocation. Move construction and move assignment transfer that
ownership. Move assignment first releases the destination's existing storage;
self-move assignment leaves the object unchanged.

After a move, the source is zero-initialized. It is safe to destroy or assign a
new buffer to it. Its observers report an empty, zero-capacity state; operations
that require live storage report an error.

The wrapper exposes event values and payload vectors, not pointers to the
buffer's internal backing storage. Persistence is provided through the
existing C save/load functions.

## Build with sanitizers

Configure with Clang to enable AddressSanitizer, UndefinedBehaviorSanitizer,
and LeakSanitizer where supported:

```bash
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug -DRING_ENABLE_SANITIZERS=ON
cmake --build build-sanitize
ctest --test-dir build-sanitize --output-on-failure
```

## Tests

CTest runs both the existing C tests, which use Unity, and the C++ wrapper
tests, which use GoogleTest v1.14.0. The C++ tests cover construction,
non-copyability, move operations, moved-from destruction, empty and binary
payloads, error translation, persistence, and nested lifetimes under
sanitizers.

## Questions

1. **Which C++ language feature guarantees cleanup during an early return or exception?**
- RAII; resources are bound to the lifetime of objects. The destructor executes automatically when an object leaves its scope, including during exception handling.
2. **Why is copying deleted while moving is supported?**
- Ownership must be transferred to a single object. A shallow copy can create multiple owners of the same memory.
3. **What state does the moved-from object have?**
- It is in an empty state, so it can be safely destroyed or assigned a new value. Its capacity, size, and event count are reset to zero.
4. **Why does move assignment need to release the destination's old resource first?**
- It frees the destination's existing memory before replacing its resource, avoiding a memory leak.
5. **When is a C error-code API preferable to a C++ exception-based wrapper?**
- When interoperating with C code or maintaining a stable C interface. A C++ wrapper can provide exceptions to C++ consumers.
