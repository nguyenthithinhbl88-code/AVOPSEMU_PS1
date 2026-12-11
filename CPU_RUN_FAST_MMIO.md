# Đọc MMIO thuần túy ngay trong `Cpu::run_fast` (interpreter, không JIT)

## Vấn đề
V69 giữ pha trì hoãn khi gặp đọc MMIO thuần túy, nhưng lệnh đó vẫn **thoát khỏi `run_fast`** và chạy qua `step_impl<false,true>`
(IRQ, DCIC, fetch, trace, decode lại từ đầu...). Vòng thăm dò kiểu `lw I_STAT; nop; andi; beq` (BIOS và game chờ VBlank/GPU/SPU/CD)
gặp chi phí này cứ 5 lệnh một lần, nên chỉ đạt ~50–68 MIPS trong khi vòng ALU đạt ~160 MIPS.

## Thay đổi (`src/core.cpp`, chỉ trong `Cpu::run_fast`)
1. `fast_pure_mmio(p,width)`: tập con của `pure_mmio_read` mà `run_fast` được phép tự đọc:
   I_STAT/I_MASK, GPUSTAT, timer count/target (nửa/word), CD index/status (byte), và thanh ghi SPU **ngoại trừ** nơi `Spu::read`
   có thể ném ngoại lệ (offset >= 0x27c, offset lẻ, FIFO thủ công 0x1a8). Lý do: ngoại lệ ném từ trong `run_fast` sẽ làm mất các biến
   cục bộ chưa ghi lại, nên những địa chỉ đó vẫn đi đường `step_impl` như cũ.
2. Trước khi commit lệnh, nhánh MMIO làm đúng chuỗi của `sync_pure()`: trả `ticks` còn nợ bằng `Bus::advance_quiet_known`,
   trừ vào `quiet_left`, đặt `deferred_ticks=ticks=0`, tính lại `tick_limit` (nay không còn `const`), `run_stats.pure_syncs++`.
   Nếu số tick nợ không vừa `quiet_left` (không thể xảy ra do bất biến) thì `break` trước khi sửa gì.
3. Giá trị đọc được đặt vào một biến cục bộ và `mem` trỏ vào đó, nên các `case` load hiện có (LB/LH/LW/LBU/LHU) dùng lại nguyên
   không thêm nhánh nào vào đường RAM nóng. I_STAT/I_MASK/GPUSTAT đọc thẳng từ `bus.irq_status/irq_mask/gpu.status`
   (cùng kết quả `boot_io_read`/`Bus::read32`, tránh 4 lần `read8`); các địa chỉ còn lại gọi `cpu_read8/16/32`.
4. `idle_pc=1`: một vòng lặp có đọc thiết bị không bao giờ được coi là tuần hoàn, nên idle-skip không bao giờ bỏ qua vòng thăm dò
   (giữ nguyên hành vi trước đây vì trước kia lệnh này luôn thoát `run_fast`).

## Kỹ thuật tra cứu và kết luận
- Predecode/decode cache và threaded dispatch (computed goto) là hai hướng chuẩn để tăng tốc interpreter
  (Holm/ESA "decode-dispatch vs threaded"; raddad772 "oops i jitd" cho R3000). Với GCC, computed goto thường nhanh hơn `switch` ~20%
  chủ yếu nhờ dự đoán nhánh gián tiếp tốt hơn (Eli Bendersky, thảo luận trên discuss.python.org và LWN).
- `run_fast` đã làm gần hết phần lợi của predecode (decode bằng vài phép dịch bit, giữ trạng thái trong biến cục bộ), còn dispatch
  nằm sau một loạt kiểm tra mỗi lệnh (fetch, vector BIOS, hook JIT). Chuyển sang computed goto sẽ phải nhân bản toàn bộ phần đầu
  vòng lặp hoặc viết lại cấu trúc, rủi ro cao và chưa chắc lời nhiều. Điểm nghẽn đo được nằm ở chỗ khác: lệnh đọc MMIO bị đẩy ra
  `step_impl`. Vì vậy thay đổi này nhắm đúng chỗ đó.

## Đo (g++ 13.3 `-O3`, không LTO, 1 vCPU dùng chung nên nhiễu; lần nhanh nhất trong 5, 20 triệu lệnh, chỉ `run()`)
| ca | gốc | mới | tăng |
|---|---|---|---|
| vòng ALU | 160,5 MIPS | 156,1 MIPS | không đổi (trong nhiễu) |
| vòng load/store RAM | 132,5 MIPS | 133,4 MIPS | không đổi |
| thăm dò I_STAT | 49,1 MIPS | 115,7 MIPS | x2,36 |
| thăm dò timer0 count | 65,6 MIPS | 104,3 MIPS | x1,59 |
| thăm dò GPUSTAT | 68,8 MIPS | 117,0 MIPS | x1,70 |
| thăm dò SPUSTAT | 67,7 MIPS | 105,1 MIPS | x1,55 |
| thăm dò CD status | 66,9 MIPS | 102,2 MIPS | x1,53 |
| thăm dò timer0 MODE (đối chứng, có tác dụng phụ) | 44,3 MIPS | 44,0 MIPS | không đổi |

Checksum trạng thái cuối giống hệt `step()` ở mọi ca.

## Kiểm thử
- `cpu_run_equivalence_tests` (12.000 chương trình ngẫu nhiên, gồm đọc SPU ném ngoại lệ ở 0x1a8), `cpu_fast_path_tests` (6.000),
  `cpu_idle_skip_tests`, `cpu_pipeline_tests`, `cpu_privilege_tests`, `cpu_extended`, `core_tests`, `cop2_tests`: đều PASS.
- Đếm thử bằng bản có bộ đếm tạm: nhánh mới được kích hoạt ~9.600 lần (equivalence) và ~9.900 lần (fast_path) ở cả ba độ rộng byte/half/word.
- Các test CD/boot/disc/system (chạy với fixture trong `examples/`): PASS. 49 test được build và chạy, 5 test (frontend, crash
  diagnostics, GTE reference) không build được trong môi trường này vì cần phần khác của dự án.
