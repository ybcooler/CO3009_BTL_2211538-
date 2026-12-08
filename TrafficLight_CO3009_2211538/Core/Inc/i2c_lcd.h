#ifndef INC_I2C_LCD_H_
#define INC_I2C_LCD_H_

#include "main.h"

void    lcd_init(I2C_HandleTypeDef *hi2c);
void    lcd_clear(void);
void    lcd_set_cursor(uint8_t row, uint8_t col);
void    lcd_send_string(const char *str);
void    lcd_print_line(uint8_t row, const char *str);
void    lcd_update_task(void);      // Task Scheduler (10ms) ghi LCD non-blocking theo phần thay đổi
uint8_t lcd_is_connected(void);     // Trả về 1 nếu phát hiện và giao tiếp LCD I2C thành công

#endif /* INC_I2C_LCD_H_ */
