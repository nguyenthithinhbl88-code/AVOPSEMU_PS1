# V55 — khóa máy FIFO và kết quả đo tranh chấp Audio/UI/Runner

## Thay đổi
- Thêm `src/machine_mutex.hpp`: `ps1::MachineMutex`, khóa vé FIFO (ngủ trên condition_variable, không quay vòng). Dùng được với `std::lock_guard`/`std::unique_lock`.
- Đổi kiểu khóa máy từ `std::mutex` sang `ps1::MachineMutex` ở: `Runner`, `AudioOutput`, `winmain.cpp`, `capi.cpp`, `tests/runner_tests.cpp`, `tests/cop2_tests.cpp`.
- SPU vẫn nằm trong trạng thái máy; không đổi batch 2048, clock SPU, DMA hay timing âm thanh.
- Thêm: `tests/machine_mutex_tests.cpp`, `tools/lock_contention_probe.cpp`, `tools/runner_batch_probe.cpp`, `tools/slow_step_probe.cpp`.

## Cách đo (BIOS SCPH1001, g++ -O2, Linux 1 vCPU — KHÔNG phải Windows)
Probe chạy Runner thật + thread giả lập Audio (4 ms, lock→swap spu.audio) + thread giả lập UI (16 ms, giữ khóa 200 µs).

| 3 lượt xen kẽ, unpaced 8 s | std::mutex | MachineMutex |
|---|---:|---:|
| Runner MIPS | 25.9 / 26.1 / 26.4 | 25.2 / 25.8 / 25.9 |
| Audio wait (ms/s) | 105.5 / 110.1 / 97.8 | 99.6 / 116.1 / 111.9 |
| UI wait (ms/s) | 38.7 / 40.3 / 41.5 | 32.2 / 49.5 / 46.6 |

Vi benchmark chỉ có khóa (Runner giữ 80 µs rồi khóa lại ngay): throughput như nhau (~12.3k batch/s); thời gian chờ tối đa của Audio **1.2–2.9 ms → 0.07–0.11 ms**.

## Kết luận
- Ở mức emulator đầy đủ trong sandbox này, khóa FIFO **không cải thiện đo được** Audio/UI wait, và Runner chậm khoảng 2%.
- Điều nó chứng minh được: hết hiện tượng barging ở đuôi (vi benchmark).
- Nguyên nhân chính đo được là **batch giữ khóa quá lâu**, không phải thứ tự cấp khóa:
  - Batch bình thường p50 52 µs, p95 101 µs; nhưng 0.5% batch >1 ms (398 batch >4 ms, tối đa 12.6 ms) và chiếm ~27% thời gian Runner (không có tranh chấp).
  - 83% thời gian của các bước chậm nằm ở một lệnh `sw` tại PC 0x80050b7c ghi `0x01000401` vào `0x1F8010A8` (DMA kênh 2/GPU, linked-list). `Bus::run_dma` chạy toàn bộ danh sách và gọi `gpu.gp0()` cho từng từ trong một lệnh CPU, trung bình ~1 ms, tối đa ~4 ms với menu BIOS.
- Chưa kiểm chứng trên Windows: cần build `pslab` và so các bộ đếm Runner/Audio/UI mutex wait trong bảng debug trước/sau.

## Bước tiếp theo đề xuất (chưa làm, thay đổi timing DMA)
Chia DMA linked-list GPU thành các lát theo ngân sách mỗi tick (giữ bit busy của CHCR đến khi xong) hoặc đưa rasterize ra ngoài khóa máy. Cần chạy lại `dma_*` tests và GTA2.
