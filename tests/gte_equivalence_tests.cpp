// Bit-exact differential test: optimized ps1::Gte vs. the pre-optimization reference ps1ref::Gte.
#include "gte.hpp"
#include "gte_reference.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
namespace {
uint32_t seed=0x6774650du;
uint32_t rnd(){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
// Mix of full-range randoms, small values and boundary values to drive saturation and 44-bit overflow.
uint32_t pick(){
 static const uint32_t edge[]={0,1,2,0x7ffe,0x7fff,0x8000,0x8001,0xffff,0x10000,0xffff7fff,0xffff8000,0xffff8001,0xffffffff,
  0x7fffffff,0x80000000,0x80000001,0x00ffffff,0x01000000,0x1000,0xfffff000,0xfff,0x3fffffff,0x40000000,0xc0000000};
 switch(rnd()%6){
  case 0:return edge[rnd()%(sizeof edge/sizeof edge[0])];
  case 1:return uint32_t(int32_t(int16_t(rnd())));
  case 2:return rnd()&0xff;
  case 3:return (rnd()&0xffff)|(rnd()&0xffff0000u);
  default:return rnd();
 }
}
template<class A,class B> bool same(const A& a,const B& b,const char* where,unsigned long long trial,unsigned step,uint32_t op){
 if(a.commands!=b.commands||a.last_command!=b.last_command){std::printf("MISMATCH %s: counters trial=%llu step=%u op=%08x\n",where,trial,step,op);return false;}
 for(unsigned i=0;i<32;i++){
  if(a.data[i]!=b.data[i]){std::printf("MISMATCH %s: data[%u] new=%08x ref=%08x trial=%llu step=%u op=%08x\n",where,i,a.data[i],b.data[i],trial,step,op);return false;}
  if(a.control[i]!=b.control[i]){std::printf("MISMATCH %s: control[%u] new=%08x ref=%08x trial=%llu step=%u op=%08x\n",where,i,a.control[i],b.control[i],trial,step,op);return false;}
  if(a.read_data(i)!=b.read_data(i)){std::printf("MISMATCH %s: read_data(%u) new=%08x ref=%08x trial=%llu\n",where,i,a.read_data(i),b.read_data(i),trial);return false;}
  if(a.read_control(i)!=b.read_control(i)){std::printf("MISMATCH %s: read_control(%u) trial=%llu\n",where,i,trial);return false;}
 }
 return true;
}
}
int main(int argc,char** argv){
 const unsigned long long trials=argc>1?std::strtoull(argv[1],nullptr,10):400000ull;
 unsigned long long executed=0,rejected=0;
 for(unsigned long long t=0;t<trials;t++){
  ps1::Gte a;ps1ref::Gte b;
  for(unsigned i=0;i<32;i++){const uint32_t d=pick(),c=pick();a.write_data(i,d);b.write_data(i,d);a.write_control(i,c);b.write_control(i,c);}
  if(!same(a,b,"after-writes",t,0,0))return 1;
  const unsigned steps=1+rnd()%8;
  for(unsigned s=0;s<steps;s++){
   const uint32_t op=(rnd()&0x01ffffc0u)|(rnd()%64);
   const bool ra=a.execute(op),rb=b.execute(op);
   if(ra!=rb){std::printf("MISMATCH return value trial=%llu op=%08x new=%d ref=%d\n",t,op,int(ra),int(rb));return 1;}
   ra?executed++:rejected++;
   if(!same(a,b,"after-execute",t,s,op))return 1;
   // interleave register traffic like real code does between GTE commands
   if(rnd()%3==0){const unsigned i=rnd()%32;const uint32_t v=pick();a.write_data(i,v);b.write_data(i,v);}
   if(rnd()%5==0){const unsigned i=rnd()%32;const uint32_t v=pick();a.write_control(i,v);b.write_control(i,v);}
   if(!same(a,b,"after-writes2",t,s,op))return 1;
  }
 }
 std::printf("PASS: ps1::Gte == reference over %llu states, %llu executed + %llu rejected opcodes (all 64 opcode values)\n",trials,executed,rejected);
 return 0;
}
