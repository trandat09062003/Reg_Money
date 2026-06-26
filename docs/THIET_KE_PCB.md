# Thiết kế PCB gậy hỗ trợ người khiếm thị

Tài liệu chi tiết net label, layout 1 lớp Altium nằm trong file gốc của nhóm. Repo giữ bản tóm tắt + pin mapping dùng cho firmware.

## File liên quan

- `mo_ta_ket_noi_chan_PCB.txt` — bảng nối chân ESP32-S3, SIM, GPS, SR04, DAC, LED
- `hardware/pins.h` — chân camera OV2640 + GPIO dùng trong code Arduino

## Lưu ý chân camera (Freenove ESP32-S3)

Các GPIO sau đã gắn camera trên board, **không** dùng cho ngoại vi khác:

GPIO 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 15, 16, 17, 18 (data + sync + I2C camera)

Chân firmware đang dùng:

| Chức năng | GPIO |
|-----------|------|
| Nút BOOT / reset mềm | 0 |
| LED SOS | 14 |

## Khối chức năng trên PCB gậy

1. ESP32-S3 N16R8 (camera tích hợp)
2. Module SIM (UART 45/46)
3. GPS NEO-6M / ATGM336H (39/40)
4. SR04T siêu âm (1/2, có phân áp Echo)
5. MAX98357A I2S + loa
6. Đo pin qua ADC GPIO3
7. Nguồn ST6845 / pin 18650

Chi tiết từng header, trở, tụ xem `mo_ta_ket_noi_chan_PCB.txt`.
