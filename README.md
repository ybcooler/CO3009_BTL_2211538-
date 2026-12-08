# Hệ Thống Đèn Giao Thông 2 Tuyến Đường – XNUCLEO-F103RB (CO3009)

Bài tập lớn môn **Vi Xử Lý – Vi Điều Khiển (CO3009)** – Khoa Khoa học và Kỹ thuật Máy tính, Trường Đại học Bách Khoa – ĐHQG TP.HCM.

## 1. Mô tả dự án

Dự án hiện thực hệ thống điều khiển đèn giao thông cho ngã tư 2 tuyến đường trên bo mạch **XNUCLEO-F103RB (STM32F103RBTx)** gắn shield mở rộng **GROVE**, toàn bộ chạy trên **Cooperative Scheduler O(1)** (tick 10 ms từ `TIM2`), tách biệt rõ lớp driver phần cứng và lớp logic máy trạng thái (FSM):

- **Chế độ Tự động (`fsm_automatic`)**: Điều khiển 2 tuyến Đỏ – Xanh – Vàng luân phiên theo thời gian cấu hình (mặc định `Đỏ = 5s`, `Vàng = 2s`, `Xanh = 3s`), hiển thị đếm ngược và nhiệt độ/độ ẩm từ cảm biến **DHT20** lên **LCD 16x2 I2C**.
- **Chế độ Bằng tay (`fsm_manual`)**: Chuyển pha đèn tuần tự bằng nút nhấn, luôn đi qua pha Vàng trung gian và bảo toàn pha hiện tại khi chuyển đổi `AUTO ↔ MANUAL`.
- **Chế độ Chỉnh thời gian (`fsm_tuning`)**: Hỗ trợ tăng/giảm thời gian từng màu đèn (có nhấn giữ tự động lặp), kiểm tra ràng buộc hợp lệ `Đỏ = Xanh + Vàng`, thông báo kết quả (`SAVED` / `ERR` / `RESET`) bằng **one-shot task** của Scheduler.
- **Đảm bảo an toàn tuyệt đối**: Khóa an toàn 2 tầng (tầng FSM và tầng driver `traffic_light.c`), không bao giờ xảy ra trạng thái 2 tuyến cùng đèn Xanh hoặc Xanh – Vàng.

---

## 2. Kết nối phần cứng & Sơ đồ chân

### 2.1 Bảng tra chân GPIO (XNUCLEO-F103RB + GROVE Shield)

| Thiết bị | Khe / Chân Arduino | Chân STM32 | Chế độ cấu hình | User Label (`.ioc`) |
|---|---|---|---|---|
| Đèn giao thông tuyến 1 (bit A) | D3 | `PB3` | Output Push-Pull | `TL1_A` |
| Đèn giao thông tuyến 1 (bit B) | D4 | `PB5` | Output Push-Pull | `TL1_B` |
| Đèn giao thông tuyến 2 (bit A) | D5 | `PB4` | Output Push-Pull | `TL2_A` |
| Đèn giao thông tuyến 2 (bit B) | D6 | `PB10` | Output Push-Pull | `TL2_B` |
| Nút nhấn 1 (`BTN_MODE`) | D7 | `PA8` | Input | `BTN_1` |
| Nút nhấn 2 (`BTN_INC`) | D8 | `PA9` | Input | `BTN_2` |
| Nút nhấn 3 (`BTN_SET`) | D9 | `PC7` | Input | `BTN_3` |
| Nút nhấn 4 (`BTN_DEC` / `BTN_EXTRA`) | D10 | `PB6` | Input | `BTN_4` |
| Cảm biến DHT20 & LCD 16x2 | Khe I2C (màu đỏ) | `PB8` (SCL), `PB9` (SDA) | `I2C1` (100 kHz, Remap) | `I2C1_SCL`, `I2C1_SDA` |
| LED trạng thái (Heartbeat 500 ms) | D13 / On-board | `PA5` | Output Push-Pull | `LD2` |
| Debug SWD | SWD Header | `PA13` (SWDIO), `PA14` (SWCLK) | `SYS -> Serial Wire` | `TMS`, `TCK` |

> **Lưu ý cấu hình phần cứng trước khi demo:**
> - **Mức logic nút nhấn**: Mặc định trong [button.h](TrafficLight_CO3009/Core/Inc/button.h) là `BUTTON_PRESSED = GPIO_PIN_RESET` (Active-LOW). Nếu module nút thực tế là Active-HIGH, đổi `BUTTON_PRESSED` thành `GPIO_PIN_SET` và `BUTTON_RELEASED` thành `GPIO_PIN_RESET`.
> - **Bảng mã 2-bit module đèn**: Mặc định trong [traffic_light.h](TrafficLight_CO3009/Core/Inc/traffic_light.h) là `00 = Tắt`, `01 = Xanh (A=1, B=0)`, `10 = Vàng (A=0, B=1)`, `11 = Đỏ (A=1, B=1)`. Nếu đèn Xanh và Vàng bị ngược trên mạch thật, chỉ cần hoán đổi giá trị enum `LIGHT_GREEN` và `LIGHT_YELLOW`.
> - **Địa chỉ I2C**: DHT20 dùng cố định `0x38` (8-bit `0x70`). LCD tự động dò toàn bộ dải địa chỉ PCF8574 (`0x20..0x27`, bao gồm `0x27`, `0x21`, `0x20`) và PCF8574A (`0x39..0x3F`).

### 2.2 Cấu hình Clock & Timer

- `SYSCLK = HCLK = APB1 Timer Clock = 64 MHz` (HSI 8 MHz / 2 × PLL 16).
- `TIM2`: `Prescaler = 63999`, `Period (ARR) = 9` → chu kỳ ngắt chuẩn:
  $$T = \frac{(63999 + 1) \times (9 + 1)}{64 \times 10^6} = 0.01\text{ s} = 10\text{ ms}$$
- Bật ngắt `TIM2_IRQn` trong NVIC; trong `HAL_TIM_PeriodElapsedCallback()` chỉ gọi `SCH_Update()`.

---

## 3. Cấu trúc thư mục

```text
CO3009_BTL_2211538-/
├── .gitignore                          # Loại bỏ thư mục Debug/ và các tệp biên dịch tạm
├── README.md                           # Tài liệu mô tả, hướng dẫn build, nạp và vận hành
└── TrafficLight_CO3009_2211538/
    ├── .settings/                      # Cấu hình trình biên dịch & môi trường STM32CubeIDE
    ├── .cproject                       # Tệp cấu hình build C/C++ (Eclipse CDT)
    ├── .project                        # Tệp nhận diện dự án STM32CubeIDE
    ├── .mxproject                      # Tệp quản lý mã nguồn sinh tự động từ CubeMX
    ├── STM32F103RBTX_FLASH.ld          # Linker script phân vùng bộ nhớ Flash/RAM
    ├── TrafficLight_CO3009.ioc         # Tệp cấu hình chân & ngoại vi STM32CubeMX
    ├── Drivers/                        # Thư viện CMSIS và STM32F1xx HAL Driver
    └── Core/
        ├── Inc/                        # Các tệp header (.h)
        │   ├── main.h                  # Khai báo chân GPIO và ngoại vi
        │   ├── scheduler.h            # Bộ lập lịch O(1) Delta-Queue + one-shot
        │   ├── software_timer.h       # Bộ đếm thời gian mềm đa kênh (10 ms)
        │   ├── button.h               # Quét nút nhấn, chống dội 30 ms, nhấn giữ & xóa cờ
        │   ├── traffic_light.h        # Driver đèn 2-bit + khóa an toàn chống 2 Xanh
        │   ├── dht20.h                # Driver I2C cảm biến nhiệt độ/độ ẩm DHT20 (non-blocking)
        │   ├── i2c_lcd.h              # Driver LCD 16x2 I2C 4-bit (buffered, diff-update)
        │   ├── global.h               # Trạng thái hệ thống, thời gian, hàm chuyển chế độ
        │   ├── fsm_automatic.h        # FSM Chế độ Tự động
        │   ├── fsm_manual.h           # FSM Chế độ Bằng tay
        │   └── fsm_tuning.h           # FSM Chế độ Chỉnh thời gian
        └── Src/                        # Các tệp mã nguồn (.c)
            ├── main.c                  # Khởi tạo phần cứng, đăng ký task và vòng lặp Dispatch
            ├── stm32f1xx_it.c          # Trình phục vụ ngắt (TIM2 gọi SCH_Update mỗi 10 ms)
            ├── stm32f1xx_hal_msp.c     # Khởi tạo mức thấp MSP cho I2C1, TIM2 và GPIO
            ├── scheduler.c             # Hiện thực hàng đợi delta O(1)
            ├── software_timer.c        # Hiện thực timer mềm và hàm stopTimer()
            ├── button.c                # Hiện thực đọc và lọc nhiễu 4 nút nhấn
            ├── traffic_light.c         # Hiện thực điều khiển 2 cụm đèn giao thông
            ├── dht20.c                 # Hiện thực giao tiếp I2C đọc cảm biến DHT20
            ├── i2c_lcd.c               # Hiện thực hiển thị LCD 16x2 qua I2C
            ├── global.c                # Định nghĩa biến toàn cục và hàm chuyển chế độ
            ├── fsm_automatic.c         # Hiện thực máy trạng thái Tự động
            ├── fsm_manual.c            # Hiện thực máy trạng thái Bằng tay
            └── fsm_tuning.c            # Hiện thực máy trạng thái Chỉnh thời gian
```
**Nguyên tắc tách lớp:**
- Chỉ `main.c` và các module phần cứng (`button.c`, `traffic_light.c`, `dht20.c`, `i2c_lcd.c`) được phép gọi `HAL_*`.
- Các file logic (`global.c`, `fsm_automatic.c`, `fsm_manual.c`, `fsm_tuning.c`) **không chứa bất kỳ lệnh `HAL_*` nào**.
- Không sử dụng `HAL_Delay()` trong vòng lặp chính hay bất kỳ task nào của Scheduler (chỉ dùng trong pha khởi tạo phần cứng 1 lần trước khi bật `TIM2`).

---

## 4. Kiến trúc Scheduler O(1)

- Cài đặt dạng **mảng Delta-Queue** (`SCH_MAX_TASKS = 15`), các phần tử được sắp xếp theo thời điểm thực thi với `Delay` lưu tương đối so với task đứng trước.
- `SCH_Update()` chạy trong ngắt `TIM2` chỉ thao tác trên `SCH_tasks_G[0]` → đạt độ phức tạp **O(1)**.
- Mọi thao tác trên hàng đợi (`SCH_Init`, `SCH_Add_Task`, `SCH_Delete_Task`, `SCH_Dispatch_Tasks`) đều được bảo vệ bằng **critical section** (`__get_PRIMASK` / `__disable_irq` / `__set_PRIMASK`) để tránh race condition với ngắt `TIM2`.
- Hỗ trợ **one-shot task** (`Period == 0`) tự hủy sau khi chạy 1 lần, và `SCH_Delete_Task(taskID)` bảo toàn đúng thời điểm của các task còn lại (kể cả tự xóa trong khi chạy).

| STT | Task | Delay ban đầu | Chu kỳ (`Period`) | Chức năng |
|---|---|---|---|---|
| 1 | `timerRun` | 0 ms | 10 ms (1 tick) | Cập nhật các kênh software timer |
| 2 | `button_reading` | 0 ms | 10 ms (1 tick) | Đọc và chống dội 3 mẫu (30 ms) cho 4 nút nhấn |
| 3 | `fsm_automatic_run` | 0 ms | 10 ms (1 tick) | Chạy máy trạng thái chế độ Tự động |
| 4 | `fsm_manual_run` | 0 ms | 10 ms (1 tick) | Chạy máy trạng thái chế độ Bằng tay |
| 5 | `fsm_tuning_run` | 0 ms | 10 ms (1 tick) | Chạy máy trạng thái chế độ Chỉnh thời gian |
| 6 | `lcd_update_task` | 0 ms | 10 ms (1 tick) | Ghi tối đa 4 ký tự thay đổi/tick ra LCD (~2.5 ms max) |
| 7 | `task_heartbeat` | 0 ms | 500 ms (50 ticks) | Nháy LED `PA5` báo hệ thống hoạt động ổn định |
| 8 | `dht20_read_task` | 500 ms | 1000 ms (100 ticks) | Đọc DHT20 2 pha non-blocking (cập nhật mỗi 2 s) |
| 9 | `task_notice_timeout` | 1000–1500 ms | **0 (One-shot)** | Đóng thông báo `SAVED` / `ERR` / `RESET` trên LCD |

---

## 5. Hướng dẫn Build và Nạp chương trình

### Yêu cầu môi trường
- **STM32CubeIDE** (khuyến nghị phiên bản >= 1.7.0, đi kèm GNU Tools for STM32).
- Mạch **XNUCLEO-F103RB** kết nối máy tính qua cáp USB (ST-LINK).

### Các bước thực hiện
### Các bước thực hiện

1. **Clone repository về máy:**
   ```bash
   git clone [https://github.com/ybcooler/CO3009_BTL_2211538-.git](https://github.com/ybcooler/CO3009_BTL_2211538-.git)
   cd CO3009_BTL_2211538-
2. Mở **STM32CubeIDE** → chọn `File` → `Open Projects from File System...` → chọn thư mục `TrafficLight_CO3009`.
3. Kiểm tra file `TrafficLight_CO3009.ioc` (nếu có regenerate code): đảm bảo mục `System Core -> SYS -> Debug` vẫn là **`Serial Wire`**.
4. Nhấn **Build** (`Ctrl + B`) để biên dịch ra `TrafficLight_CO3009.elf` / `.bin` (đảm bảo 0 errors, 0 warnings).
5. Nhấn **Run** (`F11` hoặc nút Play) để nạp xuống mạch XNUCLEO-F103RB qua ST-LINK.

> **Lưu ý:** Sau mỗi lần kéo code mới về, hãy thực hiện `Project -> Clean...` rồi Build lại trong STM32CubeIDE trước khi nạp.

---

## 6. Hướng dẫn vận hành & Chức năng các nút nhấn

### 6.1 Bảng chức năng 4 nút nhấn

| Nút | Chế độ AUTO | Chế độ MANUAL | Chế độ TUNING (`SET RED / YEL / GRN`) | Màn hình thông báo (`TUN_NOTICE`) |
|---|---|---|---|---|
| **BTN_1** (`PA8`) | Sang **MANUAL** (giữ nguyên pha đèn) | Sang **TUNING** (`SET RED`) | Chuyển vòng: `SET RED → SET YEL → SET GRN → AUTO` (hủy nháp chưa lưu) | Bỏ qua nhanh thông báo (gọi `SCH_Delete_Task`) |
| **BTN_2** (`PA9`) | *(không dùng)* | Chuyển tuần tự sang pha kế tiếp qua pha Vàng | **Tăng** thời gian nháp (+1 s; nhấn giữ 1 s để tăng nhanh mỗi 200 ms) | *(không dùng)* |
| **BTN_3** (`PC7`) | *(không dùng)* | *(không dùng)* | **Xác nhận lưu** (kiểm tra `Đỏ = Xanh + Vàng`) | Nhấn giữ 1 s để **Reset mặc định (`5-2-3`)** |
| **BTN_4** (`PB6`) | Sang nhanh **MANUAL** (giữ nguyên pha đèn) | Về nhanh **AUTO** (giữ nguyên pha đèn) | **Giảm** thời gian nháp (-1 s; nhấn giữ 1 s để giảm nhanh mỗi 200 ms) | *(không dùng)* |

### 6.2 Cơ chế chuyển đổi chế độ & An toàn

1. **Chuyển `AUTO ↔ MANUAL`**:
   - Bảo toàn đúng pha hiện tại (kể cả khi nhấn đúng lúc đèn đang **Vàng** hoặc **Xanh**), tuyệt đối không nhảy đột ngột từ Xanh sang Đỏ bỏ qua pha Vàng.
   - Dừng các timer mềm không dùng (`stopTimer`) và xóa toàn bộ cờ nút bấm tồn dư (`button_clear_all_flags`) để tránh nhảy cóc trạng thái.
2. **Chế độ `TUNING` & Ràng buộc thời gian**:
   - Đèn nháy 2 Hz để báo hiệu màu đang chỉnh: `SET RED` nháy Đỏ 2 tuyến; `SET YEL` nháy Vàng 2 tuyến; `SET GRN` chỉ nháy Xanh **Tuyến 1**, còn **Tuyến 2 khóa cứng Đỏ** → **không bao giờ 2 tuyến cùng Xanh**.
   - LCD hiển thị đồng thời đèn đang chỉnh và cả 3 giá trị nháp:
     ```text
     SET RED   [08s]
     R:08  Y:02  G:06
     ```
   - Khi nhấn `BTN_3`:
     - Nếu thỏa mãn `2 <= R <= 99`, `1 <= Y, G <= 98` và **`R == G + Y`**: lưu cấu hình mới, hiển thị `SAVED! R=G+Y OK` trong 1.2 s (bằng one-shot task) rồi tự động quay về `AUTO`.
     - Nếu **không hợp lệ** (`R != G + Y`): giữ nguyên cấu hình hợp lệ cũ, hiển thị `ERR: R != G + Y` trong 1.5 s (bằng one-shot task) rồi quay lại đúng màn hình đang chỉnh để người dùng sửa.
3. **Khóa an toàn tầng phần cứng**:
   - Hàm `set_both_traffic_lights()` trong [traffic_light.c](TrafficLight_CO3009/Core/Src/traffic_light.c) tự động chặn mọi tổ hợp xung đột `(Xanh-Xanh, Xanh-Vàng, Vàng-Xanh)` và đưa cả 2 tuyến về Đỏ.

### 6.3 Kịch bản kiểm thử nhanh khi Demo

1. **Khởi động**: LED `PA5` nháy đều 500 ms; 2 tuyến chạy chu kỳ mặc định `Đỏ 5s – Xanh 3s – Vàng 2s`; LCD dòng 1 cập nhật nhiệt độ & độ ẩm từ DHT20 sau ~1 s, dòng 2 đếm ngược `R1 / R2`.
2. **Chuyển chế độ lúc đèn Vàng**: Đợi một tuyến chuyển sang Vàng, nhấn `BTN_1` → đèn giữ nguyên Vàng trong chế độ `MANUAL`. Nhấn `BTN_2` nhiều lần để kiểm tra chu trình 4 pha an toàn; nhấn `BTN_4` để quay về `AUTO` từ đúng pha hiện tại.
3. **Nhập thời gian không hợp lệ**: Vào `TUNING`, tăng Đỏ lên `08s`, nhấn `BTN_3` ngay → LCD hiện `ERR: R != G + Y` (cả 2 tuyến Đỏ an toàn), sau 1.5 s quay lại màn hình chỉnh Đỏ; cấu hình cũ `5-2-3` không bị hỏng.
4. **Nhập thời gian hợp lệ**: Chuyển sang `SET GRN` (quan sát Tuyến 1 nháy Xanh, Tuyến 2 giữ Đỏ), tăng Xanh lên `06s` (có thể thử nhấn giữ `BTN_2` / `BTN_4`), nhấn `BTN_3` → LCD hiện `SAVED! R=G+Y OK`, sau 1.2 s quay về `AUTO` chạy chu kỳ mới `8s – 6s – 2s`.
5. **Reset mặc định**: Vào `TUNING`, nhấn giữ `BTN_3` > 1 s → LCD hiện `RESET DEFAULT!`, tự quay về `AUTO` với `5s – 3s – 2s`.
