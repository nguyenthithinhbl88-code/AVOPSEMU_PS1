// Compares Cpu::step() (one device tick per instruction) with Cpu::run() (ticks batched while devices are quiet)
// on synthetic guest loops: two RAM loops and several MMIO polling loops. Prints host time, MIPS and a checksum that
// must match between both modes (and between builds, so before/after runs can be compared).
#include "core.hpp"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>
namespace {
using Clock=std::chrono::steady_clock;
struct Machine{ps1::Bus bus;ps1::Cpu cpu{bus};};
// ALU loop: addiu r1,r1,1 ; addu r2,r2,r1 ; xor r3,r2,r1 ; j loop ; nop
void alu_loop(Machine& m){
 const uint32_t code[]={0x24210001,0x00411021,0x00411826,0x08000400,0};
 for(unsigned i=0;i<5;i++)m.bus.write32(0x1000+i*4,code[i]);
}
// Load/store loop over RAM: lw r4,0(r8) ; addiu r4,r4,1 ; sw r4,0(r8) ; lw r5,4(r8) ; addu r5,r5,r4 ; sw r5,4(r8) ; j loop ; nop
void memory_loop(Machine& m){
 const uint32_t code[]={0x8d040000,0x24840001,0xad040000,0x8d050004,0x00a42821,0xad050004,0x08000400,0};
 for(unsigned i=0;i<8;i++)m.bus.write32(0x1000+i*4,code[i]);
 m.cpu.r[8]=0x2000;
}
// MMIO polling loop (the shape of a BIOS/game "wait until the device says so" loop, never exits):
//   L: <load r4,offset(r8)> ; nop (load delay) ; andi r5,r4,0 ; beq r5,r0,L ; nop
// r8 = 0xbf800000 (KSEG1 view of 0x1f800000). One MMIO read per five instructions.
void poll_loop(Machine& m,uint32_t load){
 const uint32_t code[]={load,0,0x30850000,0x10a0fffc,0};
 for(unsigned i=0;i<5;i++)m.bus.write32(0x1000+i*4,code[i]);
 m.cpu.r[8]=0xbf800000;
}
void poll_istat(Machine& m){poll_loop(m,0x8d041070);}    // lw  r4,0x1070(r8)  I_STAT
void poll_timer0(Machine& m){poll_loop(m,0x8d041100);}   // lw  r4,0x1100(r8)  timer 0 counter
void poll_gpustat(Machine& m){poll_loop(m,0x8d041814);}  // lw  r4,0x1814(r8)  GPUSTAT
void poll_spustat(Machine& m){poll_loop(m,0x95041dae);}  // lhu r4,0x1dae(r8)  SPUSTAT
void poll_cdstatus(Machine& m){poll_loop(m,0x91041800);} // lbu r4,0x1800(r8)  CD index/status register
void poll_timer0_mode(Machine& m){poll_loop(m,0x8d041104);} // lw r4,0x1104(r8)  timer 0 MODE: reading clears bits 11/12, not side-effect free (control)
struct Result{double seconds;uint64_t checksum;};
Result measure(void(*program)(Machine&),bool batched,uint64_t count){
 auto m=std::make_unique<Machine>();program(*m);const uint32_t base=m->cpu.r[8];m->cpu.reset(0x1000);m->cpu.r[8]=base;
 const auto start=Clock::now();
 if(batched){for(uint64_t done=0;done<count;)done+=m->cpu.run(std::min<uint64_t>(2048,count-done));}
 else for(uint64_t i=0;i<count;i++)m->cpu.step();
 const double s=std::chrono::duration<double>(Clock::now()-start).count();
 uint64_t sum=m->cpu.pc;for(auto v:m->cpu.r)sum=sum*1099511628211ull^v;
 sum=sum*1099511628211ull^m->bus.gpu.video_frames^m->bus.cd.clocks^m->bus.timers[0].count^m->bus.timers[2].count;
 for(uint64_t v:{uint64_t(m->bus.gpu.video_dot),uint64_t(m->bus.gpu.video_line),uint64_t(m->bus.irq_status),uint64_t(m->bus.spu.sample_clock),m->cpu.instructions})sum=sum*1099511628211ull^v;
 return {s,sum};
}
}
int main(){
 constexpr uint64_t count=20000000;
 struct Case{const char* name;void(*program)(Machine&);} cases[]={{"alu loop",alu_loop},{"load/store loop",memory_loop},
  {"poll I_STAT",poll_istat},{"poll timer0 counter",poll_timer0},{"poll GPUSTAT",poll_gpustat},
  {"poll SPUSTAT",poll_spustat},{"poll CD status",poll_cdstatus},{"poll timer0 mode (impure control)",poll_timer0_mode}};
 bool ok=true;
 for(const auto& c:cases){
  const auto serial=measure(c.program,false,count),batched=measure(c.program,true,count);
  std::cout<<c.name<<": step() "<<serial.seconds<<" s ("<<count/serial.seconds/1e6<<" MIPS), run() "<<batched.seconds<<" s ("<<count/batched.seconds/1e6<<" MIPS), speedup x"<<serial.seconds/batched.seconds
           <<", checksum "<<(serial.checksum==batched.checksum?"match":"MISMATCH")<<"\n";
  ok=ok&&serial.checksum==batched.checksum;
 }
 return ok?0:1;
}
