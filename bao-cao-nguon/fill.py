import pathlib
b=pathlib.Path("body.html").read_text()
w='<figure><img src="wokwi.png" style="width:112mm"><figcaption>Hình 5.1. Toàn mạch trên Wokwi khi đang chạy. Bên trái từ trên xuống: camera, micro, loa</figcaption></figure>\n<figure><img src="map.png" style="width:105mm"><figcaption>Hình 5.2. Màn hình bản đồ đang dẫn đường trên Wokwi</figcaption></figure>'
c="Máy chủ đã gửi được yêu cầu tới Claude và nhận phản hồi báo tài khoản thử nghiệm chưa có số dư. Phần xử lý câu trả lời được kiểm tra bằng dữ liệu mẫu."
pathlib.Path("body_f.html").write_text(b.replace("@@WOKWI@@",w).replace("@@CLAUDE@@",c))
