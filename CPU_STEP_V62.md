# V62 — tối ưu Cpu::step

- MinGW GCC < 16: bỏ truy cập thread_local mỗi lệnh (src/cpu_crash_context.hpp). Chưa biên dịch bằng MinGW, chưa đo.
- Tùy chọn -DAVOPSEMU_PGO=GENERATE/USE trong CMakeLists.txt.
- Đo trên Linux, benchmark tổng hợp: 47.1 -> 53.9 MIPS khi dùng PGO (huấn luyện trên chính benchmark đó).
