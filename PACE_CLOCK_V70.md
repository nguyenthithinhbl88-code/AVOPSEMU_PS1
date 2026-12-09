# V70 — khóa tốc độ theo xung máy PS1 (không phụ thuộc Hz màn hình)

## Triệu chứng
BIOS/game chạy quá nhanh, người dùng thấy rõ trên màn hình 110 Hz / 120 Hz.

## Tra cứu (chuẩn PS1)
- CPU R3000A: 33,8688 MHz. Xung video = CPU x 11/7; NTSC ~59,94 Hz (GPU 53,693175 MHz), PAL 50 Hz (53,203425 MHz).
  Nguồn: consolemods.org/wiki/PS1:Video_Output_Notes ; Wikipedia "PlayStation technical specifications".
- Tốc độ game phải theo xung máy này, không được theo tần số quét màn hình máy chủ.

## Nguyên nhân tìm thấy trong mã
`Runner` canh tốc độ bằng SỐ LỆNH đã chạy (`clocks+=executed`, rồi chia 33.868.800), trong khi máy mô phỏng tiến theo
`Bus::cd.clocks` — mỗi lệnh đọc RAM tốn thêm 6 chu kỳ chờ (`main_ram_read_wait_cycles`). Vì vậy 1 giây thực chạy nhiều hơn
33,87 triệu xung máy: VBlank, timer, SPU, CD đều nhanh hơn 1x. Đây là lỗi lệch tốc độ máy, không do Hz màn hình quyết định;
màn hình 110/120 Hz chỉ làm lỗi dễ thấy hơn so với 60 Hz.

## Sửa
- `Runner::start(bool paced=true,bool device_clock=true)`: khi `device_clock` bật, đích thời gian = (cd.clocks - mốc đầu) / 33.868.800 s.
  Tắt thì giữ cách đếm lệnh cũ.
- Tùy chọn mới `Preferences::pace_device_clock` (mặc định BẬT), khóa INI `Hardware/PaceByDeviceClock`.
- Win32 Settings > Hardware/Pacing: ô "Pace on emulated PS1 clock". Qt: trang "Giả lập". Đổi lúc đang chạy sẽ khởi động lại Runner.
- `capi.cpp` dùng giá trị mặc định (bật).

## Trạng thái kiểm chứng
Chỉ biên dịch thử cú pháp `runner.cpp` (`g++ -fsyntax-only`). KHÔNG chạy test và chưa build Win32/Qt (theo yêu cầu cấm chạy test).
Cần đo trên máy: hàng "Tốc độ so với PS1" ở Performance phải ~100 %.
