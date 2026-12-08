#include "fsm_automatic.h"
#include "global.h"
#include "software_timer.h"
#include "button.h"
#include "traffic_light.h"

void fsm_automatic_run(void) {
    // Chỉ xử lý khi hệ thống đang ở nhóm trạng thái AUTO
    if (fsm_state != AUTO_RED1_GREEN2 &&
        fsm_state != AUTO_RED1_YELLOW2 &&
        fsm_state != AUTO_GREEN1_RED2 &&
        fsm_state != AUTO_YELLOW1_RED2) {
        return;
    }

    // Nhấn BTN_1 (BTN_MODE) hoặc BTN_4 (BTN_EXTRA) để chuyển sang chế độ Bằng tay (giữ nguyên pha đèn)
    if (isButtonPressed(BTN_MODE) || isButtonPressed(BTN_EXTRA)) {
        enter_manual_mode();
        return;
    }

    if (!isTimerExpired(TIMER_TRAFFIC)) {
        return;
    }

    setTimer(TIMER_TRAFFIC, 1000);
    counter_road1--;
    counter_road2--;

    switch (fsm_state) {
        case AUTO_RED1_GREEN2:
            if (counter_road2 <= 0) {
                fsm_state     = AUTO_RED1_YELLOW2;
                counter_road1 = time_yellow;
                counter_road2 = time_yellow;
                set_both_traffic_lights(LIGHT_RED, LIGHT_YELLOW);
            }
            break;

        case AUTO_RED1_YELLOW2:
            if (counter_road2 <= 0) {
                fsm_state     = AUTO_GREEN1_RED2;
                counter_road1 = time_green;
                counter_road2 = time_red;
                set_both_traffic_lights(LIGHT_GREEN, LIGHT_RED);
            }
            break;

        case AUTO_GREEN1_RED2:
            if (counter_road1 <= 0) {
                fsm_state     = AUTO_YELLOW1_RED2;
                counter_road1 = time_yellow;
                counter_road2 = time_yellow;
                set_both_traffic_lights(LIGHT_YELLOW, LIGHT_RED);
            }
            break;

        case AUTO_YELLOW1_RED2:
            if (counter_road1 <= 0) {
                fsm_state     = AUTO_RED1_GREEN2;
                counter_road1 = time_red;
                counter_road2 = time_green;
                set_both_traffic_lights(LIGHT_RED, LIGHT_GREEN);
            }
            break;

        default:
            break;
    }

    display_auto_lcd();
}
