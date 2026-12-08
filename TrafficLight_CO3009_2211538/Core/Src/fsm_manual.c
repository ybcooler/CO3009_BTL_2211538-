#include "fsm_manual.h"
#include "global.h"
#include "button.h"
#include "traffic_light.h"
#include "i2c_lcd.h"

void fsm_manual_run(void) {
    if (fsm_state != MAN_RED1_GREEN2 &&
        fsm_state != MAN_RED1_YELLOW2 &&
        fsm_state != MAN_GREEN1_RED2 &&
        fsm_state != MAN_YELLOW1_RED2) {
        return;
    }

    // Nhấn BTN_1 (BTN_MODE) để chuyển sang chế độ Chỉnh thời gian (bắt đầu từ chỉnh Đỏ)
    if (isButtonPressed(BTN_MODE)) {
        enter_tuning_mode(TUN_SET_RED, 1);
        return;
    }

    // Nhấn BTN_4 (BTN_EXTRA) để thoát nhanh về chế độ Tự động (bảo toàn đúng pha đèn hiện tại)
    if (isButtonPressed(BTN_EXTRA)) {
        enter_auto_mode();
        return;
    }

    // Nhấn BTN_2 (BTN_INC) để chuyển tuần tự qua 4 pha an toàn (luôn có pha Vàng trung gian)
    if (isButtonPressed(BTN_INC)) {
        switch (fsm_state) {
            case MAN_RED1_GREEN2:
                fsm_state = MAN_RED1_YELLOW2;
                set_both_traffic_lights(LIGHT_RED, LIGHT_YELLOW);
                lcd_print_line(1, "R1:RED   R2:YEL");
                break;

            case MAN_RED1_YELLOW2:
                fsm_state = MAN_GREEN1_RED2;
                set_both_traffic_lights(LIGHT_GREEN, LIGHT_RED);
                lcd_print_line(1, "R1:GRN   R2:RED");
                break;

            case MAN_GREEN1_RED2:
                fsm_state = MAN_YELLOW1_RED2;
                set_both_traffic_lights(LIGHT_YELLOW, LIGHT_RED);
                lcd_print_line(1, "R1:YEL   R2:RED");
                break;

            case MAN_YELLOW1_RED2:
            default:
                fsm_state = MAN_RED1_GREEN2;
                set_both_traffic_lights(LIGHT_RED, LIGHT_GREEN);
                lcd_print_line(1, "R1:RED   R2:GRN");
                break;
        }
    }
}
