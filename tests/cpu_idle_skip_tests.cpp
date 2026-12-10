// Cpu::run() with idle-loop skipping must leave exactly the state that repeated step() leaves.
#include "core.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
using namespace ps1;
struct M{Bus bus;Cpu cpu{bus};};
static bool same(M& a,M& b){
 auto&x=a.cpu;auto&y=b.cpu;
 for(unsigned i=0;i<x.trace.size();i++)if(std::memcmp(&x.trace[i],&y.trace[i],sizeof(x.trace[i])))return false;
 for(unsigned i=0;i<3;i++)if(a.bus.timers[i].count!=b.bus.timers[i].count||a.bus.timers[i].mode!=b.bus.timers[i].mode)return false;
 return x.r==y.r&&x.cop0==y.cop0&&x.pc==y.pc&&x.next_pc==y.next_pc&&x.hi==y.hi&&x.lo==y.lo&&x.pending_reg==y.pending_reg
  &&x.pending_value==y.pending_value&&x.instructions==y.instructions&&x.delay_slot==y.delay_slot&&x.branch_taken==y.branch_taken
  &&x.interrupts==y.interrupts&&a.bus.ram==b.bus.ram&&a.bus.irq_status==b.bus.irq_status&&a.bus.cd.clocks==b.bus.cd.clocks
  &&a.bus.gpu.video_frames==b.bus.gpu.video_frames&&a.bus.gpu.video_line==b.bus.gpu.video_line&&a.bus.gpu.video_dot==b.bus.gpu.video_dot
  &&a.bus.spu.sample_clock==b.bus.spu.sample_clock;
}
int main(){
 std::mt19937 rng(1234);uint64_t skipped=0;
 // lw v0,0x44d8(a0); nop; slt v0,v0,s1; bne v0,zero,-4; nop   (+ variants)
 const uint32_t gta[]={0x8c8244d8,0,0x0051102a,0x1440fffc,0};
 const uint32_t count_up[]={0x26100001,0x0211102a,0x1440fffd,0,0};         // counting loop: must never be skipped
 const uint32_t store_loop[]={0x8c8244d8,0,0xac9144dc,0x1040fffc,0};       // stores: must never be skipped
 const uint32_t delay_work[]={0x8c8244d8,0,0x1040fffd,0x00511821,0};       // work in the delay slot
 const uint32_t muldiv[]={0x8c8244d8,0,0x00510019,0x1040fffc,0x00001812};  // multu/mflo inside the loop
 const uint32_t branch_in_slot[]={0x1c200000|(17<<21),0x0461fffb,0,0,0};   // bgtz s1,+0 ; bgez v1,-5 in its delay slot
 const uint32_t* programs[]={gta,count_up,store_loop,delay_work,muldiv,branch_in_slot};
 for(int test=0;test<300;test++){
  auto a=std::make_unique<M>(),b=std::make_unique<M>();const unsigned which=test%6;const bool irq=test&1;
  for(M* m:{a.get(),b.get()}){
   for(unsigned i=0;i<5;i++)m->bus.write32(0x1000+i*4,programs[which][i]);
   // IRQ handler: increments the awaited word, acknowledges I_STAT, returns.
   const uint32_t handler[]={0x3c1a8003,0x8f5b44d8,0,0x277b0001,0xaf5b44d8,0x3c1b1f80,0xaf601070,0x401a7000,0,0x03400008,0x42000010};
   for(unsigned i=0;i<11;i++)m->bus.write32(0x80+i*4,handler[i]);
   m->cpu.reset(0x1000);m->cpu.r[4]=0x80030000;m->cpu.r[17]=which==1?100000:(test%7)+1;
   m->cpu.cop0[12]=irq?0x401:0;m->bus.irq_mask=irq?1:0;
  }
  const uint64_t total=1000+rng()%(test%10==0?2000000:20000);
  for(uint64_t d=0;d<total;){
   const uint64_t chunk=std::min<uint64_t>(total-d,1+rng()%(test%3?4096:200));
   for(uint64_t i=0;i<chunk;i++)a->cpu.step();
   const uint64_t got=b->cpu.run(chunk);d+=chunk;
   if(got!=chunk||!same(*a,*b)){std::printf("FAIL test=%d program=%u at=%llu\n",test,which,(unsigned long long)d);return 1;}
  }
  skipped+=b->cpu.run_stats.idle_skipped;
  if((which==1||which==2)&&b->cpu.run_stats.idle_skipped){std::printf("FAIL: skipped a loop with side effects (program %u)\n",which);return 1;}
 }
 if(!skipped){std::puts("FAIL: nothing was skipped");return 1;}
 std::printf("PASS: 300 programs, %llu instructions skipped\n",(unsigned long long)skipped);
}
