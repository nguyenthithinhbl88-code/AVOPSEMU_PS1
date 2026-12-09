#include "core.hpp"
#include <cstdint>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
// Differential test: Cpu::run(n) must leave exactly the state produced by n calls to Cpu::step().
// Random programs mix RAM/scratchpad/BIOS loads and stores, MMIO reads and writes (timers, I_STAT/I_MASK, GPUSTAT),
// stores next to the watched RAM byte, branches with delay slots, arithmetic overflow exceptions and timer IRQs.
// Side-effect-free MMIO reads (I_STAT/I_MASK, GPUSTAT, timer counter/target, SPU registers, CD status byte) are tried at
// every access width, with LWL/LWR/LWC2, misaligned addresses and a read that throws, both scattered in random code and
// in long polling loops; reads with side effects (timer mode, CD response, SIO) are mixed in as the control.
namespace {
using ps1::Bus;
using ps1::Cpu;

struct Machine {
 Bus bus;
 Cpu cpu{bus};
};

constexpr uint32_t code_base=0x1000;
constexpr unsigned code_words=192;
// Data bases kept in fixed registers (the generator never writes them).
constexpr unsigned r_ram=8,r_scratch=9,r_timer0=10,r_istat=11,r_gpustat=12,r_bios=13,r_timer1=14,r_timer2=15,r_watch=16,r_imask=17,r_spu=18,r_cd=19,r_sio=20;

uint32_t rtype(unsigned rs,unsigned rt,unsigned rd,unsigned sh,unsigned fn){return (rs<<21)|(rt<<16)|(rd<<11)|(sh<<6)|fn;}
uint32_t itype(unsigned op,unsigned rs,unsigned rt,uint32_t imm){return (op<<26)|(rs<<21)|(rt<<16)|(imm&0xffffu);}

struct Generator {
 std::mt19937_64 g;
 explicit Generator(uint64_t seed):g(seed){}
 unsigned rnd(uint64_t n){return unsigned(g()%n);}
 unsigned reg(){return 1+rnd(7);}
 unsigned any(){return rnd(8);}
  // One MMIO read. Mostly side-effect free ones, at all widths; some with side effects and some that fault or throw.
 uint32_t mmio_read(){
  const unsigned d=reg();
  switch(rnd(14)){
   case 0:{static const unsigned b[]={r_timer0,r_timer1,r_timer2};static const unsigned op[]={35,37,33};const unsigned o=op[rnd(3)];return itype(o,b[rnd(3)],d,rnd(2)?0:8);} // counter/target
   case 1:{static const unsigned b[]={r_timer0,r_timer1,r_timer2};return itype(35,b[rnd(3)],d,4);}                                   // MODE: clears bits 11/12
   case 2:{static const unsigned op[]={35,37,33,36,32};const unsigned o=op[rnd(5)];unsigned off=rnd(8);if(o==35)off&=~3u;else if(o==37||o==33)off&=~1u;return itype(o,rnd(2)?r_istat:r_imask,d,off);}
   case 3:{static const unsigned op[]={35,37,33,36,32};const unsigned o=op[rnd(5)];unsigned off=rnd(4);if(o==35)off=0;else if(o==37||o==33)off&=2;return itype(o,r_gpustat,d,off);}
   case 4:return itype(rnd(2)?34:38,rnd(2)?r_istat:r_gpustat,d,rnd(4));                                                         // LWL/LWR, any alignment
   case 5:return itype(50,rnd(3)?r_istat:r_gpustat,rnd(32),0);                                                                   // LWC2 (CpU exception unless COP2 enabled)
   case 6:return itype(rnd(2)?37:33,r_spu,d,0x1ae&~1u);                                                                         // SPUSTAT
   case 7:return itype(rnd(4)?37:35,r_spu,d,(rnd(0x80)&~3u)*2);                                                                 // SPU registers (a few reach offset 0x1a8 and throw)
   case 8:return itype(rnd(2)?36:32,r_cd,d,0);                                                                                  // CD status byte
   case 9:return itype(rnd(2)?36:35,r_cd,d,rnd(2)?1:0);                                                                         // CD response/word read: side effects
   case 10:return itype(35,r_sio,d,0);                                                                                          // SIO data: side effects
   case 11:return itype(rnd(2)?35:37,rnd(2)?r_istat:r_timer0,d,1+rnd(3));                                                       // misaligned: address error
   case 12:return itype(37,r_spu,d,rnd(3)==0?0x1a8:0x1ae);                                                                      // SPU FIFO manual read (throws) / SPUSTAT
   default:return itype(35,rnd(2)?r_istat:r_gpustat,d,0);
  }
 }
 uint32_t plain(){
  const unsigned k=rnd(100);
  if(k<40){static const unsigned fn[]={33,35,36,37,38,39,42,43,32,34};return rtype(any(),any(),reg(),0,fn[rnd(rnd(40)==0?10:8)]);}
  if(k<50){static const unsigned fn[]={0,2,3};return rtype(0,any(),reg(),rnd(32),fn[rnd(3)]);}
  if(k<62){static const unsigned op[]={9,12,13,10,11,14};return itype(op[rnd(6)],any(),reg(),uint32_t(g()));}
  if(k<64)return itype(15,0,reg(),uint32_t(g()));
  if(k<74){ // RAM / scratchpad / BIOS loads
   static const unsigned op[]={35,33,37,32,36,34,38};const unsigned o=op[rnd(7)];
   static const unsigned base[]={r_ram,r_ram,r_scratch,r_watch,r_bios};const unsigned b=base[rnd(5)];
   unsigned off=rnd(0x80);if(o==35)off&=~3u;else if(o==33||o==37)off&=~1u;
   return itype(o,b,reg(),off);
  }
  if(k<82){ // RAM / scratchpad stores (some land next to the watched byte)
   static const unsigned op[]={43,41,40,42,46};const unsigned o=op[rnd(5)];
   static const unsigned base[]={r_ram,r_scratch,r_watch,r_watch};const unsigned b=base[rnd(4)];
   unsigned off=rnd(0x40);if(o==43)off&=~3u;else if(o==41)off&=~1u;
   return itype(o,b,any(),off);
  }
  if(k<94)return mmio_read();
  if(k<98){ // MMIO writes: timer mode/target, I_MASK, I_STAT acknowledge
   switch(rnd(3)){
    case 0:{static const unsigned b[]={r_timer0,r_timer1,r_timer2};return itype(43,b[rnd(3)],any(),4+4*rnd(2));}
    case 1:return itype(43,r_imask,any(),0);
    default:return itype(43,r_istat,0,0);
   }
  }
  return 0;
 }
};

void install_program(Machine& m,uint64_t seed){
 Generator gen(seed*2654435761ull+17);
 std::vector<uint32_t> code;
 if(seed%3==0){
  // Polling loop: a few plain instructions and MMIO reads, closed by an always-taken backward branch (never exits).
  const unsigned body=3+gen.rnd(12);
  for(unsigned i=0;i<body;i++)code.push_back(gen.rnd(10)<5?gen.mmio_read():gen.plain());
  code.push_back(itype(4,0,0,uint32_t(-int(code.size()+1))&0xffffu)); // beq r0,r0,loop start
  code.push_back(gen.plain());                                            // delay slot
  for(unsigned i=0;i<4;i++)code.push_back(0);
  for(unsigned i=0;i<code.size();i++)m.bus.write32(code_base+i*4,code[i]);
  const uint32_t handler[]={0x401a7000u,itype(9,26,26,4),rtype(26,0,0,0,8),0x42000010u};
  for(unsigned i=0;i<4;i++)m.bus.write32(0x80+i*4,handler[i]);
  return;
 }
 while(code.size()<code_words){
  if(gen.rnd(100)<9&&code.size()+8<code_words){
   const unsigned skip=1+gen.rnd(3);
   code.push_back(itype(gen.rnd(2)?4:5,gen.reg(),gen.reg(),skip));
   code.push_back(gen.plain());           // delay slot
   for(unsigned i=0;i<skip;i++)code.push_back(gen.plain());
  }else code.push_back(gen.plain());
 }
 code.push_back((2u<<26)|((code_base>>2)&0x3ffffffu)); // j code_base
 code.push_back(0);
 for(unsigned i=0;i<code.size();i++)m.bus.write32(code_base+i*4,code[i]);
 // Exception handler at 0x80000080: skip the faulting instruction (mfc0 k0,EPC; addiu k0,k0,4; jr k0; rfe).
 const uint32_t handler[]={0x401a7000u,itype(9,26,26,4),rtype(26,0,0,0,8),0x42000010u};
 for(unsigned i=0;i<4;i++)m.bus.write32(0x80+i*4,handler[i]);
}

void randomize_devices(Machine& m,uint64_t seed){
 Bus& b=m.bus;std::mt19937_64 g(seed);auto rnd=[&](uint64_t n){return unsigned(g()%n);};
 const unsigned hres[]={0,1,2,3};
 b.gpu.display[3]=hres[rnd(4)]|(rnd(2)?8u:0)|(rnd(2)?64u:0)|(rnd(3)==0?32u:0);
 b.gpu.horizontal_range_set=rnd(2);b.gpu.vertical_range_set=rnd(2);
 b.gpu.display[1]=rnd(4096)|(rnd(4096)<<12);b.gpu.display[2]=rnd(320)|(rnd(320)<<10);
 b.gpu.update_hblank_range();
 const unsigned clocks=(b.gpu.display[3]&8)?3406:3413;
 b.gpu.video_line=rnd((b.gpu.display[3]&8)?314:263);
 b.gpu.video_field=rnd(2);b.gpu.update_video_status();
 switch(rnd(5)){
  case 0:b.gpu.video_dot=clocks-1-rnd(400);break;
  case 1:b.gpu.video_dot=b.gpu.hblank_start>rnd(300)?b.gpu.hblank_start-rnd(300):0;break;
  case 2:b.gpu.video_dot=b.gpu.hblank_end>rnd(300)?b.gpu.hblank_end-rnd(300):0;break;
  default:b.gpu.video_dot=rnd(clocks);
 }
 if(b.gpu.video_dot>=clocks)b.gpu.video_dot=clocks-1;
 b.gpu.video_fraction=rnd(7);b.gpu.pixel_fraction=rnd(4);
 if(rnd(4)){b.gpu.video_hblank=b.gpu.hblank_end<=b.gpu.hblank_start||b.gpu.video_dot<b.gpu.hblank_start||b.gpu.video_dot>=b.gpu.hblank_end;}
 else b.gpu.video_hblank=rnd(2);
 for(unsigned i=0;i<3;i++){
  auto& t=b.timers[i];
  t.mode=uint16_t(rnd(4)==0?(rnd(0x800)):(rnd(2)?(rnd(8)<<1|(rnd(2)?0x400:0)):((rnd(4)<<8)|(rnd(0x40)))));
  if(rnd(3)==0)t.mode|=0x100;
  if(rnd(3)==0)t.mode|=0x200;
  t.target=uint16_t(rnd(3)==0?rnd(65536):(rnd(2)?0xffff:rnd(400)));
  switch(rnd(4)){case 0:t.count=uint16_t(t.target-rnd(700));break;case 1:t.count=uint16_t(0xffff-rnd(700));break;case 2:t.count=uint16_t(rnd(65536));break;default:t.count=uint16_t(rnd(20));}
  t.divider=rnd(8);t.fired=rnd(2);t.sync_started=rnd(2);
 }
 b.spu.sample_clock=rnd(3)==0?700+rnd(68):rnd(768);
 b.irq_status=uint16_t(rnd(1024)&~1u);b.irq_mask=uint16_t(rnd(4)?rnd(0x800):0x7ff);b.previous_irq_lines=uint16_t(rnd(1024));
 b.cd.clocks=g();
 if(rnd(5)==0)b.dma[2+rnd(3)].chop_wait=rnd(60);
}

std::unique_ptr<Machine> make_machine(uint64_t seed){
 auto m=std::make_unique<Machine>();
 install_program(*m,seed);
 randomize_devices(*m,seed);
 std::mt19937_64 g(seed^0x9e3779b97f4a7c15ull);
 m->cpu.reset(code_base);
 m->cpu.cop0[12]=0x0000ff01u;                       // IEc=1, all IM bits, BEV=0 (handler in RAM)
 for(unsigned i=1;i<=7;i++)m->cpu.r[i]=uint32_t(g());
 m->cpu.r[r_ram]=0x00002000;m->cpu.r[r_scratch]=0x1f800000;m->cpu.r[r_timer0]=0x1f801100;m->cpu.r[r_istat]=0x1f801070;
 m->cpu.r[r_gpustat]=0x1f801814;m->cpu.r[r_bios]=0xbfc00100;m->cpu.r[r_timer1]=0x1f801110;m->cpu.r[r_timer2]=0x1f801120;
 m->cpu.r[r_watch]=0x001f0060;m->cpu.r[r_imask]=0x1f801074;m->cpu.r[r_spu]=0x1f801c00;m->cpu.r[r_cd]=0x1f801800;m->cpu.r[r_sio]=0x1f801040;
 if(seed%5==0)m->cpu.cop0[12]|=1u<<30;               // COP2 enabled: LWC2 really reads the bus
 return m;
}

uint64_t fnv(const uint8_t* p,size_t n,uint64_t h=1469598103934665603ull){for(size_t i=0;i<n;i++){h^=p[i];h*=1099511628211ull;}return h;}

std::string dump(const Machine& m){
 std::ostringstream o;const auto& b=m.bus;const auto& c=m.cpu;const auto& g=b.gpu;
 o<<std::hex;
 for(auto v:c.r)o<<v<<' ';
 o<<c.pc<<' '<<c.next_pc<<' '<<c.hi<<' '<<c.lo<<' '<<c.pending_reg<<' '<<c.pending_value<<' '<<c.delay_slot<<c.branch_taken<<' ';
 for(auto v:c.cop0)o<<v<<' ';
 o<<std::dec<<c.instructions<<' '<<c.interrupts<<' '<<c.reserved_exceptions<<' '<<c.deferred_ticks<<'|';
 o<<g.video_fraction<<' '<<g.video_dot<<' '<<g.video_line<<' '<<g.video_field<<' '<<g.video_vblank<<' '<<g.video_frames<<' '<<g.vblank_events<<' '
  <<g.pixel_fraction<<' '<<g.timer_dots<<' '<<g.video_hblank<<' '<<g.timer_hblank_rise<<' '<<g.status<<'|';
 for(const auto& t:b.timers)o<<t.count<<','<<t.mode<<','<<t.target<<','<<t.divider<<','<<t.fired<<','<<t.sync_started<<' ';
 o<<'|'<<b.irq_status<<' '<<b.irq_mask<<' '<<b.previous_irq_lines<<' '<<b.irq0_latch_requests<<' '<<b.irq0_latch_edges<<' '<<b.irq0_ack_writes<<' '<<b.irq0_ack_clears<<' '
  <<b.cd.clocks<<' '<<b.spu.sample_clock<<' '<<b.spu.audio.size()<<' '<<b.dma[2].chop_wait<<','<<b.dma[3].chop_wait<<','<<b.dma[4].chop_wait<<'|';
 o<<b.watch_total;for(const auto& w:b.watch_writes)o<<' '<<w.clock<<','<<w.instruction<<','<<w.pc<<','<<unsigned(w.after);
 o<<'|'<<fnv(b.ram.data(),0x3000)<<' '<<fnv(b.ram.data()+0x1f0000,0x200)<<' '<<fnv(b.scratch.data(),b.scratch.size());
 return o.str();
}
}

int main(){try{
 uint64_t trials=0,instructions=0,deferred=0,phases=0,syncs=0,pure=0,irqs=0,thrown=0,rounds=0;
 for(uint64_t seed=1;seed<=12000;seed++){
  auto fast=make_machine(seed),serial=make_machine(seed);
  std::mt19937_64 g(seed*7919);
  if(g()%8==0)fast->cpu.fast_run_enabled=false; // the disabled path is a plain step() loop and must agree too
  for(unsigned round=0;round<4;round++){
   const unsigned n=1+unsigned(g()%(round==3?3000:90));
   std::string fast_error,serial_error;uint64_t done=0;
   try{done=fast->cpu.run(n);}catch(const std::exception& e){fast_error=e.what();}
   uint64_t steps=0;
   try{for(unsigned i=0;i<n;i++){serial->cpu.step();steps++;}}catch(const std::exception& e){serial_error=e.what();}
   rounds++;
   if(fast_error!=serial_error){std::ostringstream e;e<<"exception mismatch seed="<<seed<<" round="<<round<<" fast=\""<<fast_error<<"\" serial=\""<<serial_error<<"\"";throw std::runtime_error(e.str());}
   if(fast_error.empty()&&done!=steps){std::ostringstream e;e<<"run() returned "<<done<<" but "<<steps<<" steps were requested, seed="<<seed<<" round="<<round;throw std::runtime_error(e.str());}
   const auto a=dump(*fast),b=dump(*serial);
   if(a!=b){std::ostringstream e;e<<"state mismatch seed="<<seed<<" round="<<round<<" n="<<n<<"\n run   ="<<a<<"\n serial="<<b;throw std::runtime_error(e.str());}
   if(!fast_error.empty()){thrown++;break;}
  }
  trials++;instructions+=serial->cpu.instructions;irqs+=serial->cpu.interrupts;
  deferred+=fast->cpu.run_stats.deferred;phases+=fast->cpu.run_stats.phases;syncs+=fast->cpu.run_stats.syncs;pure+=fast->cpu.run_stats.pure_syncs;
 }
 if(!deferred||!phases||!syncs||!pure||!irqs)throw std::runtime_error("test did not exercise deferral, MMIO synchronisation and IRQs");
 std::cout<<"PASS: Cpu::run equals step() over "<<trials<<" random programs ("<<rounds<<" rounds, "<<instructions<<" instructions; "
          <<deferred<<" deferred in "<<phases<<" phases, "<<syncs<<" MMIO syncs, "<<pure<<" side-effect-free MMIO reads kept in-phase, "<<irqs<<" IRQ exceptions, "<<thrown<<" bus faults)\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
