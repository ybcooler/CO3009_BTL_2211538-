#include "traffic_light.h"

void traffic_light_init(void) {
    set_both_traffic_lights(LIGHT_OFF, LIGHT_OFF);
}

void set_traffic_light_1(TrafficLightState_t state) {
    GPIO_PinState bit_a = (state & 0x01) ? GPIO_PIN_SET : GPIO_PIN_RESET;
    GPIO_PinState bit_b = (state & 0x02) ? GPIO_PIN_SET : GPIO_PIN_RESET;

    HAL_GPIO_WritePin(TL1_A_GPIO_Port, TL1_A_Pin, bit_a);
    HAL_GPIO_WritePin(TL1_B_GPIO_Port, TL1_B_Pin, bit_b);
}

void set_traffic_light_2(TrafficLightState_t state) {
    GPIO_PinState bit_a = (state & 0x01) ? GPIO_PIN_SET : GPIO_PIN_RESET;
    GPIO_PinState bit_b = (state & 0x02) ? GPIO_PIN_SET : GPIO_PIN_RESET;

    HAL_GPIO_WritePin(TL2_A_GPIO_Port, TL2_A_Pin, bit_a);
    HAL_GPIO_WritePin(TL2_B_GPIO_Port, TL2_B_Pin, bit_b);
}

/**
 * @brief  Xuất trạng thái đồng thời cho cả 2 tuyến có khóa an toàn (safety interlock)
 * @note   Tuyệt đối không cho phép tổ hợp xung đột (Xanh-Xanh hoặc Xanh-Vàng); tự động chuyển Đỏ-Đỏ nếu xảy ra
 */
void set_both_traffic_lights(TrafficLightState_t state1, TrafficLightState_t state2) {
    if ((state1 == LIGHT_GREEN && (state2 == LIGHT_GREEN || state2 == LIGHT_YELLOW)) ||
        (state2 == LIGHT_GREEN && state1 == LIGHT_YELLOW)) {
        state1 = LIGHT_RED;
        state2 = LIGHT_RED;
    }

    set_traffic_light_1(state1);
    set_traffic_light_2(state2);
}
