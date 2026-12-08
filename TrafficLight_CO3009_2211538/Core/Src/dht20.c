#include "dht20.h"
#include <stddef.h>

static I2C_HandleTypeDef *dht20_i2c = NULL;
static uint8_t  dht20_phase     = 0;        // 0: Gửi lệnh đo | 1: Đọc dữ liệu
static int16_t  dht20_temp_x10  = 0;
static uint8_t  dht20_hum       = 0;
static uint8_t  dht20_connected = 0;
static uint8_t  dht20_valid     = 0;

/**
 * @brief  Hàm nội bộ reset thanh ghi hiệu chuẩn của DHT20 theo datasheet
 */
static void dht20_reset_reg(uint8_t reg) {
    uint8_t tx[3] = {reg, 0x00, 0x00};
    uint8_t rx[3] = {0};

    HAL_I2C_Master_Transmit(dht20_i2c, DHT20_I2C_ADDR, tx, 3, 50);
    HAL_Delay(5);
    HAL_I2C_Master_Receive(dht20_i2c, DHT20_I2C_ADDR, rx, 3, 50);
    HAL_Delay(10);

    tx[0] = (uint8_t)(0xB0 | reg);
    tx[1] = rx[1];
    tx[2] = rx[2];
    HAL_I2C_Master_Transmit(dht20_i2c, DHT20_I2C_ADDR, tx, 3, 50);
}

/**
 * @brief  Khởi tạo cảm biến DHT20 (gọi 1 lần trước vòng lặp chính)
 */
void dht20_init(I2C_HandleTypeDef *hi2c) {
    dht20_i2c       = hi2c;
    dht20_phase     = 0;
    dht20_connected = 0;
    dht20_valid     = 0;

    if (dht20_i2c == NULL) return;

    HAL_Delay(100); // Chờ cảm biến ổn định nguồn sau khi cấp điện

    uint8_t status = 0;
    if (HAL_I2C_Master_Receive(dht20_i2c, DHT20_I2C_ADDR, &status, 1, 50) == HAL_OK) {
        dht20_connected = 1;
        // Kiểm tra bit hiệu chuẩn [3] và [4]; nếu chưa sẵn sàng thì reset 3 thanh ghi
        if ((status & 0x18) != 0x18) {
            dht20_reset_reg(0x1B);
            dht20_reset_reg(0x1C);
            dht20_reset_reg(0x1E);
            HAL_Delay(10);
        }

        // Kích hoạt ngay phép đo đầu tiên để sau 1s có số liệu thật thay vì giá trị giả
        uint8_t trigger_cmd[3] = {0xAC, 0x33, 0x00};
        if (HAL_I2C_Master_Transmit(dht20_i2c, DHT20_I2C_ADDR, trigger_cmd, 3, 20) == HAL_OK) {
            dht20_phase = 1;
        }
    }
}

/**
 * @brief  Task đọc DHT20 không chặn (non-blocking) gọi bởi Scheduler mỗi 1000ms
 */
void dht20_read_task(void) {
    if (dht20_i2c == NULL) return;

    if (dht20_phase == 0) {
        // Pha 0: Gửi lệnh kích hoạt đo nhiệt độ và độ ẩm
        uint8_t trigger_cmd[3] = {0xAC, 0x33, 0x00};
        if (HAL_I2C_Master_Transmit(dht20_i2c, DHT20_I2C_ADDR, trigger_cmd, 3, 20) == HAL_OK) {
            dht20_phase = 1;
        } else {
            dht20_connected = 0;
        }
    } else {
        // Pha 1: Đọc 7 byte dữ liệu trả về sau khi cảm biến đã đo xong (>= 80ms)
        uint8_t rx[7] = {0};
        if (HAL_I2C_Master_Receive(dht20_i2c, DHT20_I2C_ADDR, rx, 7, 20) == HAL_OK) {
            // Bit 7 của byte trạng thái rx[0] bằng 0 nghĩa là cảm biến đã đo hoàn tất
            if ((rx[0] & 0x80) == 0) {
                uint32_t raw_hum  = ((uint32_t)rx[1] << 12) |
                                    ((uint32_t)rx[2] << 4)  |
                                    ((uint32_t)rx[3] >> 4);

                uint32_t raw_temp = (((uint32_t)rx[3] & 0x0F) << 16) |
                                    ((uint32_t)rx[4] << 8)           |
                                    (uint32_t)rx[5];

                // Quy đổi theo công thức datasheet (mẫu số 2^20 = 1048576)
                dht20_hum       = (uint8_t)((raw_hum * 100ULL) / 1048576ULL);
                dht20_temp_x10  = (int16_t)((int32_t)((raw_temp * 2000ULL) / 1048576ULL) - 500);
                dht20_connected = 1;
                dht20_valid     = 1;
            }
        } else {
            dht20_connected = 0;
        }
        dht20_phase = 0;
    }
}

int16_t dht20_get_temp_x10(void) {
    return dht20_temp_x10;
}

uint8_t dht20_get_humidity(void) {
    return dht20_hum;
}

uint8_t dht20_is_connected(void) {
    return dht20_connected;
}

uint8_t dht20_has_data(void) {
    return dht20_valid;
}
