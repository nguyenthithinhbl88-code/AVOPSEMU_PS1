# V57 — tối ưu Gpu::tick_video()

Chỉ sửa `src/gpu_video.cpp` (giữ các thay đổi V56). CHƯA biên dịch, chạy, test hay đo tốc độ.

- Thoát sớm khi không timer nào cần tín hiệu video và chưa hết dòng quét.
- Tỉ lệ 11/7 tính bằng một phép so sánh thay cho chia/lấy dư.
- Dot clock dùng vòng trừ thay cho phép chia lúc chạy.
- Không đổi timing: 3413/3406 xung mỗi dòng, 263/314 dòng, bộ chia 10/8/7/5/4.

Nguồn: https://problemkaputt.de/psxspx-gpu-timings.htm
Đề xuất khác chưa áp dụng (3412.5 NTSC / 3405 PAL): https://github.com/psx-spx/psx-spx.github.io/pull/137
