# Hệ thống điều khiển thang máy 4 tầng: tài liệu phần mềm

Phần mềm chạy trên SoC ARM Cortex-M0 (ZedBoard, xung nhịp 50 MHz), viết bằng C và assembly.

1. [Cấu trúc thư mục](#1-cấu-trúc-thư-mục)
2. [Nội dung từng file](#2-nội-dung-từng-file)
3. [Chương trình hoạt động thế nào](#3-chương-trình-hoạt-động-thế-nào)
4. [Lệnh UART](#4-lệnh-uart)
5. [Biên dịch và nạp](#5-biên-dịch-và-nạp)
6. [Test trên board](#6-test-trên-board)
7. [Lưu ý về phần cứng](#7-lưu-ý-về-phần-cứng)

## 1. Cấu trúc thư mục

```
Software/
├── cm0dsasm.s               Khởi động và bảng vector ngắt (assembly)
├── soc.sct                  Bố trí bộ nhớ cho trình liên kết
├── prj_final_exam.uvprojx   Project Keil
├── Core/                    Lõi: main, hàm ngắt, định nghĩa thanh ghi
├── Drivers/                 Mỗi ngoại vi AHB một driver
├── BSP/                     Gán chân ZedBoard, đọc switch/nút, LED
└── App/                     Logic thang máy, lệnh UART, màn hình OLED
```

Lớp trên chỉ gọi lớp dưới:

```
App  ->  BSP  ->  Drivers  ->  thanh ghi phần cứng (Core/soc.h)
```

`App` cũng gọi thẳng driver UART, OLED và Timer. `elevator.c` và `scheduler.c` không gọi driver nào, tách biệt với phần cứng.

Các thư mục và file `Objects/`, `Listings/`, `RTE/`, `code.hex` do Keil sinh ra.

## 2. Nội dung từng file

Mỗi file `.c` có một file `.h` cùng tên khai báo các hàm cho file khác dùng. Bảng dưới chỉ ghi riêng file `.h` khi nó có nội dung đáng chú ý.

### Thư mục gốc

| File | Nội dung |
|---|---|
| `cm0dsasm.s` | Cấp stack 1 KB, bảng vector ngắt, `Reset_Handler` (gọi `__main` để khởi tạo biến rồi vào `main()`), `HardFault_Handler` (bật toàn bộ LED rồi dừng) |
| `soc.sct` | Chia 16 KB BRAM: 12 KB chương trình, 3 KB biến, 1 KB stack |

### Core/

| File | Nội dung |
|---|---|
| `main.c` | Khởi tạo, sau đó lặp: xử lý từng tick 10 ms, xử lý lệnh UART, ngủ bằng `WFI` đến ngắt tiếp theo |
| `interrupts.c` | Ba hàm ngắt `Timer_ISR`, `UART_ISR`, `Switch_ISR`; mỗi hàm chỉ gọi driver tương ứng |
| `cpu_ops.s`, `cpu_ops.h` | Hàm assembly bật ngắt, tắt ngắt và chờ ngắt (`CPSIE`, `CPSID`, `WFI`) |
| `soc.h` | Địa chỉ ngoại vi, cấu trúc thanh ghi, số hiệu ngắt; phải khớp với RTL |

### Drivers/

| File | Ngoại vi | Nội dung |
|---|---|---|
| `timer.c` | `AHBTIMER`, IRQ0 | Tạo tick 10 ms và đếm số tick chưa xử lý |
| `uart.c` | `AHBUART`, IRQ1 | Nhận bằng ngắt vào bộ đệm 64 byte. Gửi qua bộ đệm 1024 byte, mỗi tick chuyển tối đa 15 byte |
| `gpio.c` | `AHBGPIO` | Đọc switch/nút và ghi LED trên cùng một cổng, đổi chiều bằng thanh ghi `DIR` |
| `oled.c` | `AHBOLED` | Bật màn hình, kiểm tra sẵn sàng, gửi một khung hình 512 byte |

### BSP/

| File | Nội dung |
|---|---|
| `board.h` | Bảng gán bit cho SW0–SW7, 5 nút nhấn và LED0–LED7. **Đổi chân thì sửa ở đây** |
| `inputs.c` | Chống dội 30 ms, cho biết mức hiện tại và các phím vừa được bật. SW0–SW3 chỉ được đọc sau khi có ngắt IRQ3 |
| `leds.c` | Ghi LED, chỉ khi giá trị thay đổi |

### App/

| File | Nội dung |
|---|---|
| `config.h` | Thời gian đi một tầng (2 s), đóng/mở cửa (1 s), giữ cửa (3 s), chu kỳ OLED. **Đổi thông số thì sửa ở đây** |
| `app.c` | Nối các phần lại: switch/nút → bộ điều khiển thang → LED và OLED |
| `scheduler.c` | Thuật toán LOOK: chọn hướng đi và tầng dừng kế tiếp |
| `elevator.c` | Máy trạng thái của thang: danh sách yêu cầu, di chuyển, cửa, quá tải, vật cản, bảo trì, dừng khẩn cấp, số liệu thống kê |
| `console.c` | In chữ và số ra UART, nhận từng dòng lệnh, xử lý phím xóa |
| `commands.c` | Bảng lệnh UART và hàm thực hiện từng lệnh |
| `report.c` | In bảng trạng thái (`STATUS`), thống kê (`STATS`) và nhật ký sự kiện |
| `display.c` | Vẽ các màn hình OLED: di chuyển, cửa, cảnh báo |
| `font.c` | Bộ chữ 5x7, từ dấu cách đến `Z` |

## 3. Chương trình hoạt động thế nào

### Ngắt

| Ngắt | Nguồn | Việc được làm |
|---|---|---|
| IRQ0 | Timer, mỗi 10 ms | Tăng bộ đếm tick, chuyển dữ liệu chờ gửi vào FIFO UART |
| IRQ1 | UART nhận dữ liệu | Chuyển ký tự vào bộ đệm nhận |
| IRQ3 | SW0–SW3 thay đổi | Báo cho `inputs.c` bắt đầu đọc các switch gọi tầng |

IRQ2 (OLED) không dùng.

### Mỗi tick 10 ms (`app_tick`)

1. Đọc và chống dội switch, nút nhấn.
2. Chuyển thành yêu cầu tầng, mở cửa hoặc điều kiện bất thường.
3. Chạy một bước của máy trạng thái thang.
4. Cập nhật LED. Cứ 100 ms vẽ lại OLED một lần.

### Trạng thái của thang

```
            có yêu cầu ở tầng khác
   IDLE ------------------------------> MOVING
    |  ^                                   |
    |  | cửa đóng hết                      | đến tầng được yêu cầu
    |  |                                   v
    |  +--- DOOR_CLOSING <-- DOOR_OPEN <-- DOOR_OPENING
    |            |          hết 3 s          ^  ^
    |            +---------------------------+  |
    |              vật cản, quá tải, gọi lại    |
    +-------------------------------------------+
         yêu cầu tại tầng hiện tại, lệnh OPEN
```

| Điều kiện | Tác dụng |
|---|---|
| Quá tải | Cửa không đóng, thang không rời tầng. Nếu đang chạy thì đến tầng đích rồi giữ cửa |
| Vật cản | Cửa đang đóng sẽ mở lại, cửa đang mở thì giữ nguyên |
| Bảo trì | Hủy các yêu cầu, dừng ở tầng gần nhất phía trước, từ chối yêu cầu mới. Cửa mở/đóng bằng lệnh |
| Dừng khẩn cấp | Cabin và cửa đứng yên tại chỗ. Khi nhả, thang chạy tiếp; cửa đang đóng dở sẽ mở lại |

### Thuật toán LOOK (`scheduler.c`)

Thang phục vụ hết yêu cầu theo hướng đang đi rồi mới đổi chiều. Khi đang đứng yên, thang chọn tầng gần nhất; nếu bằng nhau thì đi lên.

Ví dụ đang ở tầng 1, nhận yêu cầu 4, 2, 3: LOOK đi 1→2→3→4 hết 3 tầng, còn phục vụ theo thứ tự nhận (FCFS) hết 6 tầng. Lệnh `STATS` in cả hai con số. Số FCFS là ước tính từ thứ tự yêu cầu.

## 4. Lệnh UART

Cấu hình terminal: 19200 baud, 8 bit dữ liệu, không parity, 1 stop bit. Không phân biệt chữ hoa, chữ thường.

| Lệnh | Chức năng |
|---|---|
| `CALL n` | Gọi thang đến tầng n (1–4) |
| `GOTO n` | Chọn tầng n trong cabin |
| `OPEN`, `CLOSE` | Mở cửa, đóng cửa |
| `STATUS` | Xem trạng thái |
| `STATS` | Xem thống kê |
| `OVERLOAD ON\|OFF` | Mô phỏng quá tải |
| `OBSTACLE ON\|OFF` | Mô phỏng vật cản cửa |
| `MAINT ON\|OFF` | Chế độ bảo trì |
| `ESTOP ON\|OFF` | Dừng khẩn cấp |
| `HELP` | Danh sách lệnh |

Một điều kiện chỉ tắt khi cả switch trên board và lệnh UART đều tắt.

## 5. Biên dịch và nạp

1. Mở `prj_final_exam.uvprojx` trong Keil, chọn **Rebuild**. Kết quả là `code.hex`.
2. Đưa chương trình vào FPGA bằng một trong hai cách:
   - Chép `code.hex` vào `../FPGA/AHB_BRAM/`, rồi chạy lại Synthesis, Implementation và Generate Bitstream trong Vivado.
   - Chép `code.hex` vào `Update_Bitstream/`, mở implemented design trong Vivado và chạy `source update_bitstream.tcl`. Kết quả là `reflash.bit`.
3. Nạp bitstream và mở terminal UART.

Khi thêm file `.c` mới, cần thêm file đó vào project Keil.

## 6. Test trên board

Thực hiện lần lượt từ lúc vừa nạp bitstream, tất cả switch đang tắt. Cột cuối để ghi kết quả.

| Bước | Thao tác | Kết quả mong đợi | Đạt? |
|---|---|---|---|
| B-01 | Mở terminal, nhấn BTNC (đang là nút reset, xem mục 7) | Hiện bảng `SMART ELEVATOR SYSTEM`, LED0 sáng, OLED hiện `FLOOR 01` | |
| B-02 | Bật nhanh SW3, SW1, SW2 (trong 2 s) | Lần lượt dừng tầng 2, 3, 4; LED chạy theo | |
| B-03 | Gõ `STATS` sau khi cửa đóng | `Floors (LOOK)` là 3, `Floors (FCFS est)` là 6 | |
| B-04 | Tắt SW1, SW2, SW3 | Không có yêu cầu mới | |
| B-05 | Gõ `CALL 1`, sau đó `STATUS` | `Direction` là `DOWN`, `Target Floor` là 1 | |
| B-06 | Khi đang chạy, gõ `ESTOP ON`, chờ 5 s, gõ `ESTOP OFF` | Thang đứng yên rồi đi tiếp đến tầng 1 | |
| B-07 | Khi cửa mở, bật SW4, chờ 10 s | Cửa không đóng, OLED hiện `OVERLOAD` | |
| B-08 | Gõ `CLOSE` | `Rejected: overload or obstacle` | |
| B-09 | Tắt SW4 | Sau 3 s cửa bắt đầu đóng | |
| B-10 | Gõ `OPEN`, rồi gõ sẵn `OBSTACLE ON` và nhấn Enter khi OLED hiện `DOOR CLOSING` | Cửa đang đóng thì mở lại | |
| B-11 | Gõ `OBSTACLE OFF` | Cửa đóng sau 3 s | |
| B-12 | Gõ `CALL 4`, sau đó `MAINT ON` | Hủy yêu cầu, thang dừng ở tầng kế tiếp | |
| B-13 | Gõ `CALL 1`, sau đó `MAINT OFF` | `Rejected: maintenance mode`, sau đó `OK` | |

Khi RTL đã nối đủ chân, làm thêm:

| Bước | Thao tác | Kết quả mong đợi | Đạt? |
|---|---|---|---|
| B-14 | Nhấn BTNL, BTNU, BTNR, BTND | Đi đến tầng 1, 2, 3, 4 | |
| B-15 | Nhấn BTNC khi thang đứng yên | Cửa mở, LED6 sáng | |
| B-16 | Quan sát LED4, LED5 khi chạy | Sáng đúng chiều lên, xuống | |
| B-17 | Lặp lại B-06, B-10, B-12 bằng SW7, SW5, SW6 | Kết quả như trên, LED7 nháy | |

Nếu bốn LED0–LED3 cùng sáng và hệ thống không phản hồi, chương trình đã rơi vào HardFault.

## 7. Lưu ý về phần cứng

- **Chân chưa nối.** `AHBLITE_SYS.v` hiện chỉ nối SW0–SW4 và LED0–LED3 vào GPIO. SW5–SW7, 5 nút nhấn và LED4–LED7 chưa có tác dụng; cách nối ghi ở đầu `BSP/board.h`.
- **BTNC đang là nút reset.** File XDC gán `RESET` vào chân P16, chính là BTNC trên ZedBoard. Đề tài dùng BTNC để mở cửa, nên khi nối nút phải chuyển `RESET` sang chân khác.
- **Bộ nhớ.** SoC chỉ có 16 KB BRAM ở địa chỉ 0, không có RAM ở `0x20000000`. Phải giữ `soc.sct` và tùy chọn MicroLIB trong project Keil.
- **GPIO.** Chỉ ghi được LED khi `DIR = 1` và chỉ đọc được switch khi `DIR = 0`. Vì vậy chỉ gọi driver GPIO từ vòng lặp chính, không gọi trong ngắt.
- **Timer.** Bit `CLEAR` không tự về 0, phải ghi 1 rồi ghi 0.
- **UART.** Khi FIFO gửi đầy, cả bus bị dừng, và đọc `DATA` lúc đó có thể làm mất ký tự nhận. Driver gửi tối đa 15 byte mỗi tick để FIFO 16 byte không bao giờ đầy.
