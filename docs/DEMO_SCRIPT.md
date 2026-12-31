# Demo script — about 3 minutes

1. Explain region allocation and the use case: many short-lived objects
   with a shared lifetime. Show include/arenix.hpp.
2. Run arenix --demo. Explain alignment padding, address modulo 64, stats,
   reset and release.
3. Run arena_tests. Explain the randomized non-overlap and alignment tests.
4. Run arenix --bench 200000. Compare allocation + checksum + reclamation
   times. Differentiate cold, reuse and release. Report the actual numbers.
5. Explain the sequential versus shuffled traversal experiment. It measures
   elapsed time, not cache misses; hardware characteristics affect results.
6. Discuss limitations: region lifetime, thread confinement, manual raw
   object lifetime, no destructors for nontrivial objects, no general heap
   replacement. Acknowledge AI assistance and personal modifications.
