# Chạy AVOPSEMU PS1 bằng CLI trong GitHub Codespaces (bản tối ưu)

Mọi thứ đi qua một lệnh duy nhất: `tools/codespaces.sh`.

```bash
tools/codespaces.sh build   # Ninja + ccache, chỉ build ps1_lab (~20 giây trên 1 core)
tools/codespaces.sh pgo     # tuỳ chọn: build PGO, nhanh hơn thêm ~5-10%
tools/codespaces.sh run --exe examples/catch_stars.exe --steps 100000000 --stats on
tools/codespaces.sh run --bios examples/boot_test_rom.bin --disc examples/catch_stars.cue --steps 100000000 --stats on
tools/codespaces.sh bench   # in MIPS của 3 ví dụ (tốt nhất trong 3 lần)
tools/codespaces.sh clean
```

`run` tự chọn bản nhanh nhất đang có: `build/pgo` rồi `build/codespaces`.

## Vì sao cấu hình như vậy (đã đo)

| Quyết định | Lý do |
|---|---|
| Giữ máy 2-core | Build `ps1_lab` chỉ khoảng 20 giây ngay cả trên 1 core, nên máy lớn hơn không đáng. Gói Free có 120 core-giờ/tháng: 2-core dùng được 60 giờ, 4-core chỉ 30 giờ. |
| `onCreateCommand` + `updateContentCommand` thay cho `postCreateCommand` | Prebuild của Codespaces chạy hai lệnh này nhưng không chạy `postCreateCommand`, nên build sẽ nằm sẵn trong prebuild. |
| Chỉ build target `ps1_lab` | Bỏ qua hơn 60 file test/tool khi không cần. Chạy test riêng: `cmake --build build/codespaces -j && ctest --test-dir build/codespaces`. |
| Giữ `--jit off` (mặc định) | JIT chậm hơn: khoảng 125 MIPS so với khoảng 197 MIPS trên `dma_polygon.exe`. |
| Không thêm `-march=native` | Prebuild có thể build trên CPU khác máy chạy thật, gây lỗi lệnh không hợp lệ. Đo thử `-march=x86-64-v3`, `-march=native` và LTO đều không cho kết quả tốt hơn rõ rệt (nằm trong nhiễu). CMake đã bật LTO sẵn. |
| PGO là tuỳ chọn | Cho kết quả tốt nhất trong các thử nghiệm, nhưng cần build hai lần. |

## Số đo (sandbox 1 core, MIPS trung vị 7 lần, nhiễu khoảng ±10%)

| Biến thể | catch_stars.exe | dma_polygon.exe |
|---|---|---|
| Mặc định (-O3) | 52 | 190 |
| LTO | 52 | 185 |
| x86-64-v3 | 55 | 198 |
| PGO | 58 | 205 |

## Chạy không giới hạn và ghi WAV dài

```bash
# Chạy 10 phút rồi dừng êm: WAV được chốt header, ảnh capture cuối được lưu, --stats được in.
timeout --signal=INT 600 tools/codespaces.sh run --exe examples/catch_stars.exe --steps unlimited --stats on --wav out.wav --capture out
```

- Dùng `timeout --signal=INT` (hoặc Ctrl+C) để dừng. Nếu để `timeout` gửi SIGKILL thì file WAV sẽ không được chốt header.
- Khi không có `--wav` hoặc `--capture-every-instructions`, vòng chạy chia lô 4.194.304 lệnh (khoảng 20–80 ms) để kịp nhận tín hiệu dừng. Đã so từng byte với bản cũ: stdout, VRAM, ảnh capture và WAV giống hệt (chỉ trường đo thời gian host khác).
- Một file WAV không quá 4 GiB (giới hạn RIFF), tương đương khoảng 6,8 giờ âm thanh giả lập, tức khoảng 8,2e11 lệnh. Khi đầy, `--wav out.wav` tự chuyển sang `out-2.wav`, `out-3.wav`... mà không cắt giữa một khung stereo. File dưới giới hạn giống hệt bản cũ.
- Ghi WAV nhanh hơn khoảng 4,6 lần khi đo riêng (785 so với 171 MB/s). Ngoài thực tế âm thanh chỉ là 176 KB mỗi giây giả lập nên MIPS tổng gần như không đổi.
- Chạy `timeout` trong Codespaces vẫn tính giờ máy. Nhớ đặt giới hạn thời gian khi dùng `unlimited`.

## Tuỳ chọn của `ps1_lab`

| Tuỳ chọn | Mặc định | Ý nghĩa |
|---|---|---|
| `--fast-run on\|off` | `on` | `on`: chạy theo lô bằng `Cpu::run()`. `off`: từng lệnh một, dùng để đối chiếu. |
| `--jit on\|off` | `off` | Bật JIT x86-64 trong `run_fast`. Hiện chậm hơn nên mặc định tắt. |
| `--stats on\|off` | `off` | In ra stderr: số lệnh, thời gian, MIPS và thống kê `run_stats`. |
| `--steps N\|unlimited` | `1000000` | Số lệnh tối đa. Không còn trần 1 tỷ. `unlimited` chạy đến khi nhận Ctrl+C hoặc SIGTERM. `0` vẫn nghĩa là không chạy lệnh nào. |

Khi dùng `--wav` hoặc `--capture-every-instructions`, mỗi lô dừng đúng ở mốc 4096 lệnh và mốc capture, nên WAV, ảnh capture và trạng thái máy giống hệt khi chạy từng lệnh.
