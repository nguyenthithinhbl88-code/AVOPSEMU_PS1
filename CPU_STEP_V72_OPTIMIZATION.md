# V72 - Cpu::step_impl static micro-optimizations (src/core.cpp only)

NOT measured, NOT executed: the project was not built or run (owner's instruction). Only `g++ -std=c++17 -fsyntax-only -Wall -Wextra`
was used (default and -DAVOPSEMU_ENABLE_CPU_PROFILE): no errors, no warnings. Please run the existing tests/benchmarks before trusting it.

1. BIOS A0/B0/C0 vector bookkeeping moved to a cold, non-inline `note_bios_vector()`. This removes the std::ostringstream/throw path from
   the hot function (smaller frame, fewer unwind/cleanup edges). Same statements, same order, same message.
2. BIOS putchar observation no longer does two extra address compares + an r[9] load on every instruction: it reuses the `bios_vector`
   test already computed from physical(ip) (ip & 0x1fffffff == vector; r[9] is unchanged between the two points).
3. memory_load / memory_store use 64-bit opcode masks instead of several range compares (op is 6 bits, so op < 64).
4. AVOPSEMU_UNLIKELY branch hints on rare paths: debugger tools, IRQ, address error on fetch, DCIC match, BIOS vector, kernel-mode violation.

Behaviour is intended to be bit-identical to V71. Original file saved as core.cpp.orig is not shipped; diff against V71 is small and local.

Ideas not done (need build + measurement): decoded-instruction / basic-block cache, computed-goto dispatch for the inner switch,
removing the `if(reg)` in put() (needs proof that nothing reads r[0] before the final r[0]=0 and no throw lands in between).
