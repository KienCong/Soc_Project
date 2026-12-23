# Hệ thống điều khiển thang máy 4 tầng: tài liệu phần mềm

Phần mềm chạy trên SoC ARM Cortex-M0 (ZedBoard, xung nhịp 50 MHz), viết bằng C và assembly.

1. [Cấu trúc thư mục](#1-cấu-trúc-thư-mục)
2. [Nội dung từng file](#2-nội-dung-từng-file)
3. [Chương trình hoạt động thế nào](#3-chương-trình-hoạt-động-thế-nào)
4. [Lệnh UART](#4-lệnh-uart)
5. [Biên dịch và nạp](#5-biên-dịch-và-nạp)
6. [Test tự động trên máy tính](#6-test-tự-động-trên-máy-tính)
7. [Test trên board](#7-test-trên-board)
8. [Lưu ý về phần cứng](#8-lưu-ý-về-phần-cứng)

## 1. Cấu trúc thư mục

```
Software/
├── cm0dsasm.s               Khởi động và bảng vector ngắt (assembly)
├── soc.sct                  Bố trí bộ nhớ cho trình liên kết
├── prj_final_exam.uvprojx   Project Keil
├── Core/                    Lõi: main, hàm ngắt, định nghĩa thanh ghi
├── Drivers/                 Mỗi ngoại vi AHB một driver
├── BSP/                     Gán chân ZedBoard, đọc switch/nút, LED
├── App/                     Logic thang máy, lệnh UART, màn hình OLED
└── Test/                    Test chạy trên máy tính, không nạp xuống board
```

Lớp trên chỉ gọi lớp dưới:

```
App  ->  BSP  ->  Drivers  ->  thanh ghi phần cứng (Core/soc.h)
```

`App` cũng gọi thẳng driver UART, OLED và Timer. `elevator.c` và `scheduler.c` không gọi driver nào, nên kiểm tra được trên máy tính mà không cần phần cứng.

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

### Test/

| File | Nội dung |
|---|---|
| `test_scheduler.c` | Test thuật toán LOOK (SCH-xx) |
| `test_elevator.c` | Test máy trạng thái thang (ELV-xx) |
| `test_system.c` | Test toàn bộ chương trình qua switch, UART, LED, OLED (SYS-xx) |
| `soc_sim.c` | Mô phỏng thanh ghi của SoC để chạy chương trình thật trên máy tính |
| `run_tests.c`, `test.h` | Chạy các test và in kết quả |
| `Makefile` | Biên dịch và chạy bằng `make` |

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

## 6. Test tự động trên máy tính

Cần Linux hoặc WSL (x86-64) có `gcc` và `make`:

```bash
cd Test
make -j4          # chạy tất cả
make run T=ELV    # chỉ chạy nhóm ELV
```

Mỗi test in `PASS` hoặc `FAIL` kèm dòng kiểm tra bị sai.

Bộ test chạy đúng mã C của chương trình, nhưng thay phần cứng bằng mô phỏng. Nó **không** kiểm tra hai file assembly, `soc.sct`, trình biên dịch Keil và RTL. Những phần này phải kiểm tra trên board (mục 7).

### SCH: thuật toán LOOK

| Mã | Kịch bản | Kết quả mong đợi |
|---|---|---|
| SCH-01 | Không có yêu cầu | Không có hướng đi, không có tầng dừng |
| SCH-02 | Yêu cầu chỉ ở một phía | Đi về phía đó |
| SCH-03 | Yêu cầu ở cả hai phía khi đang đi | Giữ nguyên chiều |
| SCH-04 | Yêu cầu ở cả hai phía khi đứng yên | Chọn tầng gần hơn, bằng nhau thì đi lên |
| SCH-05 | Nhiều yêu cầu cùng chiều | Dừng ở tầng gần nhất trước |
| SCH-06 | Ví dụ trong đề: 4, 2, 3 từ tầng 1 | Thứ tự 2, 3, 4; quãng đường 3 tầng |
| SCH-07 | Toàn bộ 192 tổ hợp tầng, hướng, yêu cầu | Phục vụ hết, đổi chiều tối đa 1 lần |

### ELV: máy trạng thái thang

| Mã | Kịch bản | Kết quả mong đợi |
|---|---|---|
| ELV-01 | Vừa khởi động | Tầng 1, đứng yên, cửa đóng |
| ELV-02 | Một chuyến từ tầng 1 lên tầng 3 | Đúng thời gian đi, mở, giữ và đóng cửa |
| ELV-03 | Gọi tại tầng đang đứng | Chỉ mở cửa |
| ELV-04 | Tầng không hợp lệ, yêu cầu trùng | Báo lỗi, không ghi nhận thêm |
| ELV-05 | Đang lên tầng 4 thì có yêu cầu tầng 2 | Dừng tầng 2 trước |
| ELV-06 | Yêu cầu ở phía sau cabin | Phục vụ sau khi đổi chiều |
| ELV-07 | Quá tải khi cửa mở | Cửa giữ mở, `CLOSE` bị từ chối |
| ELV-08 | Quá tải trước khi khởi hành | Mở cửa, không rời tầng |
| ELV-09 | Quá tải khi đang chạy | Đến tầng đích rồi giữ cửa |
| ELV-10 | Vật cản khi cửa đang đóng | Mở lại từ vị trí hiện tại |
| ELV-11 | Gọi lại tại tầng khi cửa đang đóng | Cửa mở lại |
| ELV-12 | `OPEN`, `CLOSE` ở các trạng thái | Đúng tác dụng, bị từ chối khi đang chạy |
| ELV-13 | Dừng khẩn cấp khi đang chạy | Đứng yên, nhả ra thì đi tiếp từ đúng vị trí |
| ELV-14 | Dừng khẩn cấp khi cửa đang đóng | Cửa đứng yên, nhả ra thì mở lại |
| ELV-15 | Bảo trì khi đang chạy | Hủy yêu cầu, dừng tầng kế tiếp, cửa điều khiển bằng lệnh |
| ELV-16 | Cùng một điều kiện từ switch và UART | Chỉ tắt khi cả hai nguồn tắt |
| ELV-17 | Thống kê cho ví dụ trong đề | LOOK 3 tầng, FCFS 6 tầng, đúng thời gian chờ |
| ELV-18 | Thao tác ngẫu nhiên trong 1.000.000 tick | Không vi phạm quy tắc an toàn, không bỏ sót yêu cầu |
| ELV-19 | `CLOSE` ngay sau `OPEN` | Thang trở về đứng yên, không bị kẹt |

Quy tắc an toàn được kiểm tra ở ELV-18: chỉ chạy khi cửa đóng hẳn, không rời tầng khi quá tải, không đóng cửa khi có vật cản, không có gì chuyển động khi dừng khẩn cấp.

### SYS: toàn hệ thống

| Mã | Kịch bản | Kết quả mong đợi |
|---|---|---|
| SYS-01 | Khởi động khi SW2 đã bật sẵn | In bảng trạng thái, LED0 sáng, OLED hiện `READY`, không tính là gọi thang |
| SYS-02 | Bật SW0–SW3, có dội tiếp điểm | Mỗi switch một yêu cầu; tắt switch không phải là gọi |
| SYS-03 | Xung nhiễu 12 ms trên mọi đầu vào | Bị bỏ qua |
| SYS-04 | Ví dụ trong đề bằng SW3, SW1, SW2 | Dừng tầng 2, 3, 4; `STATS` in 3 và 6 |
| SYS-05 | BTNL, BTNU, BTNR, BTND | Đến đúng tầng 1, 2, 3, 4 |
| SYS-06 | BTNC | Mở cửa |
| SYS-07 | Theo dõi LED0–LED6 trong một chuyến | Đúng tầng, chiều và trạng thái cửa |
| SYS-08 | SW4 quá tải | Cửa giữ mở, LED7 nháy, OLED hiện `OVERLOAD` |
| SYS-09 | SW5 vật cản | Cửa mở lại, OLED hiện `DOOR OBSTACLE` |
| SYS-10 | SW6 bảo trì | Từ chối yêu cầu, OLED hiện `MAINTENANCE` |
| SYS-11 | SW7 dừng khẩn cấp | Thang đứng yên, nhả ra thì chạy tiếp |
| SYS-12 | `CALL`, `GOTO`, chữ thường, phím xóa | Nhận đúng tầng |
| SYS-13 | `OPEN`, `CLOSE` | Đúng tác dụng, bị từ chối khi đang chạy |
| SYS-14 | Lệnh sai, tầng sai, dòng quá dài | Báo lỗi, không ảnh hưởng thang |
| SYS-15 | `STATUS` khi đang chạy | Bảng đúng mẫu trong đề |
| SYS-16 | `OVERLOAD`, `OBSTACLE`, `MAINT`, `ESTOP` | Bật và tắt đúng điều kiện |
| SYS-17 | Gửi liền 5 lệnh | Trả lời đủ, không mất ký tự |
| SYS-18 | Các màn hình OLED | Đúng nội dung, khoảng 10 khung hình mỗi giây |
| SYS-19 | Chỉ nối SW0–SW4, LED0–LED3 như RTL hiện tại | Hoạt động đúng, lệnh UART thay các phím còn thiếu |

## 7. Test trên board

Thực hiện lần lượt từ lúc vừa nạp bitstream, tất cả switch đang tắt. Cột cuối để ghi kết quả.

| Bước | Thao tác | Kết quả mong đợi | Đạt? |
|---|---|---|---|
| B-01 | Mở terminal, nhấn BTNC (đang là nút reset, xem mục 8) | Hiện bảng `SMART ELEVATOR SYSTEM`, LED0 sáng, OLED hiện `FLOOR 01` | |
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

## 8. Lưu ý về phần cứng

- **Chân chưa nối.** `AHBLITE_SYS.v` hiện chỉ nối SW0–SW4 và LED0–LED3 vào GPIO. SW5–SW7, 5 nút nhấn và LED4–LED7 chưa có tác dụng; cách nối ghi ở đầu `BSP/board.h`.
- **BTNC đang là nút reset.** File XDC gán `RESET` vào chân P16, chính là BTNC trên ZedBoard. Đề tài dùng BTNC để mở cửa, nên khi nối nút phải chuyển `RESET` sang chân khác.
- **Bộ nhớ.** SoC chỉ có 16 KB BRAM ở địa chỉ 0, không có RAM ở `0x20000000`. Phải giữ `soc.sct` và tùy chọn MicroLIB trong project Keil.
- **GPIO.** Chỉ ghi được LED khi `DIR = 1` và chỉ đọc được switch khi `DIR = 0`. Vì vậy chỉ gọi driver GPIO từ vòng lặp chính, không gọi trong ngắt.
- **Timer.** Bit `CLEAR` không tự về 0, phải ghi 1 rồi ghi 0.
- **UART.** Khi FIFO gửi đầy, cả bus bị dừng, và đọc `DATA` lúc đó có thể làm mất ký tự nhận. Driver gửi tối đa 15 byte mỗi tick để FIFO 16 byte không bao giờ đầy.
