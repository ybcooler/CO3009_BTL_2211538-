#ifndef INC_BUTTON_H_
#define INC_BUTTON_H_

#include "main.h"

#define NUM_BUTTONS         4

// Quy ước chức năng từng nút nhấn theo sơ đồ chân đã cấu hình trong .ioc
#define BTN_MODE            0       // BTN_1 (PA8): Chuyển chế độ (AUTO -> MANUAL -> TUN_RED -> TUN_YEL -> TUN_GRN -> AUTO)
#define BTN_INC             1       // BTN_2 (PA9): MANUAL: chuyển pha tuần tự | TUNING: tăng thời gian (nhấn giữ tăng nhanh)
#define BTN_SET             2       // BTN_3 (PC7): TUNING: xác nhận lưu (nhấn giữ 1s để khôi phục mặc định 5-2-3)
#define BTN_DEC             3       // BTN_4 (PB6): AUTO <-> MANUAL (chuyển nhanh) | TUNING: giảm thời gian (nhấn giữ giảm nhanh)
#define BTN_EXTRA           BTN_DEC // Alias tương thích ngược

// Mức logic khi nhấn nút (Active-LOW với mạch kéo lên ngoài; đổi sang GPIO_PIN_SET nếu mạch Active-HIGH theo Bước 3.3)
#define BUTTON_PRESSED      GPIO_PIN_RESET
#define BUTTON_RELEASED     GPIO_PIN_SET

#define LONG_PRESS_TIME     100     // 100 * 10ms = 1000ms (1 giây) để nhận diện nhấn giữ
#define AUTO_REPEAT_TIME    20      // 20 * 10ms = 200ms tự động lặp lại khi đang giữ nút

void    button_reading(void);               // Task chống dội chạy định kỳ mỗi 10ms trên Scheduler
uint8_t isButtonPressed(uint8_t index);
uint8_t isButtonLongPressed(uint8_t index);
void    button_clear_all_flags(void);       // Xóa toàn bộ cờ tồn dư khi chuyển chế độ

#endif /* INC_BUTTON_H_ */
