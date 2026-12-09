# CPU step optimization (V66 + V67)

## V66 (reported ~28-29 FPS -> 34-35 FPS in GTA 2 by the project owner)
1. `Cpu::step()` dispatches to `step_impl<false>` / `step_impl<true>`; profiler code is compiled out of the normal path.
2. `exception` / `request_debug_break` lambdas call cold, non-inline members `Cpu::raise_exception` / `Cpu::raise_debug_break`
   (no closure objects are built on every instruction).
3. When `extra_cycles==0`, `step` calls `bus.tick_impl<false>(nullptr)` directly (same as the `count==1` path of `tick_timers_batch`).
4. `Gpu::tick_video` fast path is inline in `gpu.hpp`; the scanline-event part is `Gpu::tick_video_event`.

## V67 (this update, only `src/core.cpp`)
5. Software-fastmem style helpers `cpu_read8/16/32` and `cpu_write8/16/32`: CPU loads/stores to RAM and scratchpad are done
   directly in `step`; every other region falls back to the unchanged `Bus::read*/write*` (including the watched-byte hook).
6. `Bus::read32` tests the RAM fast path before the SIO ports (the regions never overlap).
7. Inlining hints are now portable macros (`AVOPSEMU_COLD_NOINLINE`, `AVOPSEMU_INLINE_LAMBDA`): GCC/Clang attributes,
   `__declspec(noinline)` on MSVC, so the file no longer relies on GNU-only syntax.

## Measurements (GCC 13, -O3 -DNDEBUG, 1-core sandbox, 20M steps, synthetic loops)
- V65 -> V66: ~0.41-0.45 s -> ~0.34-0.36 s on the ALU/load/store/branch loop.
- V66 -> V67: ~2% faster on the ALU loop, ~3-4% faster on a load/store-heavy loop (5 alternating rounds, consistent).
- Tried and rejected: forcing `step_impl` inline into `step()` (about 5% slower on the ALU loop).

## Verification
All tests that build on Linux give output identical to V65. Differential programs (random loads/stores over RAM, mirrors,
scratchpad, MMIO, BIOS and unaligned addresses; 12 seeds x 400k steps) give identical state hashes on V65, V66 and V67.
Debug paths (profiler, diagnostic log, instruction trace, break on exception/reserved instruction, PC breakpoint) differ only
in host-nanosecond CPU_PROFILE timing fields.

## Not done
Remaining cost is mostly per-instruction device ticking (~35%). Batching ticks across instructions needs a `run(n)` API used by
`winmain.cpp`/`runner.cpp` and could not be built or verified in the Linux sandbox.
