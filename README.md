# Arenix — Cache-Aware Region Allocator

A C++17 educational region allocator built from scratch. Arenix reserves aligned
memory blocks, advances a bump pointer for each allocation, and reclaims
a whole region at once. It includes tests, allocation statistics, and a cache-locality
benchmark. It is not the system malloc implementation.

## Features

- Alignment-aware bump allocation (power-of-two alignments from 1 to 4096 bytes).
- 64-byte aligned backing blocks by default, with higher alignment for large requests.
- Automatic fixed-size block growth and dedicated capacity for oversized requests.
- Stable addresses until reset/release; growing the block list does not relocate payloads.
- Safe capacity checks and RAII backing-block ownership.
- Type-safe placement construction for trivially destructible objects.
- Fast reuse via reset; memory returned to the underlying allocator by release.
- Statistics for block count, reserved/requested bytes, alignment padding, unused
  bytes, allocations and lifetime peak requested bytes.
- 10 correctness tests, including randomized non-overlap stress.
- Reproducible allocation and locality benchmarks.

## Quick start (Windows / GCC)

Open the extracted Arenix folder in VS Code, then run:

```powershell
g++ --version
mkdir build
g++ -std=c++17 -O3 -Wall -Wextra -Wpedantic -Iinclude src/main.cpp -o build/arenix.exe
.\build\arenix.exe --all 200000
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude tests/arena_tests.cpp -o build/arena_tests.exe
.\build\arena_tests.exe
```

The build directory may already exist; if so, skip mkdir.
No third-party dependencies are required. A C++17 compiler is required.

Linux / macOS (GCC or compatible compiler):

```bash
mkdir -p build
g++ -std=c++17 -O3 -Iinclude src/main.cpp -o build/arenix
./build/arenix --all 200000
g++ -std=c++17 -O2 -Iinclude tests/arena_tests.cpp -o build/arena_tests
./build/arena_tests
```

CMake alternative:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

CMake configuration and CI are provided, but CMake was not installed on the
development laptop; compilation and tests were verified directly with GCC.

## Usage

```cpp
#include "arenix.hpp"
#include <cstdint>
struct alignas(64) Record { std::uint64_t id; };
arenix::Arena region(64 * 1024);
auto* x = region.make<Record>(Record{42});
auto* y = region.make<Record>(Record{43});
// x and y may be used until reset/release/destruction.
region.reset();   // invalidates both; retains allocated backing blocks
region.release(); // releases backing storage
```

## Architecture

```mermaid
flowchart TD
 Request["allocate(bytes, alignment)"] --> Validate["Validate size and alignment"]
 Validate --> Fit{"Fits active block after padding?"}
 Fit -->|Yes| Bump["Align cursor, bump by requested size"]
 Fit -->|No| Next["Try later retained block or allocate new block"]
 Next --> Bump
 Bump --> Stats["Update statistics"]
 Stats --> Return["Return aligned address"]
 Reset["reset()"] --> Rewind["Rewind all block cursors"]
 Release["release()"] --> Free["Destroy owned backing blocks"]
```

### Memory layout

A 256-byte block with base address aligned to 64 bytes:

```text
Offset 0      4                       64       128          256
       | int  | alignment padding    | record | free space |
       | 4 B  | 60 B                 | 64 B   | 128 B      |
```

For a power-of-two alignment A, an aligned address can be expressed as
(p + A - 1) & ~(A - 1), assuming no overflow. Arenix uses std::align to locate
aligned addresses within the remaining block capacity.

See [architecture and learning guide](docs/DESIGN.md).

## Benchmarks

Run the program with `--bench 200000`. The allocation benchmark constructs
200,000 64-byte-aligned records, reads a checksum, then releases or resets
memory. A pointer list is allocated outside the timed sections.

| Method | Median observed time |
|---|---:|
| Heap new/delete | 22.064 ms |
| Arena cold + reset | 5.811 ms |
| Arena reused + reset | 3.236 ms |
| Arena build + release | 6.163 ms |

The separate locality benchmark reads the same 12.8 MB of records in sequential
and shuffled index order; medians were 0.436 ms and 0.573 ms. See
[actual recorded output](docs/benchmark-results.txt).

These are one Windows/GCC 16.1 run, not guaranteed speedups. Cold/reset and
reuse/reset retain blocks, while build/release returns blocks to the underlying
allocator within the timed interval. The heap baseline deletes each record.
Arena's region lifetime is not equivalent to arbitrary per-object lifetime.
The locality benchmark measures elapsed time, not hardware cache miss counters.
A 64-byte cache line is an assumed common architecture size, not a measured
property of the test machine.

## Limitations

- A single arena is not thread-safe. Use separate instances per thread.
- No arbitrary individual free; reset, release and destruction invalidate all pointers.
- Only trivially destructible objects are supported by make; raw storage users must
  manage object lifetime explicitly.
- A constructor exception may consume region space until reset.
- Allocation initializes no raw bytes; make constructs the object.
- Reserved statistics count backing blocks only, not allocator metadata or RSS.
- Unused bytes include abandoned tails of earlier blocks; not all are reachable
  until reset. This is a trade-off of a simple forward-only region allocator.
- No OS page mapping, NUMA tuning, guard pages, hardware counter instrumentation
  or replacement of the general-purpose heap allocator.
- C++ compiler warning checks and unit tests are provided, but sanitizer and actual
  hardware cache-counter validation are not included in the measured evidence.

## Files

- include/arenix.hpp — allocation implementation and statistics
- src/main.cpp — usage and benchmark CLI
- tests/arena_tests.cpp — correctness checks
- docs/DESIGN.md — explanatory study guide
- docs/benchmark-results.txt — recorded benchmark
- docs/DEMO_SCRIPT.md — demonstration plan
- CMakeLists.txt — portable build configuration
- .github/workflows/tests.yml — CI configuration

## Attribution and eligibility

Independent educational implementation made with AI assistance. Not an official
ACM IIT Roorkee implementation. The poster permits only one submission per
student; if VectorForge is your chosen submission, use Arenix only for study.
Verify the official problem statement and AI-assistance policy before submitting.
No license chosen; choose one deliberately if publishing the code.
