#pragma once
#include <algorithm>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
namespace ps1 {
// 16-bit stereo 44.1 kHz WAV writer.
// - Samples are packed into one buffer and written with a single call (the old version issued two put() calls per sample).
// - A RIFF file cannot hold more than 4 GiB. Instead of failing after hours of emulation, the writer finishes the current
//   file and continues in "name-2.wav", "name-3.wav", ... without splitting a stereo frame. A file below the limit is
//   byte-identical to the old output.
class WaveWriter {
 std::ofstream file;
 std::filesystem::path base;
 uint32_t bytes=0;          // data bytes in the current file
 unsigned part=1;           // 1-based segment number
 uint32_t max_data;         // data bytes allowed per file (multiple of 4)
 std::vector<char> buffer;
 static void put16(char* p,uint16_t n){p[0]=char(n);p[1]=char(n>>8);}
 static void put32(char* p,uint32_t n){put16(p,uint16_t(n));put16(p+2,uint16_t(n>>16));}
 std::filesystem::path path_for(unsigned n) const {
  if(n==1)return base;
  auto p=base;p.replace_filename(base.stem().string()+"-"+std::to_string(n)+base.extension().string());return p;
 }
 void open_part(){
  file.close();file.clear();
  file.open(path_for(part),std::ios::binary|std::ios::trunc);
  if(!file)throw std::runtime_error("Cannot create WAV output");
  char h[44];
  const char* tag="RIFF";for(int i=0;i<4;i++)h[i]=tag[i];put32(h+4,36);
  const char* fmt="WAVEfmt ";for(int i=0;i<8;i++)h[8+i]=fmt[i];
  put32(h+16,16);put16(h+20,1);put16(h+22,2);put32(h+24,44100);put32(h+28,176400);put16(h+32,4);put16(h+34,16);
  const char* data="data";for(int i=0;i<4;i++)h[36+i]=data[i];put32(h+40,0);
  file.write(h,44);bytes=0;
  if(!file)throw std::runtime_error("Cannot create WAV output");
 }
 void close_part(){
  char v[4];put32(v,bytes+36);file.seekp(4);file.write(v,4);
  put32(v,bytes);file.seekp(40);file.write(v,4);
  file.flush();file.seekp(0,std::ios::end);
  if(!file)throw std::runtime_error("WAV finalization failed");
 }
public:
 // max_data_bytes is only lowered by tests to exercise segment rollover.
 explicit WaveWriter(const std::string& path,uint32_t max_data_bytes=0xffffffffu-36):base(path),max_data(max_data_bytes&~3u){
  if(max_data<4)throw std::runtime_error("WAV segment limit too small");
  open_part();
 }
 void append(std::deque<int16_t>& samples){
  if(samples.size()&1)throw std::runtime_error("Stereo sample count must be even");
  size_t index=0;const size_t total=samples.size();
  while(index<total){
   uint32_t room=max_data-bytes;
   if(room<4){ // segment full: finish it and continue in the next file
    close_part();++part;open_part();
    std::cerr<<"WAV segment full, continuing in "<<path_for(part).string()<<"\n";
    room=max_data;
   }
   const size_t take=std::min<size_t>(total-index,room/2);
   buffer.resize(take*2);
   auto it=samples.begin()+static_cast<std::ptrdiff_t>(index);
   for(size_t i=0;i<take;++i,++it)put16(buffer.data()+i*2,uint16_t(*it));
   file.write(buffer.data(),static_cast<std::streamsize>(buffer.size()));
   bytes+=uint32_t(take*2);index+=take;
   if(!file)throw std::runtime_error("WAV write failed");
  }
  samples.clear();
 }
 void finish(){close_part();}
 ~WaveWriter(){if(file.is_open()){try{close_part();}catch(...){}}}
};
}
