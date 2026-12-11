# JIT v6: LW, SW và load delay

## Thay đổi
- Block x86-64 nhận thêm LW, SW (RAM và scratchpad). Delay slot của nhánh vẫn chỉ nhận lệnh ALU.
- Load delay: giá trị LW nằm ở r10d, ghi vào thanh ghi sau khi lệnh kế đã đọc toán hạng; hai load liên tiếp
  cùng thanh ghi thì load đầu bị hủy. Load đang chờ được mang vào và ra khỏi block.
- Thoát block trước khi đổi trạng thái (chuyển cho interpreter): địa chỉ lệch, MMIO/BIOS, SW khi cache isolation,
  SW gần watched byte, SW ghi vào chính block đang chạy.
- Tick: +6 cho mỗi LW từ RAM; block chỉ chạy khi trường hợp xấu nhất vẫn nằm trong cửa sổ quiet.

## Chưa làm
- LB/LBU/LH/LHU/SB/SH, LWL/LWR/SWL/SWR; LW/SW trong delay slot của nhánh.
- Bộ nhớ mã vẫn 1 MiB; khối nhiều SW sinh mã lớn (32 SW khoảng 7 KB) nên cache đầy nhanh hơn trước.

## Kiểm chứng
Chỉ trên Linux x86-64, g++ 13. Chưa build bằng MinGW/MSVC, chưa chạy BIOS hay game thật.
