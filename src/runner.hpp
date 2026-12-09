#pragma once
#include "core.hpp"
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>
#include "machine_mutex.hpp"
namespace ps1 {
// Owner must stop/join before replacing Cpu/Bus or directly mutating machine state.
class Runner {
 Cpu& cpu;MachineMutex& machine;
   std::thread worker;std::atomic<bool> quit{false},alive{false},debugger_paused{false};
  std::atomic<uint64_t> core_time_ns{0},machine_lock_wait_ns{0};
 std::mutex wait_mutex;std::condition_variable wake;
 std::string failure;
public:
 Runner(Cpu& c,MachineMutex& m):cpu(c),machine(m){}
 ~Runner(){stop();}
 // device_clock=true paces on the emulated machine clock (Bus tick count, includes RAM wait states), so game speed never
 // depends on the host monitor refresh rate; false keeps the old instruction-count pacing.
 void start(bool paced=true,bool device_clock=true);
 void stop();
 bool active()const{return alive.load();}
   bool debugger_paused_at_break()const{return debugger_paused.load();}
 std::string error(){std::lock_guard<MachineMutex> lock(machine);return failure;}
 uint64_t core_time_nanoseconds()const{return core_time_ns.load(std::memory_order_relaxed);}
 uint64_t machine_lock_wait_nanoseconds()const{return machine_lock_wait_ns.load(std::memory_order_relaxed);}
};
}
