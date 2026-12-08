#include "machine_mutex.hpp"
#include <atomic>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <vector>
void ck(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int main(){try{
 using namespace std::chrono_literals;
 ps1::MachineMutex m;
 // Basic Lockable/Lockable contract and standard RAII wrappers.
 ck(m.try_lock(),"try_lock succeeds on a free mutex");ck(!m.try_lock(),"try_lock fails while held");m.unlock();
 {std::unique_lock<ps1::MachineMutex> l(m);ck(l.owns_lock(),"unique_lock owns");ck(!m.try_lock(),"held by unique_lock");l.unlock();ck(m.try_lock(),"free after unique_lock::unlock");m.unlock();}
 // Mutual exclusion: unsynchronised read-modify-write must not lose updates.
 {uint64_t counter=0;std::atomic<bool> overlap{false};std::atomic<int> inside{0};
  std::vector<std::thread> t;for(int i=0;i<4;i++)t.emplace_back([&]{for(int n=0;n<50000;n++){std::lock_guard<ps1::MachineMutex> l(m);if(inside.fetch_add(1)!=0)overlap=true;counter++;inside.fetch_sub(1);}});
  for(auto& x:t){x.join();}
  ck(!overlap,"never two owners");ck(counter==200000,"no lost updates");}
 // FIFO: waiters run in arrival order, and a releasing thread cannot barge ahead of a queued waiter.
 {std::vector<int> order;std::mutex order_mutex;std::vector<std::thread> t;
  m.lock();
  for(int i=0;i<5;i++){t.emplace_back([&,i]{std::lock_guard<ps1::MachineMutex> l(m);std::lock_guard<std::mutex> o(order_mutex);order.push_back(i);});std::this_thread::sleep_for(30ms);}
  m.unlock();for(auto& x:t){x.join();}
  ck(order==std::vector<int>({0,1,2,3,4}),"waiters acquire in FIFO order");}
 {std::atomic<bool> waiter_ran{false};m.lock();
  std::thread w([&]{std::lock_guard<ps1::MachineMutex> l(m);waiter_ran=true;});
  std::this_thread::sleep_for(30ms);m.unlock();
  m.lock(); // immediate re-lock by the releaser (the Runner pattern) must queue behind the waiter
  ck(waiter_ran.load(),"releaser re-locking immediately does not barge past a queued waiter");m.unlock();w.join();}
 std::cout<<"PASS: Lockable contract, mutual exclusion under contention, FIFO order, no barging\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
