# Reg_Money — Nhận diện tiền VND trên gậy hỗ trợ người khiếm thị

Phần firmware chạy trên **Freenove ESP32-S3** (camera OV2640 tích hợp), dùng model **Object Detection (FOMO)** train trên [Edge Impulse](https://studio.edgeimpulse.com).

Các mệnh giá hiện tại: 1k, 2k, 5k, 10k, 20k, 50k, 100k (label dạng `001000`, `010000`, ...).

## Cấu trúc thư mục

```
firmware/
  collect_images/      Thu thập ảnh qua WiFi (đưa lên Edge Impulse)
  currency_detector/   Chạy inference trên board
hardware/
  pins.h               GPIO camera + LED SOS
libraries/
  gay_nguoi_mu_vnd_inferencing/   Library export từ Edge Impulse
docs/
  THIET_KE_PCB.md      Ghi chú thiết kế PCB (Altium)
mo_ta_ket_noi_chan_PCB.txt
scripts/
  install_arduino_deps.ps1
```

## Phần cứng

| Thành phần | Ghi chú |
|------------|---------|
| Board | Freenove ESP32-S3 N16R8 (16MB Flash, 8MB PSRAM) |
| Camera | OV2640 trên board, không phải ESP32-CAM AI Thinker |
| LED báo | GPIO14 (`PIN_LED_SOS`) |
| Nút reset mềm | GPIO0 (BOOT) |

Cấu hình Arduino IDE (đã ghim trong `sketch.yaml`):

- Board: **ESP32S3 Dev Module**
- PSRAM: **OPI PSRAM**
- Flash: **16MB**
- Partition: **Huge APP**
- ESP32 core: **3.3.10** (tránh 2.0.17 lỗi `ZigbeeMode`)

## 1. Thu thập ảnh

1. Mở `firmware/collect_images/collect_images.ino`
2. Sửa `WIFI_SSID` và `WIFI_PASS` (mạng 2.4GHz)
3. Nạp code, mở Serial 115200 để xem IP
4. Vào IP trên trình duyệt, chụp từng mệnh giá (nên ≥50 ảnh/class)
5. Upload ảnh lên Edge Impulse, gán bounding box quanh tờ tiền

**Nạp qua cổng UART trái** (khi cổng USB phải không dùng được): giữ BOOT → RESET → Upload → thả BOOT khi thấy `Connecting...`

## 2. Train trên Edge Impulse

Impulse gợi ý:

- Image 96×96, resize Squash
- Processing: Grayscale
- Learning block: Object Detection (FOMO)

Deploy → **Arduino library** → TensorFlow Lite int8. Giải nén vào `libraries/gay_nguoi_mu_vnd_inferencing/` (ghi đè bản cũ nếu train lại).

## 3. Chạy nhận diện

1. Mở `firmware/currency_detector/currency_detector.ino`
2. Nạp lên board
3. Serial Monitor 115200 — đưa tờ tiền trước camera

Khi detect được, Serial in mệnh giá và LED GPIO14 sáng.

### Lỗi hay gặp

| Triệu chứng | Cách xử lý |
|-------------|------------|
| `AllocateTensors() failed` | Tăng `tflite_learn_*_arena_size` trong `libraries/.../tflite-model/` lên ~400KB (ESP32-S3 + ESP-NN cần nhiều RAM hơn) |
| Không tìm thấy library | Mở project từ thư mục gốc, library nằm trong `libraries/` |
| Compile lỗi đường dẫn dài | Clone về ổ `C:\` hoặc dùng junction ngắn |
| PSRAM not found | Bật OPI PSRAM trong Tools |

## Ghi chú model

Model trong repo train với dataset còn ít, F1 chưa cao — dùng được để test pipeline phần cứng. Muốn chính xác hơn thì thu thêm ảnh (nhiều góc, ánh sáng khác nhau) rồi train lại.

## Tài liệu thêm

- [CircuitDigest — ESP32-CAM currency recognition](https://circuitdigest.com/microcontroller-projects/esp32-cam-currency-recognition-using-edge-impulse) (tham khảo quy trình Edge Impulse)
- `docs/THIET_KE_PCB.md` — sơ đồ chân, layout PCB gậy
- `mo_ta_ket_noi_chan_PCB.txt` — pin mapping nhanh
