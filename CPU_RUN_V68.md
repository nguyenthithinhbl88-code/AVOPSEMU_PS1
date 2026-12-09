# V68 — đường `Cpu::run(n)` (gộp tick thiết bị)

Trạng thái: CHƯA chạy test, CHƯA đo, giao diện Qt CHƯA biên dịch. Đã kiểm tra cú pháp bằng `g++ -fsyntax-only` cho
`core.cpp`, `runner.cpp`, test và tool mới.

## Vấn đề
V67 ghi rõ: chi phí còn lại chủ yếu là tick thiết bị sau MỖI lệnh (~35%), và muốn gộp tick cần một API `run(n)`.

## Thiết kế
`uint64_t Cpu::run(uint64_t max_instructions)` chạy tối đa n lệnh và cho trạng thái giống hệt n lần `step()`.

1. Lệnh đầu tiên của mỗi lần `run()` luôn chạy chính xác (`step_impl<false,false>`), để đồng bộ việc lấy mẫu đường IRQ.
2. Nếu `Bus::devices_quiet()` và `Bus::quiet_span()` >= 32 thì vào **pha trì hoãn**: mỗi lệnh chỉ cộng `1 + wait states` vào
   `deferred_ticks` thay vì gọi `tick_impl`. Pha dừng khi `deferred_ticks + 7 > span` (7 = chi phí lệnh dài nhất).
   Trong phạm vi span không có cờ timer, IRQ, scanline hay mẫu SPU nào có thể xảy ra, nên kiểm tra IRQ đầu mỗi lệnh thấy đúng
   thứ nó sẽ thấy khi tick từng lệnh.
3. Trước mọi thứ có thể quan sát hoặc đánh thức thiết bị, `sync_devices()` xả `deferred_ticks` bằng `Bus::tick_timers_batch`
   (đã có test tương đương), rồi lệnh đó tick chính xác như cũ và pha kết thúc. Các trường hợp đó là:
   - load/store ngoài RAM, scratchpad (và BIOS cho load): MMIO, KSEG2 (cache control), vùng không hỗ trợ;
   - store gần byte RAM theo dõi `0x1f0066` (chẩn đoán ghi `cd.clocks`);
   - fetch lệnh ngoài RAM/BIOS.
4. Nếu thiết bị không yên (CD/DMA/SIO/chopping), span < 32, profiler hoặc debugger đang bật, hoặc tắt `fast_run_enabled`,
   `run()` rơi về `step()`/lệnh chính xác (8 lệnh rồi kiểm tra lại). Không có đường nào kém chính xác hơn trước.
5. `Runner` gọi `cpu.run(2048)` mỗi lần giữ khóa (cùng kích thước lô cũ, nên công bằng khóa MachineMutex không đổi).
   `run()` dừng ngay sau BIOS SystemError hoặc debugger break, và xả tick còn nợ trước khi trả về hoặc khi có exception.

## Nguồn tham khảo kỹ thuật
- NESdev "Catch-up": chạy thành phần khó đoán nhất tới điểm đồng bộ kế tiếp, các thành phần khác bắt kịp khi bị chạm; kết quả phải
  như thể chạy từng chu kỳ. https://www.nesdev.org/wiki/Catch-up
- DuckStation: vòng lặp CPU chỉ tăng `m_pending_ticks` và so với `m_downcount`.
  https://git.morozoff.pro/aiden/duckstation/commit/eeea5125f78ea43a40073378903ddf3a83ddf53f
- Mednafen PSX timer: thiết bị cập nhật lười theo timestamp khi đọc/ghi thanh ghi và tính mốc sự kiện kế tiếp.
  https://rust-digger.code-maven.com/src/apollo-hyper-libretro-core-beetle-ngb-0.1.0/beetle-psx-libretro/mednafen/psx/timer.cpp
- psx-spx (Memory Control): mô hình thời gian truy cập vùng nhớ.
  https://forge.chapril.org/ABelliqueux/psx-spx.github.io/src/branch/master/docs/memorycontrol.md

## File đổi
- `src/core.hpp`, `src/core.cpp`: `Cpu::run`, `flush_deferred_ticks`, `step_impl<Profile,Defer>`, `run_stats`, `fast_run_enabled`.
- `src/runner.cpp`: dùng `cpu.run(2048)`.
- `src/frontend_settings.*`: tùy chọn `[CPU] FastRun` (mặc định bật), `restore_cpu_defaults` khôi phục.
- `qt/main.cpp`: ô "CPU run nhanh" trong Cài đặt > Giả lập; dòng thống kê trong Performance.
- Mới: `tests/cpu_run_equivalence_tests.cpp`, `tools/cpu_run_benchmark.cpp`, mục tương ứng trong `CMakeLists.txt`.

## Cần làm trên máy bạn
1. Build và chạy `cpu_run_equivalence_tests` (6000 chương trình ngẫu nhiên, so toàn bộ trạng thái CPU, timer, GPU, IRQ, write-watch).
2. Chạy `ps1_cpu_run_benchmark` để xem tăng tốc và checksum khớp.
3. Build `avopsemu_qt`, chơi cùng cảnh GTA 2 như V66/V67, so FPS khi bật/tắt "CPU run nhanh". Nếu có khác biệt, tắt ô đó rồi gửi log.
