#include "wav.hpp"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
namespace {
int failures=0;
void check(bool ok,const char* what){if(!ok){std::fprintf(stderr,"FAIL: %s\n",what);++failures;}}
std::vector<unsigned char> slurp(const std::filesystem::path& p){
 std::ifstream f(p,std::ios::binary);return std::vector<unsigned char>((std::istreambuf_iterator<char>(f)),{});
}
uint32_t rd32(const std::vector<unsigned char>& v,size_t o){return uint32_t(v[o])|uint32_t(v[o+1])<<8|uint32_t(v[o+2])<<16|uint32_t(v[o+3])<<24;}
// Header sanity plus the data payload as int16 values.
bool parse(const std::filesystem::path& p,std::vector<int16_t>& out){
 const auto v=slurp(p);
 if(v.size()<44||std::memcmp(v.data(),"RIFF",4)||std::memcmp(v.data()+8,"WAVEfmt ",8)||std::memcmp(v.data()+36,"data",4))return false;
 const uint32_t data=rd32(v,40);
 if(rd32(v,4)!=data+36||v.size()!=size_t(44)+data||data%4)return false;
 out.clear();for(size_t i=0;i<data;i+=2)out.push_back(int16_t(uint16_t(v[44+i])|uint16_t(v[45+i])<<8));
 return true;
}
std::deque<int16_t> make(size_t count,int16_t seed){std::deque<int16_t> d;for(size_t i=0;i<count;++i)d.push_back(int16_t(seed+int16_t(i*37)));return d;}
}
int main(){
 const auto dir=std::filesystem::temp_directory_path()/"ps1_wav_writer_tests";
 std::filesystem::remove_all(dir);std::filesystem::create_directories(dir);
 {
  // Default limit: one file, same layout as before (44-byte header, little-endian samples).
  const auto path=dir/"single.wav";
  auto samples=make(3000,-5);const std::vector<int16_t> expected(samples.begin(),samples.end());
  {ps1::WaveWriter w(path.string());w.append(samples);w.finish();}
  std::vector<int16_t> got;check(parse(path,got),"single file header");check(got==expected,"single file data");
  check(samples.empty(),"append clears the queue");
  check(!std::filesystem::exists(dir/"single-2.wav"),"no second segment below the limit");
 }
 {
  // Rollover: 3000 bytes of audio with a 1000-byte limit gives three files and no lost or split frames.
  const auto path=dir/"roll.wav";
  auto samples=make(1500,100);const std::vector<int16_t> expected(samples.begin(),samples.end());
  {ps1::WaveWriter w(path.string(),1000);
   auto first=make(0,0);for(int i=0;i<700;++i){first.push_back(samples.front());samples.pop_front();}
   w.append(first);w.append(samples);w.finish();}
  std::vector<int16_t> all,part;
  for(const char* name:{"roll.wav","roll-2.wav","roll-3.wav"}){
   const bool ok=parse(dir/name,part);check(ok,name);if(ok){check(part.size()*2<=1000,"segment within limit");all.insert(all.end(),part.begin(),part.end());}
  }
  check(all==expected,"rollover keeps every sample in order");
  check(!std::filesystem::exists(dir/"roll-4.wav"),"no extra segment");
 }
 {
  // A segment that ends exactly on the limit must not leave an empty extra file.
  const auto path=dir/"exact.wav";
  auto samples=make(500,7);
  {ps1::WaveWriter w(path.string(),1000);w.append(samples);w.finish();}
  std::vector<int16_t> got;check(parse(path,got)&&got.size()==500,"exact fit");
  check(!std::filesystem::exists(dir/"exact-2.wav"),"exact fit creates no empty segment");
 }
 {
  bool threw=false;auto odd=make(3,0);
  try{ps1::WaveWriter w((dir/"odd.wav").string());w.append(odd);}catch(const std::exception&){threw=true;}
  check(threw,"odd sample count is rejected");
 }
 std::filesystem::remove_all(dir);
 if(failures){std::fprintf(stderr,"%d failure(s)\n",failures);return 1;}
 std::puts("wav_writer_tests passed");return 0;
}
