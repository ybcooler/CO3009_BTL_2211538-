#include "button.h"

// Bảng ánh xạ Port và Pin tương ứng với nhãn đã đặt trong file .ioc
static GPIO_TypeDef* button_ports[NUM_BUTTONS] = {
    BTN_1_GPIO_Port,
    BTN_2_GPIO_Port,
    BTN_3_GPIO_Port,
    BTN_4_GPIO_Port
};

static uint16_t button_pins[NUM_BUTTONS] = {
    BTN_1_Pin,
    BTN_2_Pin,
    BTN_3_Pin,
    BTN_4_Pin
};

// Các thanh ghi lưu trạng thái lấy mẫu 3 lần liên tiếp (30ms) để chống dội
static GPIO_PinState KeyReg0[NUM_BUTTONS] = {BUTTON_RELEASED, BUTTON_RELEASED, BUTTON_RELEASED, BUTTON_RELEASED};
static GPIO_PinState KeyReg1[NUM_BUTTONS] = {BUTTON_RELEASED, BUTTON_RELEASED, BUTTON_RELEASED, BUTTON_RELEASED};
static GPIO_PinState KeyReg2[NUM_BUTTONS] = {BUTTON_RELEASED, BUTTON_RELEASED, BUTTON_RELEASED, BUTTON_RELEASED};
static GPIO_PinState KeyReg3[NUM_BUTTONS] = {BUTTON_RELEASED, BUTTON_RELEASED, BUTTON_RELEASED, BUTTON_RELEASED};

static uint16_t timerForKeyPress[NUM_BUTTONS] = {LONG_PRESS_TIME, LONG_PRESS_TIME, LONG_PRESS_TIME, LONG_PRESS_TIME};
static uint8_t  button_flag[NUM_BUTTONS]      = {0};
static uint8_t  button_long_flag[NUM_BUTTONS] = {0};

/**
 * @brief  Kiểm tra sự kiện nhấn đơn (tự động xóa cờ sau khi đọc)
 */
uint8_t isButtonPressed(uint8_t index) {
    if (index >= NUM_BUTTONS) return 0;
    if (button_flag[index] == 1) {
        button_flag[index] = 0;
        return 1;
    }
    return 0;
}

/**
 * @brief  Kiểm tra sự kiện nhấn giữ (tự động xóa cờ sau khi đọc)
 */
uint8_t isButtonLongPressed(uint8_t index) {
    if (index >= NUM_BUTTONS) return 0;
    if (button_long_flag[index] == 1) {
        button_long_flag[index] = 0;
        return 1;
    }
    return 0;
}

/**
 * @brief  Xóa sạch cờ nhấn đơn và nhấn giữ của cả 4 nút để tránh nhảy trạng thái ngoài ý muốn khi chuyển chế độ
 */
void button_clear_all_flags(void) {
    for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
        button_flag[i]      = 0;
        button_long_flag[i] = 0;
        timerForKeyPress[i] = LONG_PRESS_TIME;
    }
}

/**
 * @brief  Task quét và chống dội 4 nút nhấn, được Scheduler gọi định kỳ mỗi 10 ms
 */
void button_reading(void) {
    for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
        KeyReg2[i] = KeyReg1[i];
        KeyReg1[i] = KeyReg0[i];
        KeyReg0[i] = HAL_GPIO_ReadPin(button_ports[i], button_pins[i]);

        // Chỉ xác nhận khi 3 lần đọc liên tiếp (30 ms) cho cùng một kết quả ổn định
        if ((KeyReg1[i] == KeyReg0[i]) && (KeyReg1[i] == KeyReg2[i])) {
            if (KeyReg2[i] != KeyReg3[i]) {
                KeyReg3[i] = KeyReg2[i];

                if (KeyReg2[i] == BUTTON_PRESSED) {
                    button_flag[i] = 1;
                    timerForKeyPress[i] = LONG_PRESS_TIME;
                }
            } else {
                // Nếu nút vẫn đang được giữ ở trạng thái nhấn
                if (KeyReg2[i] == BUTTON_PRESSED) {
                    if (timerForKeyPress[i] > 0) {
                        timerForKeyPress[i]--;
                    }
                    if (timerForKeyPress[i] == 0) {
                        button_long_flag[i] = 1;
                        timerForKeyPress[i] = AUTO_REPEAT_TIME;
                    }
                }
            }
        }
    }
}
