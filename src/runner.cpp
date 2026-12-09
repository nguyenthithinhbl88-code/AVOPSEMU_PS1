#include "runner.hpp"
#include <chrono>
#include <stdexcept>
#ifdef _WIN32
#include "win_crash_diagnostics.hpp"
#endif
namespace ps1 {
namespace {
struct ElapsedCounter {
 std::atomic<uint64_t>& counter;
 std::chrono::steady_clock::time_point start;
 ElapsedCounter(std::atomic<uint64_t>& value,std::chrono::steady_clock::time_point begin):counter(value),start(begin){}
 ~ElapsedCounter(){counter.fetch_add(uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count()),std::memory_order_relaxed);}
};
}
void Runner::stop(){quit=true;wake.notify_all();if(worker.joinable())worker.join();alive=false;}
void Runner::start(bool paced,bool device_clock){
 stop();{std::lock_guard<MachineMutex> lock(machine);failure.clear();cpu.resume_from_debug_break();}debugger_paused=false;
 core_time_ns.store(0,std::memory_order_relaxed);machine_lock_wait_ns.store(0,std::memory_order_relaxed);
 quit=false;alive=true;
 try{worker=std::thread([this,paced,device_clock]{
  using Clock=std::chrono::steady_clock;const auto start=Clock::now();uint64_t clocks=0,clock_base=0;
  try{
    {std::lock_guard<MachineMutex> lock(machine);clock_base=cpu.bus.cd.clocks;}
    while(!quit){
      bool debug_break_hit=false;
     {const auto wait_start=Clock::now();std::unique_lock<MachineMutex> lock(machine);const auto acquired=Clock::now();
      machine_lock_wait_ns.fetch_add(uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(acquired-wait_start).count()),std::memory_order_relaxed);
      ElapsedCounter core_timer(core_time_ns,acquired);
       // One batched call per lock hold (same 2048-instruction batch as before). Cpu::run stops right after a BIOS
       // SystemError or a debugger break, so the checks below see the same state as the old per-step loop did.
       const uint64_t executed=cpu.run(2048);
       if(cpu.bios_system_error)throw std::runtime_error(cpu.failure_summary());
       if(cpu.debug_break_pending){failure=cpu.debug_break_description();debugger_paused=true;debug_break_hit=true;}
       else if(device_clock){const uint64_t now_clocks=cpu.bus.cd.clocks;if(now_clocks<clock_base)clock_base=now_clocks; // machine was reset underneath us: rebase
        clocks=now_clocks-clock_base;}
       else clocks+=executed;
      }
      if(debug_break_hit)break;
    std::this_thread::yield(); // MachineMutex is FIFO, so waiting audio/UI consumers already run before the next batch; this only lets the OS reschedule
    if(paced){const auto target=start+std::chrono::nanoseconds(int64_t(double(clocks)*1e9/33868800.0));
     if(target-Clock::now()>std::chrono::milliseconds(2)){std::unique_lock<std::mutex> lock(wait_mutex);wake.wait_until(lock,target,[this]{return quit.load();});}
    }
   }
   }catch(const std::exception& e){
#ifdef _WIN32
    win_diag::write_event("Runner",e.what(),true);
#endif
     std::lock_guard<MachineMutex> lock(machine);cpu.record_diagnostic_error(e.what());failure=e.what();
   }catch(...){
#ifdef _WIN32
    win_diag::write_event("Runner","Non-standard exception in CPU worker",true);
#endif
     std::lock_guard<MachineMutex> lock(machine);cpu.record_diagnostic_error("Non-standard exception in CPU worker");failure="Non-standard exception in CPU worker";
   }
  alive=false;
  });}catch(const std::exception& e){
   alive=false;
#ifdef _WIN32
   win_diag::write_event("Runner",e.what(),true);
#endif
   throw;
  }catch(...){
   alive=false;
#ifdef _WIN32
   win_diag::write_event("Runner","Could not create CPU worker thread",true);
#endif
   throw;
  }
}
}
