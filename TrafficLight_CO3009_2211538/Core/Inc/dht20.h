#ifndef INC_DHT20_H_
#define INC_DHT20_H_

#include "main.h"

#define DHT20_I2C_ADDR      (0x38 << 1)     // Địa chỉ 8-bit của DHT20 trên bus I2C1

void    dht20_init(I2C_HandleTypeDef *hi2c);
void    dht20_read_task(void);              // Task chạy định kỳ trên Scheduler (mỗi 1000ms)
int16_t dht20_get_temp_x10(void);           // Trả về nhiệt độ x10 (VD: 285 = 28.5°C)
uint8_t dht20_get_humidity(void);           // Trả về độ ẩm tương đối (%)
uint8_t dht20_is_connected(void);           // Trả về 1 nếu giao tiếp cảm biến thành công
uint8_t dht20_has_data(void);               // Trả về 1 nếu đã có ít nhất 1 mẫu đo thật hợp lệ

#endif /* INC_DHT20_H_ */
