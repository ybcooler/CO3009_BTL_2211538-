#ifndef INC_TRAFFIC_LIGHT_H_
#define INC_TRAFFIC_LIGHT_H_

#include "main.h"

// Bảng mã hóa 2-bit (B: bit cao, A: bit thấp) cho module đèn giao thông (đối chiếu Bước 3.2 trên mạch thật)
typedef enum {
    LIGHT_OFF    = 0,   // 00: Tắt cả 3 đèn
    LIGHT_GREEN  = 1,   // 01: Đèn Xanh (A = 1, B = 0)
    LIGHT_YELLOW = 2,   // 10: Đèn Vàng (A = 0, B = 1)
    LIGHT_RED    = 3    // 11: Đèn Đỏ   (A = 1, B = 1)
} TrafficLightState_t;

void traffic_light_init(void);
void set_traffic_light_1(TrafficLightState_t state);
void set_traffic_light_2(TrafficLightState_t state);
void set_both_traffic_lights(TrafficLightState_t state1, TrafficLightState_t state2);

#endif /* INC_TRAFFIC_LIGHT_H_ */
