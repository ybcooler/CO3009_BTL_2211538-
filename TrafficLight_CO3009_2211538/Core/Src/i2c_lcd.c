#include "i2c_lcd.h"
#include <stddef.h>
#include <string.h>
#include <global.h>
#define LCD_BACKLIGHT       0x08
#define LCD_ENABLE          0x04
#define LCD_RS              0x01

#define LCD_ROWS            2
#define LCD_COLS            16
#define LCD_I2C_TIMEOUT_MS  10
#define LCD_CHARS_PER_TICK  4       // Tối đa 4 ký tự / tick 10ms (~2.5ms I2C @100kHz) -> không mất tick Scheduler
#define LCD_MAX_ERR_COUNT   3

static I2C_HandleTypeDef *lcd_i2c = NULL;
static uint8_t lcd_addr       = (0x27 << 1);
static uint8_t lcd_connected  = 0;
static uint8_t lcd_err_count  = 0;

// Shadow framebuffer giúp FSM cập nhật chuỗi tức thời (< 2us) và không gọi HAL_Delay
static char    lcd_target[LCD_ROWS][LCD_COLS];
static char    lcd_current[LCD_ROWS][LCD_COLS];
static uint8_t lcd_cursor_row = 0;
static uint8_t lcd_cursor_col = 0;
static uint8_t lcd_hw_row     = 0xFF;
static uint8_t lcd_hw_col     = 0xFF;

/**
 * @brief  Gửi 1 nibble (4 bit cao) cho chuỗi khởi tạo 4-bit chuẩn datasheet HD44780
 */
static HAL_StatusTypeDef lcd_send_nibble(uint8_t nibble) {
    if (lcd_i2c == NULL || !lcd_connected) return HAL_ERROR;

    uint8_t data_u = (nibble & 0xF0);
    uint8_t data_t[2];
    data_t[0] = data_u | LCD_BACKLIGHT | LCD_ENABLE;
    data_t[1] = data_u | LCD_BACKLIGHT;

    return HAL_I2C_Master_Transmit(lcd_i2c, lcd_addr, data_t, 2, LCD_I2C_TIMEOUT_MS);
}

static HAL_StatusTypeDef lcd_send_cmd(uint8_t cmd) {
    if (lcd_i2c == NULL || !lcd_connected) return HAL_ERROR;

    uint8_t data_u = (cmd & 0xF0);
    uint8_t data_l = ((cmd << 4) & 0xF0);
    uint8_t data_t[4];

    data_t[0] = data_u | LCD_BACKLIGHT | LCD_ENABLE;
    data_t[1] = data_u | LCD_BACKLIGHT;
    data_t[2] = data_l | LCD_BACKLIGHT | LCD_ENABLE;
    data_t[3] = data_l | LCD_BACKLIGHT;

    return HAL_I2C_Master_Transmit(lcd_i2c, lcd_addr, data_t, 4, LCD_I2C_TIMEOUT_MS);
}

static HAL_StatusTypeDef lcd_send_data(uint8_t data) {
    if (lcd_i2c == NULL || !lcd_connected) return HAL_ERROR;

    uint8_t data_u = (data & 0xF0);
    uint8_t data_l = ((data << 4) & 0xF0);
    uint8_t data_t[4];

    data_t[0] = data_u | LCD_BACKLIGHT | LCD_ENABLE | LCD_RS;
    data_t[1] = data_u | LCD_BACKLIGHT | LCD_RS;
    data_t[2] = data_l | LCD_BACKLIGHT | LCD_ENABLE | LCD_RS;
    data_t[3] = data_l | LCD_BACKLIGHT | LCD_RS;

    return HAL_I2C_Master_Transmit(lcd_i2c, lcd_addr, data_t, 4, LCD_I2C_TIMEOUT_MS);
}

static void lcd_handle_i2c_status(HAL_StatusTypeDef status) {
    if (status == HAL_OK) {
        lcd_err_count = 0;
    } else {
        lcd_err_count++;
        if (lcd_err_count >= LCD_MAX_ERR_COUNT) {
            lcd_connected = 0;
        }
    }
}

void lcd_init(I2C_HandleTypeDef *hi2c) {
    lcd_i2c = hi2c;
    lcd_connected = 0;
    lcd_err_count = 0;
    lcd_cursor_row = 0;
    lcd_cursor_col = 0;
    lcd_hw_row = 0xFF;
    lcd_hw_col = 0xFF;

    memset(lcd_target,  ' ', sizeof(lcd_target));
    memset(lcd_current, ' ', sizeof(lcd_current));

    if (lcd_i2c == NULL) return;

    // Tự động dò toàn bộ dải địa chỉ PCF8574 (0x20..0x27) và PCF8574A (0x39..0x3F), bỏ qua 0x38 (DHT20)
    static const uint8_t candidate_addrs[] = {
        0x27, 0x21, 0x3F, 0x20,
        0x22, 0x23, 0x24, 0x25, 0x26,
        0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E
    };

    for (uint8_t i = 0; i < (uint8_t)(sizeof(candidate_addrs) / sizeof(candidate_addrs[0])); i++) {
        if (HAL_I2C_IsDeviceReady(lcd_i2c, (uint16_t)(candidate_addrs[i] << 1), 2, LCD_I2C_TIMEOUT_MS) == HAL_OK) {
            lcd_addr = (uint8_t)(candidate_addrs[i] << 1);
            lcd_connected = 1;
            break;
        }
    }

    if (!lcd_connected) return;

    // Chuỗi khởi tạo 4-bit chuẩn datasheet HD44780 (4 lệnh đầu gửi đơn 1 nibble, tránh lệch byte)
    HAL_Delay(50);
    lcd_send_nibble(0x30);
    HAL_Delay(5);
    lcd_send_nibble(0x30);
    HAL_Delay(1);
    lcd_send_nibble(0x30);
    HAL_Delay(1);
    lcd_send_nibble(0x20);
    HAL_Delay(1);

    lcd_send_cmd(0x28);     // Giao tiếp 4-bit, 2 dòng, font 5x8
    HAL_Delay(1);
    lcd_send_cmd(0x08);     // Tắt hiển thị trước khi xóa
    HAL_Delay(1);
    lcd_send_cmd(0x01);     // Xóa màn hình
    HAL_Delay(2);
    lcd_send_cmd(0x06);     // Tự tăng con trỏ sang phải
    HAL_Delay(1);
    lcd_send_cmd(0x0C);     // Bật hiển thị, tắt con trỏ nhấp nháy
    HAL_Delay(1);
}

void lcd_clear(void) {
    memset(lcd_target, ' ', sizeof(lcd_target));
    lcd_cursor_row = 0;
    lcd_cursor_col = 0;
}

void lcd_set_cursor(uint8_t row, uint8_t col) {
    if (row >= LCD_ROWS) row = LCD_ROWS - 1;
    if (col >= LCD_COLS) col = LCD_COLS - 1;
    lcd_cursor_row = row;
    lcd_cursor_col = col;
}

void lcd_send_string(const char *str) {
    if (str == NULL) return;
    while (*str && lcd_cursor_col < LCD_COLS) {
        lcd_target[lcd_cursor_row][lcd_cursor_col++] = *str++;
    }
}

void lcd_print_line(uint8_t row, const char *str) {
    if (row >= LCD_ROWS || str == NULL) return;

    uint8_t col = 0;
    while (*str && col < LCD_COLS) {
        lcd_target[row][col++] = *str++;
    }
    while (col < LCD_COLS) {
        lcd_target[row][col++] = ' ';
    }
}

/**
 * @brief  Task chạy trên Scheduler (mỗi 10ms) để đồng bộ tối đa LCD_CHARS_PER_TICK ký tự thay đổi ra phần cứng
 */
void lcd_update_task(void) {
    if (lcd_i2c == NULL || !lcd_connected) return;

    uint8_t budget = LCD_CHARS_PER_TICK;

    for (uint8_t r = 0; r < LCD_ROWS && budget > 0; r++) {
        for (uint8_t c = 0; c < LCD_COLS && budget > 0; c++) {
            if (lcd_target[r][c] != lcd_current[r][c]) {
                if (lcd_hw_row != r || lcd_hw_col != c) {
                    uint8_t addr = (uint8_t)((r == 0 ? 0x80 : 0xC0) + c);
                    HAL_StatusTypeDef st = lcd_send_cmd(addr);
                    lcd_handle_i2c_status(st);
                    if (st != HAL_OK) {
                        lcd_hw_row = 0xFF;
                        lcd_hw_col = 0xFF;
                        return;
                    }
                    lcd_hw_row = r;
                    lcd_hw_col = c;
                }

                HAL_StatusTypeDef st = lcd_send_data((uint8_t)lcd_target[r][c]);
                lcd_handle_i2c_status(st);
                if (st != HAL_OK) {
                    lcd_hw_row = 0xFF;
                    lcd_hw_col = 0xFF;
                    return;
                }

                lcd_current[r][c] = lcd_target[r][c];
                lcd_hw_col++;
                budget--;
            }
        }
    }
}

uint8_t lcd_is_connected(void) {
    return lcd_connected;
}
