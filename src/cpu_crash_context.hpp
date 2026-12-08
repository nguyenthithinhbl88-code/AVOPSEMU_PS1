#pragma once
#include <cstdint>
#if defined(__MINGW32__) && !defined(__clang__) && __GNUC__ < 16
#include <atomic>
extern "C" __declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
#endif

namespace ps1 {
struct CpuCrashContext {
	uint32_t pc = 0;
	uint32_t opcode = 0;
	bool valid = false;
};

#if defined(__MINGW32__) && !defined(__clang__) && __GNUC__ < 16
// MinGW GCC before 16 emulates thread_local with a __emutls_get_address() call, far too
// costly once per instruction. Keep one global snapshot tagged with the writing thread.
// With several emulation threads the last writer wins (diagnostics only).
inline std::atomic<uint64_t> cpu_crash_word{0};
inline std::atomic<unsigned long> cpu_crash_thread{0};

inline void record_cpu_crash_context(uint32_t pc, uint32_t opcode) noexcept {
	cpu_crash_word.store((uint64_t(pc) << 32) | opcode, std::memory_order_relaxed);
	cpu_crash_thread.store(GetCurrentThreadId(), std::memory_order_relaxed);
}

inline void clear_cpu_crash_context() noexcept {
	if (cpu_crash_thread.load(std::memory_order_relaxed) == GetCurrentThreadId())
		cpu_crash_thread.store(0, std::memory_order_relaxed);
}

inline CpuCrashContext current_cpu_crash_context() noexcept {
	if (cpu_crash_thread.load(std::memory_order_relaxed) != GetCurrentThreadId()) return {};
	const auto word = cpu_crash_word.load(std::memory_order_relaxed);
	return {uint32_t(word >> 32), uint32_t(word), true};
}
#else
inline thread_local CpuCrashContext cpu_crash_context{};

inline void record_cpu_crash_context(uint32_t pc, uint32_t opcode) noexcept {
	cpu_crash_context = {pc, opcode, true};
}

inline void clear_cpu_crash_context() noexcept {
	cpu_crash_context = {};
}

inline CpuCrashContext current_cpu_crash_context() noexcept {
	return cpu_crash_context;
}
#endif
}
