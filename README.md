# Day 5 — Memory-Bug Laboratory
Extend the byte ring with operations that transfer multiple bytes at
once.

## Compilation
```bash
cmake -S . -B build-sanitize -DCMAKE_BUILD_TYPE=Debug -DRING_ENABLE_SANITIZERS=ON
cmake --build build-sanitize
```

## Tests
```bash
ctest --test-dir build-sanitize --output-on-failure
```

## Index
- `head`: index of the oldest element in the buffer. This is the element removed when a pop occurs.
- `tail`: index where a new element (push) will be stored.

## Invariants

- `used <= ring->capacity`; there won't be more elements stored than its capacity.
- `head < ring->capacity`: read index always points to a valid position
- `tail < ring->capacity`: write index always points to a valid position

## Questions

Answers in bug-lab/README.md.