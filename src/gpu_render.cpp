#include "gpu.hpp"
#include "gpu_perf_timer.hpp"
#include <algorithm>
namespace ps1 {
namespace {
int sx11(uint32_t word){const int n=word&2047;return n&1024?n-2048:n;}
int64_t edge(const Gpu::Vertex& a,const Gpu::Vertex& b,const Gpu::Vertex& p){return int64_t(b.x-a.x)*(p.y-a.y)-int64_t(b.y-a.y)*(p.x-a.x);}
bool inclusive(const Gpu::Vertex& a,const Gpu::Vertex& b){return b.y<a.y||(b.y==a.y&&b.x>a.x);}
uint16_t opaque_rgb(uint32_t color){return uint16_t(((color>>3)&31)|((color>>6)&0x3e0)|((color>>9)&0x7c00));}
// Texture-page / texture-window / CLUT constants hoisted once per primitive. sample() is the same arithmetic as
// Gpu::texel() but still reads VRAM live for every texel (framebuffer/texture feedback and palette overlap stay exact).
struct TexSampler {
 const uint16_t* vram;bool blank;unsigned mx,my,wx,wy,base_x,base_y,depth,shift,palette_row,palette_x;
 TexSampler(const Gpu& g,uint16_t clut):vram(g.vram.data()),blank((g.draw_mode&0x800)&&g.allow_texture_y512),
  mx((g.texture_window&31)*8),my(((g.texture_window>>5)&31)*8),
  wx((((g.texture_window>>10)&31)*8)&mx),wy((((g.texture_window>>15)&31)*8)&my),
  base_x((g.draw_mode&15)*64),base_y(((g.draw_mode>>4)&1)*256),depth((g.draw_mode>>7)&3),
  shift(depth==0?2u:depth==1?1u:0u),palette_row(((clut>>6)&511)*1024),palette_x((clut&63)*16){}
 uint16_t sample(unsigned u,unsigned v)const{
  if(blank)return 0;
  u=((u&255)&~mx)|wx;v=((v&255)&~my)|wy;
  uint16_t value=vram[((base_y+v)&511)*1024+((base_x+(u>>shift))&1023)];
  if(depth<2){
   const unsigned index=depth==0?(value>>((u&3)*4))&15:(value>>((u&1)*8))&255;
   value=vram[palette_row+((palette_x+index)&1023)];
  }
  return value;
 }
};
// Exact floor(n/area) for n>=0 stepped by a constant: q/r advance with adds only, so there is no per-pixel division.
struct DivStep {
 int64_t q=0,r=0,qs=0,rs=0;
 void setup(int64_t step,int64_t area){qs=step/area;rs=step%area;if(rs<0){rs+=area;qs--;}}
 void start(int64_t n,int64_t area){q=n/area;r=n%area;}
 void next(int64_t area){q+=qs;r+=rs;if(r>=area){r-=area;q++;}}
};
// Restricts k in [lo,hi] to the values where row+step*k>=threshold (the inside test, solved instead of tested per pixel).
bool clip_edge(int64_t row,int64_t step,int64_t threshold,int64_t& lo,int64_t& hi){
 if(step==0)return row>=threshold;
 if(step>0){const int64_t need=threshold-row;if(need>0)lo=std::max(lo,(need+step-1)/step);return true;}
 const int64_t room=row-threshold;if(room<0)return false;
 hi=std::min(hi,room/(-step));return true;
}
#ifndef AVOPSEMU_TEXTURED_TRIANGLE_REFERENCE
void render_textured_triangle(Gpu& gpu,Gpu::Vertex a,Gpu::Vertex b,Gpu::Vertex c,int64_t area,int x0,int x1,int y0,int y1,uint16_t clut,bool flat,bool raw,bool semi,bool dither){
 if(x0>x1||y0>y1)return;
 const bool i0=inclusive(b,c),i1=inclusive(c,a),i2=inclusive(a,b);
 const int64_t t0=i0?0:1,t1=i1?0:1,t2=i2?0:1; // w==0 counts as inside only on an inclusive edge
 const Gpu::Vertex origin{x0,y0,0,0,0};
 auto row0=edge(b,c,origin),row1=edge(c,a,origin),row2=edge(a,b,origin);
 const int64_t step0_x=b.y-c.y,step1_x=c.y-a.y,step2_x=a.y-b.y;
 const int64_t step0_y=c.x-b.x,step1_y=a.x-c.x,step2_y=b.x-a.x;
 const bool flat_u=a.u==b.u&&a.u==c.u,flat_v=a.v==b.v&&a.v==c.v;
 const TexSampler tex(gpu,clut);
 DivStep us,vs,cs[3];
 if(!flat_u)us.setup(step0_x*a.u+step1_x*b.u+step2_x*c.u,area);
 if(!flat_v)vs.setup(step0_x*a.v+step1_x*b.v+step2_x*c.v,area);
 const int64_t ca[3]={a.color&255,(a.color>>8)&255,(a.color>>16)&255};
 const int64_t cb[3]={b.color&255,(b.color>>8)&255,(b.color>>16)&255};
 const int64_t cc[3]={c.color&255,(c.color>>8)&255,(c.color>>16)&255};
 if(!flat)for(unsigned ch=0;ch<3;ch++)cs[ch].setup(step0_x*ca[ch]+step1_x*cb[ch]+step2_x*cc[ch],area);
 const int64_t width=x1-x0;
 for(int y=y0;y<=y1;y++,row0+=step0_y,row1+=step1_y,row2+=step2_y){
  int64_t lo=0,hi=width;
  if(!clip_edge(row0,step0_x,t0,lo,hi)||!clip_edge(row1,step1_x,t1,lo,hi)||!clip_edge(row2,step2_x,t2,lo,hi)||lo>hi)continue;
  const int64_t w0=row0+step0_x*lo,w1=row1+step1_x*lo,w2=row2+step2_x*lo;
  if(!flat_u)us.start(w0*a.u+w1*b.u+w2*c.u,area);
  if(!flat_v)vs.start(w0*a.v+w1*b.v+w2*c.v,area);
  if(!flat)for(unsigned ch=0;ch<3;ch++)cs[ch].start(w0*ca[ch]+w1*cb[ch]+w2*cc[ch],area);
  const int first=x0+int(lo),last=x0+int(hi);
  for(int x=first;x<=last;x++){
   const unsigned u=flat_u?unsigned(a.u):unsigned(us.q);
   const unsigned v=flat_v?unsigned(a.v):unsigned(vs.q);
   const uint16_t sample=tex.sample(u,v);
   if(raw&&!semi){if(sample)gpu.pixel(unsigned(y*1024+x),sample);}
   else{
    const uint32_t color=flat?a.color:(uint32_t(cs[0].q)|(uint32_t(cs[1].q)<<8)|(uint32_t(cs[2].q)<<16));
    gpu.fragment(x,y,color,sample,true,raw,semi,dither);
   }
   if(!flat_u)us.next(area);
   if(!flat_v)vs.next(area);
   if(!flat)for(unsigned ch=0;ch<3;ch++)cs[ch].next(area);
  }
 }
}
#else
// Reference implementation (per-pixel inside test and divisions); build with -DAVOPSEMU_TEXTURED_TRIANGLE_REFERENCE to compare.
void render_textured_triangle(Gpu& gpu,Gpu::Vertex a,Gpu::Vertex b,Gpu::Vertex c,int64_t area,int x0,int x1,int y0,int y1,uint16_t clut,bool flat,bool raw,bool semi,bool dither){
 const bool i0=inclusive(b,c),i1=inclusive(c,a),i2=inclusive(a,b);
 const Gpu::Vertex origin{x0,y0,0,0,0};
 auto row0=edge(b,c,origin),row1=edge(c,a,origin),row2=edge(a,b,origin);
 const int64_t step0_x=b.y-c.y,step1_x=c.y-a.y,step2_x=a.y-b.y;
 const int64_t step0_y=c.x-b.x,step1_y=a.x-c.x,step2_y=b.x-a.x;
 const bool flat_u=a.u==b.u&&a.u==c.u,flat_v=a.v==b.v&&a.v==c.v;
 if(flat){
  const int64_t u_step=step0_x*a.u+step1_x*b.u+step2_x*c.u;
  const int64_t v_step=step0_x*a.v+step1_x*b.v+step2_x*c.v;
  for(int y=y0;y<=y1;y++){
   auto w0=row0,w1=row1,w2=row2;
   int64_t u_numerator=flat_u?0:row0*a.u+row1*b.u+row2*c.u;
   int64_t v_numerator=flat_v?0:row0*a.v+row1*b.v+row2*c.v;
   for(int x=x0;x<=x1;x++){
    if(w0>=0&&w1>=0&&w2>=0&&(w0!=0||i0)&&(w1!=0||i1)&&(w2!=0||i2)){
     const unsigned u=flat_u?unsigned(a.u):unsigned(u_numerator/area);
     const unsigned v=flat_v?unsigned(a.v):unsigned(v_numerator/area);
     gpu.fragment(x,y,a.color,gpu.texel(u,v,clut),true,raw,semi,dither);
    }
    w0+=step0_x;w1+=step1_x;w2+=step2_x;
    u_numerator+=u_step;v_numerator+=v_step;
   }
   row0+=step0_y;row1+=step1_y;row2+=step2_y;
  }
  return;
 }
 const std::array<int64_t,3> color_a{{int64_t(a.color&255),int64_t((a.color>>8)&255),int64_t((a.color>>16)&255)}};
 const std::array<int64_t,3> color_b{{int64_t(b.color&255),int64_t((b.color>>8)&255),int64_t((b.color>>16)&255)}};
 const std::array<int64_t,3> color_c{{int64_t(c.color&255),int64_t((c.color>>8)&255),int64_t((c.color>>16)&255)}};
 std::array<int64_t,3> color_step{};
 for(unsigned channel=0;channel<3;channel++)color_step[channel]=step0_x*color_a[channel]+step1_x*color_b[channel]+step2_x*color_c[channel];
 for(int y=y0;y<=y1;y++){
  auto w0=row0,w1=row1,w2=row2;
  std::array<int64_t,3> color_numerator{};
  for(unsigned channel=0;channel<3;channel++)color_numerator[channel]=row0*color_a[channel]+row1*color_b[channel]+row2*color_c[channel];
  for(int x=x0;x<=x1;x++){
   if(w0>=0&&w1>=0&&w2>=0&&(w0!=0||i0)&&(w1!=0||i1)&&(w2!=0||i2)){
    const uint32_t color=uint32_t(color_numerator[0]/area)|(uint32_t(color_numerator[1]/area)<<8)|(uint32_t(color_numerator[2]/area)<<16);
    const unsigned u=flat_u?unsigned(a.u):unsigned((w0*a.u+w1*b.u+w2*c.u)/area);
    const unsigned v=flat_v?unsigned(a.v):unsigned((w0*a.v+w1*b.v+w2*c.v)/area);
    gpu.fragment(x,y,color,gpu.texel(u,v,clut),true,raw,semi,dither);
   }
   w0+=step0_x;w1+=step1_x;w2+=step2_x;
   for(unsigned channel=0;channel<3;channel++)color_numerator[channel]+=color_step[channel];
  }
  row0+=step0_y;row1+=step1_y;row2+=step2_y;
 }
}
#endif
}
uint16_t Gpu::texel(unsigned u,unsigned v,uint16_t clut)const{
 if((draw_mode&0x800)&&allow_texture_y512)return 0;
 const unsigned mx=(texture_window&31)*8,my=((texture_window>>5)&31)*8;
 u=((u&255)&~mx)|((((texture_window>>10)&31)*8)&mx);
 v=((v&255)&~my)|((((texture_window>>15)&31)*8)&my);
 const unsigned base_x=(draw_mode&15)*64,base_y=((draw_mode>>4)&1)*256;
 const unsigned depth=(draw_mode>>7)&3;
 const unsigned divisor=depth==0?4:depth==1?2:1;
 uint16_t value=vram[((base_y+v)&511)*1024+((base_x+u/divisor)&1023)];
 if(depth<2){
  const unsigned index=depth==0?(value>>((u&3)*4))&15:(value>>((u&1)*8))&255;
  value=vram[((clut>>6)&511)*1024+(((clut&63)*16+index)&1023)];
 }
 return value;
}
void Gpu::fragment(int x,int y,uint32_t color,uint16_t texture,bool textured,bool raw,bool semi,bool dither){
 if(textured&&texture==0)return;
 uint16_t value;
 if(textured&&raw)value=texture;
 else{
  static constexpr int matrix[4][4]={{-4,0,-3,1},{2,-2,3,-1},{-3,1,-4,0},{3,-1,2,-2}};
  int c0=int(color&255),c1=int((color>>8)&255),c2=int((color>>16)&255);
  if(textured){ // texel (5 bit) * colour (8 bit) / 16; both non-negative, so the shift equals the old division
   c0=(int(texture&31)*c0)>>4;c1=(int((texture>>5)&31)*c1)>>4;c2=(int((texture>>10)&31)*c2)>>4;
  }
  if(dither){
   const int adjustment=matrix[y&3][x&3];
   c0=std::clamp(c0+adjustment,0,255);c1=std::clamp(c1+adjustment,0,255);c2=std::clamp(c2+adjustment,0,255);
  }else{c0=std::min(c0,255);c1=std::min(c1,255);c2=std::min(c2,255);} // no dither: values are already >=0
  value=uint16_t((c0>>3)|((c1>>3)<<5)|((c2>>3)<<10));
  if(textured)value|=texture&0x8000;
 }
 const unsigned index=unsigned(y*1024+x);
 if(semi&&(!textured||(texture&0x8000))){
  // Blend mode is selected once (not per channel); operands are 5-bit and non-negative so >> equals the old /.
  const unsigned back=vram[index];unsigned blended=value&0x8000u;
  switch((draw_mode>>5)&3){
  case 0:for(unsigned s=0;s<15;s+=5)blended|=((((back>>s)&31)>>1)+(((value>>s)&31)>>1))<<s;break;
  case 1:for(unsigned s=0;s<15;s+=5)blended|=unsigned(std::min(int(((back>>s)&31)+((value>>s)&31)),31))<<s;break;
  case 2:for(unsigned s=0;s<15;s+=5)blended|=unsigned(std::max(int((back>>s)&31)-int((value>>s)&31),0))<<s;break;
  default:for(unsigned s=0;s<15;s+=5)blended|=unsigned(std::min(int(((back>>s)&31)+(((value>>s)&31)>>2)),31))<<s;break;
  }
  value=uint16_t(blended);
 }
 pixel(index,value);
}
void Gpu::render_triangle(Vertex a,Vertex b,Vertex c,uint16_t clut,bool textured,bool raw,bool semi,bool dither){
 ScopedGpuRasterTimer raster_timer(raster_time_ns);
 int64_t area=edge(a,b,c);if(!area)return;
 if(std::max({a.x,b.x,c.x})-std::min({a.x,b.x,c.x})>=1024||std::max({a.y,b.y,c.y})-std::min({a.y,b.y,c.y})>=512)return;
 if(area<0){std::swap(b,c);area=-area;}
 const int x0=std::max({0,left,std::min({a.x,b.x,c.x})}),x1=std::min({1023,right,std::max({a.x,b.x,c.x})});
 const int y0=std::max({0,top,std::min({a.y,b.y,c.y})}),y1=std::min({511,bottom,std::max({a.y,b.y,c.y})});
 const bool flat=(a.color&0xffffff)==(b.color&0xffffff)&&(a.color&0xffffff)==(c.color&0xffffff);
 if(textured){
   render_textured_triangle(*this,a,b,c,area,x0,x1,y0,y1,clut,flat,raw,semi,dither);
  return;
 }
 if(x0>x1||y0>y1)return;
 // Same scheme as the textured path: per row, solve the inside interval once (no per-pixel edge test) and step
 // the colour with exact add-only division (no per-pixel int64 divide).
 const bool i0=inclusive(b,c),i1=inclusive(c,a),i2=inclusive(a,b);
 const int64_t t0=i0?0:1,t1=i1?0:1,t2=i2?0:1;
 const Vertex origin{x0,y0,0,0,0};
 auto row0=edge(b,c,origin),row1=edge(c,a,origin),row2=edge(a,b,origin);
 const int64_t step0_x=b.y-c.y,step1_x=c.y-a.y,step2_x=a.y-b.y;
 const int64_t step0_y=c.x-b.x,step1_y=a.x-c.x,step2_y=b.x-a.x;
 const int64_t ca[3]={a.color&255,(a.color>>8)&255,(a.color>>16)&255};
 const int64_t cb[3]={b.color&255,(b.color>>8)&255,(b.color>>16)&255};
 const int64_t cc[3]={c.color&255,(c.color>>8)&255,(c.color>>16)&255};
 DivStep cs[3];
 if(!flat)for(unsigned ch=0;ch<3;ch++)cs[ch].setup(step0_x*ca[ch]+step1_x*cb[ch]+step2_x*cc[ch],area);
 const int64_t width=x1-x0;
 const bool plain=!semi&&!dither;
 const uint16_t flat_value=uint16_t(opaque_rgb(a.color)|(force_mask?0x8000:0));
 for(int y=y0;y<=y1;y++,row0+=step0_y,row1+=step1_y,row2+=step2_y){
  int64_t lo=0,hi=width;
  if(!clip_edge(row0,step0_x,t0,lo,hi)||!clip_edge(row1,step1_x,t1,lo,hi)||!clip_edge(row2,step2_x,t2,lo,hi)||lo>hi)continue;
  const int first=x0+int(lo),last=x0+int(hi);
  if(flat&&plain&&!check_mask){ // opaque flat span: one fill
   std::fill_n(vram.begin()+(y*1024+first),last-first+1,flat_value);
   continue;
  }
  if(!flat){
   const int64_t w0=row0+step0_x*lo,w1=row1+step1_x*lo,w2=row2+step2_x*lo;
   for(unsigned ch=0;ch<3;ch++)cs[ch].start(w0*ca[ch]+w1*cb[ch]+w2*cc[ch],area);
  }
  for(int x=first;x<=last;x++){
   const uint32_t color=flat?a.color:(uint32_t(cs[0].q)|(uint32_t(cs[1].q)<<8)|(uint32_t(cs[2].q)<<16));
   if(plain)pixel(unsigned(y*1024+x),opaque_rgb(color));
   else fragment(x,y,color,0,false,raw,semi,dither);
   if(!flat)for(unsigned ch=0;ch<3;ch++)cs[ch].next(area);
  }
 }
}
void Gpu::polygon_packet(){
 const unsigned op=packet[0]>>24,n=(op&8)?4:3;const bool textured=op&4,gouraud=op&16,raw=op&1,semi=op&2;
 std::array<Vertex,4> vertices{};unsigned cursor=1;uint16_t clut=0;
 for(unsigned i=0;i<n;i++){
  auto& v=vertices[i];v.color=i&&gouraud?packet[cursor++]:packet[0];
  const uint32_t xy=packet[cursor++];v.x=sx11(xy)+offset_x;v.y=sx11(xy>>16)+offset_y;
  if(textured){const uint32_t uv=packet[cursor++];v.u=uv&255;v.v=(uv>>8)&255;
   if(i==0)clut=uint16_t(uv>>16);
   if(i==1){draw_mode=(draw_mode&~0x1ffu)|((uv>>16)&0x1ff);status=(status&~0x1ffu)|(draw_mode&0x1ff);}
  }
 }
 const bool dither=(draw_mode&0x200)&&(gouraud||(textured&&!raw));
 render_triangle(vertices[0],vertices[1],vertices[2],clut,textured,raw,semi,dither);
 if(n==4)render_triangle(vertices[1],vertices[2],vertices[3],clut,textured,raw,semi,dither);
}
void Gpu::rectangle_packet(){
 ScopedGpuRasterTimer raster_timer(raster_time_ns);
 const unsigned op=packet[0]>>24;const bool textured=op&4,raw=op&1,semi=op&2;
 const int x=sx11(packet[1])+offset_x,y=sx11(packet[1]>>16)+offset_y;
 unsigned w=1,h=1;const unsigned size=(op>>3)&3;
 if(!size){const uint32_t wh=packet[textured?3:2];w=wh&1023;h=(wh>>16)&511;}
 else if(size==2)w=h=8;else if(size==3)w=h=16;
 const unsigned u=textured?packet[2]&255:0,v=textured?(packet[2]>>8)&255:0;
 const uint16_t clut=textured?uint16_t(packet[2]>>16):0;
 const int du=(draw_mode&0x1000)?-1:1,dv=(draw_mode&0x2000)?-1:1;
 const int x0=std::max({0,left,x}),x1=std::min({1023,right,x+int(w)-1});
 const int y0=std::max({0,top,y}),y1=std::min({511,bottom,y+int(h)-1});
 if(!textured&&!semi&&!check_mask&&x0<=x1&&y0<=y1){
  const auto color=uint16_t(opaque_rgb(packet[0])|(force_mask?0x8000:0));
  for(int py=y0;py<=y1;py++)std::fill_n(vram.begin()+py*1024+x0,x1-x0+1,color);
  return;
 }
 // Hoist texture-window/page/CLUT address arithmetic, but read VRAM per pixel.
 // Live reads preserve framebuffer/texture feedback and palette overlap ordering.
 if(textured&&x0<=x1&&y0<=y1&&(x1-x0+1)*(y1-y0+1)>=128){
  if((draw_mode&0x800)&&allow_texture_y512)return;
  const unsigned mx=(texture_window&31)*8,my=((texture_window>>5)&31)*8;
  const unsigned wx=((texture_window>>10)&31)*8&mx,wy=((texture_window>>15)&31)*8&my;
  const unsigned bx=(draw_mode&15)*64,by=((draw_mode>>4)&1)*256,depth=(draw_mode>>7)&3;
  const unsigned divide=depth==0?2:depth==1?1:0;
  const unsigned palette_y=((clut>>6)&511)*1024,palette_x=(clut&63)*16;
  std::array<unsigned,1024> words;std::array<unsigned char,1024> shifts;
  for(int px=x0;px<=x1;px++){
   const unsigned tu=((unsigned(int(u)+(px-x)*du)&255)&~mx)|wx;
   words[px-x0]=(bx+(tu>>divide))&1023;
   shifts[px-x0]=static_cast<unsigned char>(depth==0?(tu&3)*4:(tu&1)*8);
  }
  for(int py=y0;py<=y1;py++){
   const unsigned tv=((unsigned(int(v)+(py-y)*dv)&255)&~my)|wy,row=((by+tv)&511)*1024;
   for(int px=x0;px<=x1;px++){
    uint16_t sample=vram[row+words[px-x0]];
    if(depth<2){const unsigned index=(sample>>shifts[px-x0])&(depth==0?15:255);sample=vram[palette_y+((palette_x+index)&1023)];}
    if(raw&&!semi){if(sample)pixel(unsigned(py*1024+px),sample);}
    else fragment(px,py,packet[0],sample,true,raw,semi,false);
   }
  }
  return;
 }
 for(int py=y0;py<=y1;py++)for(int px=x0;px<=x1;px++){
  const uint16_t sample=textured?texel(unsigned(int(u)+(px-x)*du),unsigned(int(v)+(py-y)*dv),clut):0;
  if(!textured&&!semi)pixel(unsigned(py*1024+px),opaque_rgb(packet[0]));
  else fragment(px,py,packet[0],sample,textured,raw,semi,false);
 }
}
}

#include "core.hpp"
namespace ps1 {
unsigned install_texture_demo(Bus& bus){
 bus.gpu.reset();unsigned n=0;
 auto emit=[&](uint32_t word){bus.write32(n++*4,word);};
 emit(0x3c081f80);emit(0x35081810);
 auto send=[&](uint32_t word){emit(0x3c090000|(word>>16));emit(0x35290000|(word&65535));emit(0xad090000);};
 auto xy=[](unsigned x,unsigned y){return x|(y<<16);};
 send(0x02201810);send(0);send(xy(320,240));
 send(0xe3000000);send(0xe4000000|319|(239<<10));send(0xe5000000);send(0xe6000000);
 // Original 8x8 checkerboard uploaded through actual GP0 CPU-to-VRAM commands.
 send(0xa0000000);send(640);send(xy(8,8));
 for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x+=2){
  const uint16_t a=((x/2+y/2)&1)?0x7c1f:0x03ff;
  const uint16_t b=(((x+1)/2+y/2)&1)?0x7c1f:0x03ff;
  send(uint32_t(a)|(uint32_t(b)<<16));
 }
 auto quad=[&](unsigned x,unsigned y,uint32_t color){
  send(0x2c000000|color);send(xy(x,y));send(0);send(xy(x+120,y));send((0x10au<<16)|8);
  send(xy(x,y+120));send(8<<8);send(xy(x+120,y+120));send(8|(8<<8));
 };
 quad(24,24,0x808080);quad(176,24,0x404040);
 send(0xe100010a);
 send(0x65000000);send(xy(24,176));send(0);send(xy(8,8));
 send(0x6000c0ff);send(xy(48,176));send(xy(96,16));
 send(0xe100012a);send(0x620000ff);send(xy(96,184));send(xy(96,24));
 return n;
}
}
