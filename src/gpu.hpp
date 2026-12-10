#pragma once
#include <cstdint>
#include <vector>
#include <array>
namespace ps1 {
// Functional VRAM command subset, not a timing-accurate display controller.
struct Gpu {
 std::vector<uint16_t> vram=std::vector<uint16_t>(1024*512);
 std::array<uint32_t,12> packet{};
 unsigned count=0;
 uint64_t words=0,polygons=0,rectangles=0,line_segments=0;
   uint64_t raster_time_ns=0;
 std::array<uint32_t,64> history{};
 struct Vertex {int x=0,y=0,u=0,v=0;uint32_t color=0;};
 uint16_t texel(unsigned u,unsigned v,uint16_t clut)const;
 void fragment(int x,int y,uint32_t color,uint16_t texture,bool textured,bool raw,bool semi,bool dither);
 void render_triangle(Vertex a,Vertex b,Vertex c,uint16_t clut,bool textured,bool raw,bool semi,bool dither);
 bool polyline_active=false,polyline_color_pending=false;
 unsigned polyline_opcode=0;
 uint32_t polyline_color=0;
 Vertex polyline_vertex{};
 void render_line(Vertex a,Vertex b,bool semi);
 void line_packet();
 void polyline_word(uint32_t word);
 void polygon_packet();
 void rectangle_packet();
 unsigned read_x=0,read_y=0,read_w=0,read_h=0,read_index=0;
 uint32_t read_latch=0;
 uint32_t read_gp0();
 unsigned read_remaining()const{return read_w?read_w*read_h-read_index:0;}
 uint32_t draw_mode=0,texture_window=0;
 bool allow_texture_y512=false; // GP1(09h), retail 1 MiB VRAM has no second chip.
 std::array<uint32_t,4> display{};
 bool display_configured=false;
 bool horizontal_range_set=false,vertical_range_set=false;
	unsigned hblank_start=608,hblank_end=3168;
 // Approximate video timing: one core instruction tick = one CPU clock.
 unsigned video_fraction=0,video_dot=0,video_line=0;
 bool video_field=false,video_vblank=true;
 uint64_t video_frames=0,vblank_events=0;
 void update_video_status();
	void update_hblank_range();
 unsigned pixel_fraction=0,timer_dots=0;
 bool video_hblank=true,timer_hblank_rise=false;
 uint64_t display_revision=0;
 // Fast path inline: no timer needs video signals and the scanline does not end, so nothing else changes.
 inline bool tick_video(unsigned timer_sources=0){
  timer_dots=0;timer_hblank_rise=false;
  unsigned elapsed=1,fraction=video_fraction+4;
  if(fraction>=7){fraction-=7;elapsed=2;}
  video_fraction=fraction;video_dot+=elapsed;
  if(!timer_sources&&video_dot<((display[3]&8)?3406u:3413u))return false;
  return tick_video_event(timer_sources,elapsed);
 }
 bool tick_video_event(unsigned timer_sources,unsigned elapsed);
 // Number of consecutive tick_video(timer_sources) calls that only advance the fractional video clock
 // (no scanline wrap, no HBlank edge, no dot-clock timer input). 0 means: use tick_video.
 unsigned video_quiet_ticks(unsigned timer_sources)const;
 void video_advance_quiet(unsigned ticks);
 int left=0,top=0,right=0,bottom=0,offset_x=0,offset_y=0;
 bool force_mask=false,check_mask=false;
 void triangle(uint32_t color,uint32_t a,uint32_t b,uint32_t c);
 void shaded_triangle(uint32_t c0,uint32_t a,uint32_t c1,uint32_t b,uint32_t c2,uint32_t c);
 // Inline: called once per rasterized pixel from gpu_render.cpp, a cross-TU call there is measurable.
 inline void pixel(unsigned index,uint16_t value){
  if(check_mask&&(vram[index]&0x8000))return;
  vram[index]=uint16_t(value|(force_mask?0x8000:0));
 }
 uint32_t status=0x14802000;
 unsigned upload_x=0,upload_y=0,upload_w=0,upload_h=0,upload_index=0;
 void gp0(uint32_t word);
 void gp1(uint32_t word);
 void reset();
   static uint32_t rgb555_to_rgb888(uint16_t pixel);
 uint32_t rgb(unsigned x,unsigned y) const;
};
unsigned install_texture_demo(struct Bus& bus);
unsigned install_polygon_demo(struct Bus& bus);
unsigned install_gpu_demo(struct Bus& bus);
}
