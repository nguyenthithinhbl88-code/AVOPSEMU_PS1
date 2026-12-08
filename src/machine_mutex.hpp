#pragma once
#include <condition_variable>
#include <cstdint>
#include <mutex>
namespace ps1 {
// FIFO (ticket) mutex guarding the shared PS1 machine state (Cpu/Bus/SPU/GPU).
//
// std::mutex makes no fairness promise: the CPU Runner releases the lock after a 2048-instruction
// batch and immediately re-acquires it ("barging"), so the audio worker and the UI thread can wait
// for most of every second even though their critical sections are tiny. std::this_thread::yield()
// does not change that. Here waiters are served strictly in arrival order, so after each Runner
// batch the oldest waiting consumer (audio PCM pickup, UI repaint poll) runs before the Runner
// can take the lock again. Waiting threads sleep on a condition variable; nothing spins.
//
// Satisfies BasicLockable/Lockable: use with std::lock_guard / std::unique_lock as with std::mutex.
// Not recursive. Not usable with std::condition_variable (which needs std::unique_lock<std::mutex>).
class MachineMutex {
 std::mutex gate;
 std::condition_variable turn;
 uint64_t next_ticket=0,now_serving=0; // free <=> next_ticket==now_serving
public:
 MachineMutex()=default;
 MachineMutex(const MachineMutex&)=delete;
 MachineMutex& operator=(const MachineMutex&)=delete;
 void lock(){
  std::unique_lock<std::mutex> state(gate);
  const uint64_t mine=next_ticket++;
  if(mine==now_serving)return; // uncontended fast path
  turn.wait(state,[&]{return mine==now_serving;});
 }
 bool try_lock(){
  std::lock_guard<std::mutex> state(gate);
  if(next_ticket!=now_serving)return false;
  ++next_ticket;return true;
 }
 void unlock(){
  bool waiters;
  {std::lock_guard<std::mutex> state(gate);++now_serving;waiters=next_ticket!=now_serving;}
  if(waiters)turn.notify_all();
 }
};
}
