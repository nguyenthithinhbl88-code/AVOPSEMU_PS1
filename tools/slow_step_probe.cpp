// Find single cpu.step() calls that are very slow, and what the guest was doing.
#include "core.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <map>
#include <memory>
#include <vector>
using C=std::chrono::steady_clock;
int main(int argc,char**argv){
 auto bus=std::make_unique<ps1::Bus>();ps1::Cpu cpu(*bus);bus->load_bios(argv[1]);cpu.reset();
 const double secs=argc>2?atof(argv[2]):8;
 struct Ev{double us;uint32_t pc,op;uint64_t at;};std::vector<Ev> ev;double total_us=0,slow_us=0;uint64_t n=0;
 const auto start=C::now();
 while(std::chrono::duration<double>(C::now()-start).count()<secs){
  for(unsigned i=0;i<2048;i++){
   const uint32_t pc=cpu.pc;const auto t0=C::now();cpu.step();const double us=std::chrono::duration<double,std::micro>(C::now()-t0).count();
   total_us+=us;n++;if(us>150){slow_us+=us;uint32_t op=0;if(pc<0x00200000||(pc>=0x80000000&&pc<0x80200000)||(pc>=0xa0000000&&pc<0xa0200000)||(pc>=0xbfc00000))op=bus->read32(pc);ev.push_back({us,pc,op,n});}}}
 printf("steps=%llu timed_total=%.0fms | steps>150us: %zu = %.0fms (%.1f%% of step time)\n",(unsigned long long)n,total_us/1e3,ev.size(),slow_us/1e3,100*slow_us/total_us);
 std::map<uint32_t,std::pair<unsigned,double>> byPc;for(auto&e:ev){auto&p=byPc[e.pc];p.first++;p.second+=e.us;}
 std::vector<std::pair<double,uint32_t>> top;for(auto&k:byPc)top.push_back({k.second.second,k.first});std::sort(top.rbegin(),top.rend());
 printf("distinct pcs among slow steps: %zu\n top pcs (total ms, count, avg us, opcode):\n",byPc.size());
 for(size_t i=0;i<std::min<size_t>(8,top.size());i++){auto&p=byPc[top[i].second];uint32_t op=0;for(auto&e:ev)if(e.pc==top[i].second){op=e.op;break;}printf("  pc=%08x  %.0f ms  x%u  avg %.0f us  op=%08x\n",top[i].second,p.second/1e3,p.first,p.second/p.first,op);}
 std::sort(ev.begin(),ev.end(),[](const Ev&a,const Ev&b){return a.us>b.us;});
 printf(" slowest single steps:\n");for(size_t i=0;i<std::min<size_t>(5,ev.size());i++)printf("  %.0f us at pc=%08x op=%08x (step %llu)\n",ev[i].us,ev[i].pc,ev[i].op,(unsigned long long)ev[i].at);
}
