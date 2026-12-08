# V60 — Library, cửa sổ giả lập riêng, dashboard

Trạng thái: giao diện Qt CHƯA biên dịch/chạy. Test lõi trên Linux g++: 54 đạt, 0 lỗi, 4 không build được trên Linux, 4 test C ABI chưa chạy.
Chưa mang sang: chế độ rạp, chụp tự động vào AppData, màn hình chào.

Cần kiểm tra trên Windows:
1. Mở app: vào Library, không có cửa sổ game.
2. Chọn game: không tự chạy.
3. Run: mở cửa sổ giả lập.
4. Stop/đóng: quay về Library.
5. Performance cập nhật mỗi giây khi đang chạy.
6. Settings lưu vào settings.ini cũ.

## V61
Thông số trên màn hình game, bật/tắt bằng ô trong Cài đặt > Giao diện. Chỉ sửa qt/main.cpp. Chưa biên dịch.

## V63
Thêm nút "Chạy BIOS (không đĩa)" trong Library. Chỉ sửa qt/main.cpp. Chưa biên dịch.
