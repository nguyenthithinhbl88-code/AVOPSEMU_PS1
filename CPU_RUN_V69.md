# V69 — đọc MMIO không tác dụng phụ không còn kết thúc pha trì hoãn của `Cpu::run`

## Vấn đề
V68 coi MỌI truy cập MMIO là điểm đồng bộ: xả tick còn nợ, rồi **kết thúc pha**. Vòng ngoài của `run()` sau đó phải gọi lại
`Bus::devices_quiet()` + `Bus::quiet_span()` (còn `flush` thì gọi thêm một lần nữa bên trong `tick_timers_batch`) trước khi mở
pha mới. Vòng thăm dò kiểu `lw I_STAT; nop; andi; beq` (BIOS, game chờ VBlank/GPU/SPU) gặp đúng chi phí này MỖI vòng lặp:
đo trên bản V68 là ~3,79 triệu pha cho 20 triệu lệnh, nên `run()` gần như không nhanh hơn `step()` (x0,96–x1,2).

## Thay đổi
1. `pure_mmio_load(op,address)` (`core.cpp`) phân loại một lệnh load theo (opcode, độ rộng, địa chỉ vật lý). Chỉ các đọc
   **không tác dụng phụ** được tính là thuần túy:
   - I_STAT / I_MASK (`0x1f801070..77`), GPUSTAT (`0x1f801814..17`), mọi độ rộng;
   - thanh ghi **count** và **target** của timer (halfword/word); KHÔNG gồm thanh ghi **mode** vì đọc nó xóa bit 11/12;
   - thanh ghi SPU (`0x1f801c00..e7f`, `Spu::read` là `const`);
   - thanh ghi index/status của CD `0x1f801800` **chỉ khi đọc byte** (đọc rộng hơn lấy thêm byte từ FIFO phản hồi).
   Mọi thứ khác (SIO data, GPUREAD, MDEC, CD cổng 1–3, DMA, ...) vẫn đồng bộ như V68. LH/LW lệch địa chỉ không chạm bus nên
   cũng đi đường cũ.
2. Với load thuần túy, `step_impl<_,true>` gọi `sync_pure()`: xả tick còn nợ (để giá trị đọc đúng từng chu kỳ) bằng
   `Bus::advance_quiet_known(count)` — cùng thân hàm với nhánh gộp của `tick_timers_batch` nhưng **không** tính lại
   `devices_quiet()/quiet_span()` — rồi lệnh kết thúc như lệnh thường (nợ tick của chính nó). Pha **không** kết thúc.
3. Ngân sách yên tĩnh chuyển thành thành viên `Cpu::quiet_left` (số tick còn đảm bảo yên tĩnh, không tính `deferred_ticks`).
   Điều kiện lặp `deferred_ticks <= span-7` thành `deferred_ticks+7 <= quiet_left`, tương đương khi chưa xả. Mỗi lần xả thuần
   túy trừ `count` khỏi `quiet_left`. Nếu `count > quiet_left` (không thể xảy ra do bất biến) thì rơi về `sync_devices()`.
4. `RunStats::pure_syncs` đếm số lần đọc thuần túy giữ nguyên pha (`syncs` giờ chỉ đếm đồng bộ thật sự).

## Vì sao đúng
- Khoảng yên tĩnh tuyến tính: sau k tick yên tĩnh, `quiet_span` mới đúng bằng cũ − k (đã đối chiếu từng thành phần:
  `767−sample_clock`, `video_quiet_ticks` = ⌊(7·limit−F−1)/11⌋ với F tăng 11 mỗi tick, `Timer::quiet_ticks` kể cả chia 8).
  Vì vậy trừ dần là chính xác và không cần tính lại.
- Đọc thuần túy không đổi đầu vào nào của `devices_quiet()/quiet_span()` (không ghi, không pop, không xóa cờ ảnh hưởng span),
  và không đánh thức thiết bị, nên trạng thái "yên tĩnh" còn nguyên.
- Giá trị đọc được vẫn đúng từng chu kỳ vì tick nợ được xả TRƯỚC khi đọc; tick của chính lệnh load được nợ SAU khi đọc,
  giống thứ tự của `step()` (đọc rồi mới tick). Đọc MMIO tốn 1 tick (`main_ram_read_wait_cycles` = 0 ngoài RAM).

## Nguồn tham khảo
- psx-spx, Timers: bit 11/12 của Counter Mode "Reset after Reading"; Counter và Target là thanh ghi thường.
  https://forge.chapril.org/ABelliqueux/psx-spx.github.io/src/commit/9c394320d4f8871db284aec6074b88eb00261404/timers.md
- psx-spx, CDROM I/O ports: `1F801800h` là thanh ghi index/status (bit 2–7 chỉ đọc); dữ liệu bị "tiêu thụ" ở FIFO 1801h/1802h.
  https://forge.chapril.org/ABelliqueux/psx-spx.github.io/src/commit/72f23ccbbd9d8aa82c824a2346e79b6bc7a8b0aa/cdromdrive.md
- Mednafen PSX timer (đọc/ghi thanh ghi mới cập nhật lười): https://rust-digger.code-maven.com/src/apollo-hyper-libretro-core-beetle-ngb-0.1.0/beetle-psx-libretro/mednafen/psx/timer.cpp

## Đo (g++ 13.3 `-O3`, không LTO, 1 vCPU dùng chung nên nhiễu; lấy lần nhanh nhất trong 7, 20 triệu lệnh, chỉ `run()`)
| ca | V68 | V69 | |
|---|---|---|---|
| vòng ALU | 0,1951 s | 0,1954 s | không đổi |
| vòng load/store RAM | 0,2225 s | 0,2225 s | không đổi |
| thăm dò I_STAT | 0,4650 s | 0,2944 s | x1,58 |
| thăm dò timer0 count | 0,3331 s | 0,2303 s | x1,45 |
| thăm dò GPUSTAT | 0,3241 s | 0,2191 s | x1,48 |
| thăm dò SPUSTAT | 0,3599 s | 0,2386 s | x1,51 |
| thăm dò CD status (byte) | 0,3373 s | 0,2380 s | x1,42 |
| thăm dò timer0 MODE (đối chứng, không thuần túy) | 0,3398 s | 0,3380 s | không đổi |

Chỉ số xác định (không nhiễu): số pha của vòng thăm dò 3.793.526 → 40.849 (bằng vòng ALU), số lần đồng bộ 3.788.558 → 0.
Checksum trạng thái cuối giống hệt giữa V68, V69 và `step()` ở mọi ca. Thăm dò I_STAT chậm hơn các ca còn lại vì
`Bus::read32` đọc I_STAT bằng 4 lần `read8` qua `boot_io_read` (chi phí đường bus, ngoài phạm vi thay đổi này).

## Kiểm thử
- `cpu_run_equivalence_tests` mở rộng: 12.000 chương trình, đọc thuần túy ở mọi độ rộng, LWL/LWR, LWC2 (COP2 bật/tắt),
  địa chỉ lệch, đọc SPU làm ném ngoại lệ (0x1a8), đọc CD/SIO/timer mode có tác dụng phụ làm đối chứng, và 1/3 số chương
  trình là vòng thăm dò chạy dài. Trạng thái toàn bộ CPU/timer/GPU/IRQ/SPU/RAM so với `step()` — PASS, cả với V68 lẫn V69.
- Đột biến để chứng minh bài test có "răng": bỏ xả tick trước khi đọc → ĐỎ; không trừ `quiet_left` → ĐỎ; cho phép tràn
  ngân sách 40 tick → ĐỎ.
- Các test khác (core, cpu_*, cop2, timer*, tick_batch, mmio_compat, memory_fastpath, performance_equivalence, dma_*, sio_*,
  spu*, gpu*, runner, video, mdec, host_pad, ...) đều PASS. 8 test báo lỗi (system, cd_*, boot_*) cho đầu ra GIỐNG HỆT trên V68:
  thiếu file CUE/BIOS mẫu trong môi trường này.

## Chưa làm / cần làm trên máy bạn
- Chưa chạy BIOS hoặc game thật (không có BIOS/đĩa ở đây). Hãy chơi lại cảnh GTA 2 như V66–V68, bật/tắt "CPU run nhanh".
- Chưa biên dịch giao diện Qt (không có Qt); `qt/main.cpp` chưa hiển thị `pure_syncs`.
- Chưa dùng LTO/PGO như bản CMake Release, nên số tuyệt đối có thể khác; tỉ lệ A/B dùng cùng cờ cho cả hai bên.
