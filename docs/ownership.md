# Ownership and resource lifetimes

This document lists the owning resources in the C libraries, C++ wrapper,
persistence layer, CLI, and tests.

## C ring and event buffer

- **`RingBuffer.data`** is allocated by `ring_buffer_create`. The owning
  `RingBuffer` keeps it until `ring_buffer_destroy` frees it. An
  `EventBuffer` owns its embedded `RingBuffer`.
- **Temporary encoded event storage** allocated in C event operations is
  local to that operation and is freed before the operation returns,
  including its handled error paths.
- **`EventBuffer` storage** remains owned by the `EventBuffer` from successful
  creation until `event_buffer_destroy`. Callers of the C API must initialize,
  destroy, and not shallow-copy owning instances.

## C++ wrapper and event values

- **`ring::EventBuffer`** uniquely owns its embedded C `::EventBuffer`.
  Construction acquires the C allocation; the destructor releases it. Copy
  construction and copy assignment are disabled. Move construction and move
  assignment transfer ownership, and the source becomes zero-initialized.
  Move assignment destroys the destination's previous allocation first.
- **`ring::Event::payload`** is an owning `std::vector<std::uint8_t>`. It
  remains alive with its `Event` and has no alias to the ring's internal
  storage.
- **Temporary event and path objects** (`std::string`, `std::vector`, and
  `std::filesystem::path`) own their contents for their C++ scope. When a
  path is passed to the C persistence API, a temporary string provides a
  null-terminated path only for the duration of that call.
- **`ring::Error`** owns its runtime-error message and stores the C
  `RingResult` value; it does not own the buffer.

## Persistence resources

- **The `FILE*` opened by the C persistence layer** is owned by the
  persistence operation and is closed on success and handled failure paths.
- **The temporary `EventBuffer` used while loading** owns its allocation
  until validation completes. On success, that state is transferred into the
  destination; on failure, it is destroyed and the destination remains
  unchanged.
- **Saving** borrows the source buffer for the call and writes a serialized
  copy to the named file. Saving does not transfer or extend ownership of
  the source buffer.

## CLI resources

- The local `ring::EventBuffer`, parsed input line, and parsed payload belong
  to the active command and are released automatically when the command
  scope exits, including error returns and exception handling.
- Standard input, standard output, standard error, and the strings in
  `argv` are process-owned or borrowed interfaces; the CLI does not close or
  free them.
- The persisted output file outlives the command and is owned by the
  filesystem/user, not by the in-memory buffer.

## Test resources

- GoogleTest and Unity test fixtures own their local buffers for each test
  scope. Buffer destructors or C teardown functions release their
  allocations.
- The randomized test removes its temporary persistence file when its
  temporary-file helper leaves scope.
- The CLI integration test removes its fixed-name input, output, and capture
  files in fixture teardown.

No ring-internal pointer is returned to the C++ caller. Returned events and
payloads are values with their own lifetimes.