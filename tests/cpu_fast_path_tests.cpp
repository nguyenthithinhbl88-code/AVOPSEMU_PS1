#include "core.hpp"
#include <cstdint>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
// Differential test for Cpu::run_fast. Programs are dense in exactly what the fast path executes (ALU, shifts, HI/LO,
// every branch/jump kind including branches in delay slots, back-to-back loads to the same register, RAM/scratchpad
// loads and stores at all widths, misaligned and near-watched-byte accesses) mixed with instructions it must hand back
// (ADD/ADDI/SUB overflow, SYSCALL/BREAK, reserved opcodes, LWL/LWR/SWL/SWR, COP0, MMIO and BIOS loads). Cpu::run(n) must
// leave the same state as n calls to step(): registers, PC pair, delay-slot state, pending load, HI/LO, COP0, instruction
// counter, device clocks, RAM/scratchpad, the 128-entry trace ring and Bus::writer_*.
namespace {
using ps1::Bus;using ps1::Cpu;
struct Machine{Bus bus;Cpu cpu{bus};};
constexpr uint32_t code_base=0x1000;constexpr unsigned code_words=160;
uint32_t rtype(unsigned rs,unsigned rt,unsigned rd,unsigned sh,unsigned fn){return (rs<<21)|(rt<<16)|(rd<<11)|(sh<<6)|fn;}
uint32_t itype(unsigned op,unsigned rs,unsigned rt,uint32_t imm){return (op<<26)|(rs<<21)|(rt<<16)|(imm&0xffffu);}
struct Gen{
 std::mt19937_64 g;explicit Gen(uint64_t seed):g(seed){}
 unsigned rnd(uint64_t n){return unsigned(g()%n);}
 unsigned reg(){return 1+rnd(7);}           // r1..r7 are the only registers the generator writes
 unsigned any(){return rnd(8);}
 uint32_t word(unsigned index){
  const unsigned k=rnd(100);
  if(k<30){ // register ALU, including the functions that must fall back
   static const unsigned fn[]={0,2,3,4,6,7,33,35,36,37,38,39,42,43,16,17,18,19,24,25,26,27,32,34,12,13,63,1,5};
   return rtype(any(),any(),reg(),rnd(32),fn[rnd(rnd(30)==0?29:24)]);
  }
  if(k<48){static const unsigned op[]={9,10,11,12,13,14,15,9,9,8};return itype(op[rnd(10)],any(),reg(),rnd(65536)-(rnd(2)?0:32768));}
  if(k<70){ // memory: bases are fixed registers r8 (RAM), r9 (scratchpad), r10 (near the watched byte), r11 (MMIO), r12 (BIOS)
   static const unsigned load[]={32,33,35,36,37,34,38},store[]={40,41,43,42,46};
   static const unsigned base[]={8,8,8,9,9,10,11,12,0};
   const bool st=rnd(10)<4;const unsigned b=base[rnd(9)];
   unsigned off=rnd(0x80);if(rnd(3))off&=~3u;else if(rnd(2))off&=~1u;
   if(b==10)off=rnd(16);
   if(b==11)off=(rnd(2)?0x70:0x814)+4*rnd(2);
   return itype(st?store[rnd(rnd(8)==0?5:3)]:load[rnd(rnd(8)==0?7:5)],b,reg(),off);
  }
  if(k<80){ // branches (offset stays inside the program), also placed in delay slots
   static const unsigned op[]={4,5,6,7,1};
   const int back=rnd(2)?-int(rnd(8)):int(rnd(8));
   const unsigned o=op[rnd(5)];
   return itype(o,any(),o==1?rnd(2)*0x11u+rnd(2):any(),uint32_t(back));
  }
  if(k<86){const uint32_t target=(code_base>>2)+rnd(code_words);return ((rnd(2)?2u:3u)<<26)|target;}
  if(k<90)return rtype(any(),0,rnd(2)?31:reg(),0,rnd(2)?8:9); // JR / JALR (target is whatever the register holds)
  if(k<93)return itype(rnd(2)?16:18,rnd(4)*4,reg(),rnd(32)<<11); // COP0/COP2 moves: fall back
  return 0;
 }
};
void install(Machine& m,uint64_t seed){
 Gen gen(seed);
 for(unsigned i=0;i<code_words;i++)m.bus.write32(code_base+i*4,gen.word(i));
 m.bus.write32(code_base+code_words*4,(2u<<26)|(code_base>>2));m.bus.write32(code_base+code_words*4+4,0);
 const uint32_t handler[]={0x401a7000u,itype(9,26,26,4),rtype(26,0,0,0,8),0x42000010u}; // mfc0 k0,EPC; addiu; jr; rfe
 for(unsigned i=0;i<4;i++)m.bus.write32(0x80+i*4,handler[i]);
 for(unsigned i=0;i<0x200;i+=4)m.bus.write32(0x2000+i,uint32_t(gen.g()));
 for(unsigned i=0;i<0x100;i+=4)m.bus.write32(0x1f0000+i,uint32_t(gen.g()));
}
std::unique_ptr<Machine> make(uint64_t seed){
 auto m=std::make_unique<Machine>();install(*m,seed);
 std::mt19937_64 g(seed^0x9e3779b97f4a7c15ull);
 m->cpu.reset(code_base);
 m->cpu.cop0[12]=(seed%4==0)?0x0000ff01u:0x0000ff00u;   // mostly no interrupts, sometimes IEc with all masks
 if(seed%7==0)m->cpu.cop0[12]|=0x10000;                   // cache isolation: stores are dropped
 if(seed%11==0)m->cpu.cop0[12]|=2;                        // user mode
 if(seed%5==0)m->cpu.cop0[12]|=1u<<30;
 for(unsigned i=1;i<=7;i++)m->cpu.r[i]=uint32_t(g());
 m->cpu.r[8]=0x2000;m->cpu.r[9]=0x1f800000;m->cpu.r[10]=0x001f0060;m->cpu.r[11]=0x1f801000;m->cpu.r[12]=0xbfc00100;
 m->bus.irq_mask=(seed%4==0)?0x7ff:0;m->bus.irq_status=uint16_t(g()&0x7fe);
 m->bus.spu.sample_clock=unsigned(g()%768);m->bus.cd.clocks=g();
 return m;
}
std::string dump(const Machine& m){
 std::ostringstream o;const auto& c=m.cpu;const auto& b=m.bus;o<<std::hex;
 for(auto v:c.r)o<<v<<' ';
 o<<c.pc<<' '<<c.next_pc<<' '<<c.hi<<' '<<c.lo<<' '<<c.pending_reg<<' '<<c.pending_value<<' '<<c.delay_slot<<c.branch_taken<<' ';
 for(auto v:c.cop0)o<<v<<' ';
 o<<std::dec<<c.instructions<<' '<<c.interrupts<<' '<<c.reserved_exceptions<<' '<<c.deferred_ticks<<'|';
 o<<std::hex<<b.writer_pc<<' '<<b.writer_opcode<<' '<<std::dec<<b.writer_instruction<<' '<<b.writer_cpu<<'|';
 for(const auto& t:c.trace)o<<std::hex<<t.pc<<','<<t.opcode<<','<<t.rs_value<<','<<t.rt_value<<','<<t.load_reg<<','<<t.load_value<<' ';
 o<<'|'<<b.cd.clocks<<' '<<b.spu.sample_clock<<' '<<b.irq_status<<' '<<b.previous_irq_lines<<' '<<b.watch_total;
 for(const auto& w:b.watch_writes)o<<' '<<w.clock<<','<<w.instruction<<','<<w.pc<<','<<unsigned(w.after);
 o<<'|'<<b.gpu.video_dot<<' '<<b.gpu.video_line<<' '<<b.timers[0].count<<' '<<b.timers[2].count<<'|';
 uint64_t h=1469598103934665603ull;
 for(unsigned i=0;i<0x3000;i++){h^=b.ram[i];h*=1099511628211ull;}
 for(unsigned i=0x1f0000;i<0x1f0200;i++){h^=b.ram[i];h*=1099511628211ull;}
 for(auto v:b.scratch){h^=v;h*=1099511628211ull;}
 o<<h;return o.str();
}
}
int main(){try{
 uint64_t programs=0,instructions=0,fast=0,deferred=0;
 for(uint64_t seed=1;seed<=6000;seed++){
  auto a=make(seed),b=make(seed);std::mt19937_64 g(seed*104729);
  for(unsigned round=0;round<4;round++){
   const unsigned n=1+unsigned(g()%(round==3?4000:200));
   std::string ea,eb;
   try{a->cpu.run(n);}catch(const std::exception& e){ea=e.what();}
   try{for(unsigned i=0;i<n;i++)b->cpu.step();}catch(const std::exception& e){eb=e.what();}
   if(ea!=eb)throw std::runtime_error("exception mismatch seed="+std::to_string(seed)+" round="+std::to_string(round)+" run=\""+ea+"\" step=\""+eb+"\"");
   const auto da=dump(*a),db=dump(*b);
   if(da!=db)throw std::runtime_error("state mismatch seed="+std::to_string(seed)+" round="+std::to_string(round)+" n="+std::to_string(n)+"\n run ="+da+"\n step="+db);
   if(!ea.empty())break;
  }
  programs++;instructions+=b->cpu.instructions;fast+=a->cpu.run_stats.fast;deferred+=a->cpu.run_stats.deferred;
 }
 if(fast<instructions/8)throw std::runtime_error("fast path barely exercised: "+std::to_string(fast)+" of "+std::to_string(instructions));
 std::cout<<"PASS: Cpu::run fast path equals step() over "<<programs<<" programs ("<<instructions<<" instructions, "<<fast<<" on the fast path, "<<deferred<<" deferred)\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
