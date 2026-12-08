# V56 — CPU core: sửa độ chính xác và tối ưu đường nóng

Chỉ sửa `src/core.cpp`. CHƯA biên dịch, chạy hay test (theo yêu cầu). Chưa đo tốc độ.

## Sửa lỗi
1. Ngắt đến đúng lúc PC trỏ vào lệnh GTE: trước đây lệnh chưa chạy mà BIOS lại bỏ qua nó khi quay về.
   Nay lệnh GTE chạy trước, ngắt được nhận ở bước sau.
2. REGIMM (opcode 1) với rt khác 0/1/16/17 không còn báo reserved instruction.

## Tối ưu
- Lệnh tốn 1 clock gọi thẳng tick, bỏ devices_quiet()/quiet_span().
- Đường tắt đọc/ghi word cho scratchpad; ghi word RAM bằng memcpy.
- Ghi byte/halfword vào RAM/scratchpad bỏ qua bước dò thanh ghi DMA.
- Xoá lambda `word` không dùng.

## Nguồn
- https://psx-spx.consoledev.net/cpuspecifications/
- https://problemkaputt.de/psx-spx.htm
- https://github.com/JoakimLarsson/mame/wiki/MAME-0.124u2
