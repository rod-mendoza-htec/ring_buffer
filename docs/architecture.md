# Architecture

The recorder is divided into layers. Each layer adds a specific invariant
without replacing the storage mechanism underneath it.

## Raw byte ring — `ring_buffer.c`

`RingBuffer` owns a fixed-size byte allocation and tracks a head, tail, used
byte count, and capacity. It enforces valid indices, `used <= capacity`,
FIFO byte reads, and writes that fit entirely in the free space. It has no
knowledge of events, severities, payloads, or persistence.

`int_ring.c` is the earlier integer-ring exercise and remains a separate
library and test target.

## Event layer — `event_buffer.c`

The event layer encodes each event into a 15-byte header followed by its
payload. It validates severity and payload arguments, preserves complete
event boundaries, tracks event-level statistics, and implements reject-new
and drop-oldest overflow policies. The raw ring continues to provide all
storage and byte-level wrap-around behavior.

## Persistence — `event_file.c`

The persistence layer serializes the buffer's capacity, policy, event count,
events in logical FIFO order, and a checksum. Loading validates the complete
file into temporary state before replacing the destination. The on-disk
layout is described in [file-format.md](file-format.md).

## C++ wrapper — `event_buffer.cpp`

The wrapper exposes `ring::Event` and `ring::EventBuffer`, while delegating
storage and event operations to the C libraries. It owns one C
`::EventBuffer`, disables copying, transfers ownership on moves, and
translates C errors into `ring::Error`. Payloads are returned as owned byte
vectors rather than pointers into ring storage.

## Command-line application — `eventrec.cpp`

The CLI parses human-readable UTF-8 input, validates command arguments and
event fields, and uses the C++ wrapper for recording, loading, dumping,
statistics, and verification. It does not implement ring-buffer logic.
Malformed input is reported on standard error with its input line number.

## Tests and reference model

Unity tests exercise the C libraries. GoogleTest covers the C++ wrapper, the
randomized model, and CLI integration. The randomized test uses
`std::deque<ring::Event>` only as a test oracle; production storage remains
the raw byte ring.

The raw ring owns byte-level invariants; event encoding, event boundaries,
severity validity, counts, and overflow policy belong to the event layer.
Persistence validates serialized invariants, and the CLI validates its text
input and presentation constraints.

## Wrap-around evidence and limits

The randomized reference-model test is the strongest broad evidence for
wrap-around because long mixed sequences repeatedly push and remove events
under different capacities and policies while checking the buffer's
observable state against an independent FIFO model. Dedicated C regression
tests provide focused cases as well.

No finite test proves correctness for every possible byte capacity, payload,
operation sequence, or compiler. The reference model can also miss a defect
if its own assumptions are wrong or if the same mistaken expectation is
encoded in both the test and implementation.

## Sanitizers and concurrency

ASan, UBSan, and LSan checks inform validation of allocation sizes, object
lifetime, cleanup paths, and persistence loading. They complement, but do
not replace, functional tests or a correct ownership model.

The current ring is not safe for concurrent producers or consumers. A
mutex-based design could serialize operations and counter updates; it would
also need a defined policy for producers dropping events while consumers
remove them. A lock-free design would require atomic indices, a proven
memory-ordering protocol, overflow semantics suitable for concurrent access,
and dedicated concurrency tests. Persistence would need a consistent
snapshot strategy.