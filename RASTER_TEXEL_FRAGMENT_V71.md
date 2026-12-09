# V71 — tối ưu texel / fragment trong rasterizer (kết quả điểm ảnh giữ nguyên từng bit)

## Tra cứu
- Rasterizer phần mềm: dùng edge function tăng dần, bỏ chia theo điểm ảnh (Pineda), tính trước hằng số cho cả tam giác
  (Columbia 3D Hardware Rasterizer; UMD "Rasterization": integer + incremental + SIMD).
- PS1: texture 4/8/15-bit, texture window và CLUT là hằng số trong một primitive; Mednafen/Beetle còn có texture cache nhỏ
  (libretro "Vulkan PSX renderer"; gist "PS1 GPU texture pipeline").

## Thay đổi trong `src/gpu_render.cpp` (chỉ đường tam giác có texture + `Gpu::fragment`)
1. `TexSampler`: gom toàn bộ phép tính texture window / texture page / CLUT một lần cho mỗi tam giác. Vẫn đọc VRAM trực tiếp
   cho từng texel nên hiệu ứng đọc-ghi chồng (feedback framebuffer/palette) không đổi.
2. `clip_edge`: thay vì thử 3 điều kiện cho MỌI điểm trong bounding box, giải ra khoảng x nằm trong tam giác của từng dòng
   (số học nguyên, tính cả quy tắc cạnh bao gồm `w==0`). Bỏ qua phần bounding box nằm ngoài tam giác.
3. `DivStep`: u, v và màu Gouraud trước đây chia 64-bit `numerator/area` ở mỗi điểm ảnh. Giờ giữ thương và dư, mỗi điểm chỉ cộng
   và so sánh; chia đúng 1 lần cho mỗi thuộc tính ở mỗi dòng. Kết quả bằng floor(n/area) với n >= 0 nên giống hệt.
4. Đường `raw && !semi` ghi thẳng `pixel()` (bỏ qua nếu texel bằng 0), cùng ý nghĩa với `fragment()` trước đây.
5. `Gpu::fragment`: bỏ vòng lặp theo kênh, nhân texel x màu bằng dịch bit (giá trị không âm), bỏ cận dưới của `clamp` khi không dither.

## Giữ bản cũ để đối chiếu
Biên dịch với `-DAVOPSEMU_TEXTURED_TRIANGLE_REFERENCE` để dùng lại hàm cũ (theo từng điểm ảnh, có chia). So sánh VRAM giữa hai bản.

## Trạng thái kiểm chứng
Chỉ chạy `g++ -fsyntax-only -Wall -Wextra` cho cả hai biến thể. KHÔNG chạy test hay đo tốc độ (theo yêu cầu cấm chạy test).
Chưa có số liệu tăng tốc; cần đo trên máy bằng dòng "GPU raster" trong bảng Performance.
