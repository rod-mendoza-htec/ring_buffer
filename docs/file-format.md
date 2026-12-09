# Event file format, version 1

All integer fields are unsigned and little-endian. The file contains:

| Field | Size |
| --- | ---: |
| Magic (`REBVF001`, ASCII) | 8 bytes |
| Format version (`1`) | 2 bytes |
| Overflow policy (`0` reject-new, `1` drop-oldest) | 2 bytes |
| Buffer capacity | 8 bytes |
| Event count | 8 bytes |
| Events in logical FIFO order | Variable |
| FNV-1a checksum of all preceding bytes | 4 bytes |

Each event uses the Day 6 encoding: an 8-byte timestamp, 2-byte type,
1-byte severity, 4-byte payload size, then the payload bytes.

The loader accepts capacities up to 64 MiB. Since serialized event bytes
cannot exceed the buffer capacity, the maximum accepted file size is 64 MiB
plus the 28-byte metadata header and 4-byte checksum.

## Design notes

1. Saving logical FIFO order preserves the event sequence independently of
   the ring's physical head, tail, and wraparound layout.
2. Arithmetic must be checked before allocation so malicious lengths cannot
   overflow into a smaller allocation followed by an out-of-bounds access.
3. Loading into temporary state keeps the existing destination unchanged if
   any later read or validation fails.
4. FNV-1a detects many accidental changes to the file, but it is not
   cryptographic: collisions are possible and an attacker can modify the file
   and recompute the checksum.
5. A future version can define a new version number and parsing rules while
   retaining the version-1 reader; loaders can dispatch by the version field
   and continue accepting older files.