#include "core.hpp"
#include <cstdint>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
// Differential test: Bus::tick_timers_batch(n) must leave exactly the state produced by n calls to tick_timers().
namespace {
using ps1::Bus;
void randomize(Bus& b,uint64_t seed){
 std::mt19937_64 g(seed);auto rnd=[&](uint64_t n){return unsigned(g()%n);};
 const unsigned hres[]={0,1,2,3};
 b.gpu.display[3]=hres[rnd(4)]|(rnd(2)?8u:0)|(rnd(2)?64u:0)|(rnd(3)==0?32u:0);
 b.gpu.horizontal_range_set=rnd(2);b.gpu.vertical_range_set=rnd(2);
 b.gpu.display[1]=rnd(4096)|(rnd(4096)<<12);b.gpu.display[2]=rnd(320)|(rnd(320)<<10);
 b.gpu.update_hblank_range();
 const unsigned clocks=(b.gpu.display[3]&8)?3406:3413;
 b.gpu.video_line=rnd((b.gpu.display[3]&8)?314:263);
 b.gpu.video_field=rnd(2);b.gpu.update_video_status();
 switch(rnd(5)){
  case 0:b.gpu.video_dot=clocks-1-rnd(12);break;
  case 1:b.gpu.video_dot=b.gpu.hblank_start>rnd(10)?b.gpu.hblank_start-rnd(10):0;break;
  case 2:b.gpu.video_dot=b.gpu.hblank_end>rnd(10)?b.gpu.hblank_end-rnd(10):0;break;
  default:b.gpu.video_dot=rnd(clocks);
 }
 if(b.gpu.video_dot>=clocks)b.gpu.video_dot=clocks-1;
 b.gpu.video_fraction=rnd(7);b.gpu.pixel_fraction=rnd(4);
 if(rnd(4)){b.gpu.video_hblank=b.gpu.hblank_end<=b.gpu.hblank_start||b.gpu.video_dot<b.gpu.hblank_start||b.gpu.video_dot>=b.gpu.hblank_end;}
 else b.gpu.video_hblank=rnd(2);
 for(unsigned i=0;i<3;i++){
  auto& t=b.timers[i];
  t.mode=uint16_t(rnd(4)==0?(rnd(0x800)):(rnd(2)?(rnd(8)<<1|(rnd(2)?0x400:0)):((rnd(4)<<8)|(rnd(0x40)))));
  if(rnd(3)==0)t.mode|=0x100;if(rnd(3)==0)t.mode|=0x200;
  t.target=uint16_t(rnd(3)==0?rnd(65536):(rnd(2)?0xffff:rnd(40)));
  switch(rnd(4)){case 0:t.count=uint16_t(t.target-rnd(70));break;case 1:t.count=uint16_t(0xffff-rnd(70));break;case 2:t.count=uint16_t(rnd(65536));break;default:t.count=uint16_t(rnd(20));}
  t.divider=rnd(8);t.fired=rnd(2);t.sync_started=rnd(2);
 }
 b.spu.sample_clock=rnd(3)==0?760+rnd(8):rnd(768);
 b.irq_status=uint16_t(rnd(1024));b.irq_mask=uint16_t(rnd(1024));b.previous_irq_lines=uint16_t(rnd(1024));
 b.cd.clocks=g();
 if(rnd(12)==0)b.dma[2+rnd(3)].chop_wait=rnd(5);
}
std::string dump(const Bus& b){
 std::ostringstream o;const auto& g=b.gpu;
 o<<g.video_fraction<<' '<<g.video_dot<<' '<<g.video_line<<' '<<g.video_field<<' '<<g.video_vblank<<' '<<g.video_frames<<' '<<g.vblank_events<<' '
  <<g.pixel_fraction<<' '<<g.timer_dots<<' '<<g.video_hblank<<' '<<g.timer_hblank_rise<<' '<<g.status<<' ';
 for(const auto& t:b.timers)o<<t.count<<','<<t.mode<<','<<t.target<<','<<t.divider<<','<<t.fired<<','<<t.sync_started<<' ';
 o<<b.irq_status<<' '<<b.previous_irq_lines<<' '<<b.irq0_latch_requests<<' '<<b.irq0_latch_edges<<' '<<b.cd.clocks<<' '<<b.spu.sample_clock<<' '
  <<b.dma[2].chop_wait<<b.dma[3].chop_wait<<b.dma[4].chop_wait<<' '<<b.spu.audio.size();
 return o.str();
}
}
int main(){try{
 Bus batch,serial;
 uint64_t trials=0,fast_possible=0;
 for(uint64_t seed=1;seed<=60000;seed++){
  randomize(batch,seed);randomize(serial,seed);
  std::mt19937_64 g(seed*7919);
  for(unsigned round=0;round<4;round++){
   const unsigned n=1+unsigned(g()%(round==3?900:48));
   batch.tick_timers_batch(n);for(unsigned i=0;i<n;i++)serial.tick_timers();
   trials++;
   const auto a=dump(batch),b=dump(serial);
   if(a!=b){std::ostringstream e;e<<"state mismatch seed="<<seed<<" round="<<round<<" n="<<n<<"\n batch ="<<a<<"\n serial="<<b;throw std::runtime_error(e.str());}
  }
 }
 std::cout<<"PASS: tick_timers_batch equals serial tick_timers over "<<trials<<" randomized GPU/timer/IRQ/SPU-clock batches\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
