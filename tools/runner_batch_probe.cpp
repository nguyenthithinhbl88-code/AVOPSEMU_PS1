// Single thread, no contention: time each 2048-step batch exactly as Runner::start does it.
#include "core.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <vector>
using C=std::chrono::steady_clock;
int main(int argc,char**argv){
 auto bus=std::make_unique<ps1::Bus>();ps1::Cpu cpu(*bus);bus->load_bios(argv[1]);cpu.reset();
 const double secs=argc>2?atof(argv[2]):10;std::vector<double> us;us.reserve(400000);
 const auto start=C::now();uint64_t guest=0;
 while(std::chrono::duration<double>(C::now()-start).count()<secs){
  const auto t0=C::now();for(unsigned i=0;i<2048;i++){cpu.step();if(cpu.bios_system_error){puts("bios_system_error");return 1;}}
  us.push_back(std::chrono::duration<double,std::micro>(C::now()-t0).count());guest+=2048;}
 std::vector<double> s=us;std::sort(s.begin(),s.end());auto P=[&](double p){return s[size_t(p*(s.size()-1))];};
 double sum=0,over1=0,over4=0,time_in_long=0;for(double x:us){sum+=x;if(x>1000){over1++;time_in_long+=x;}if(x>4000)over4++;}
 printf("batches=%zu avg=%.0fus p50=%.0f p95=%.0f p99=%.0f p99.9=%.0f max=%.0fus | batches>1ms=%.0f (%.1f%% of time) >4ms=%.0f | %.1f MIPS\n",us.size(),sum/us.size(),P(.5),P(.95),P(.99),P(.999),s.back(),over1,100*time_in_long/sum,over4,guest/(sum/1e6)/1e6);
 // where are the long ones in guest time?
 printf("guest instructions retired=%llu SPU frames=%llu pc=%08x\n",(unsigned long long)cpu.instructions,(unsigned long long)bus->spu.generated_frames,cpu.pc);}
