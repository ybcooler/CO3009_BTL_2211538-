#include "fsm_tuning.h"
#include "global.h"
#include "software_timer.h"
#include "button.h"
#include "traffic_light.h"

static int* get_active_draft_ptr(void) {
    if (fsm_state == TUN_SET_RED)    return &draft_red;
    if (fsm_state == TUN_SET_YELLOW) return &draft_yellow;
    return &draft_green;
}

static uint8_t is_draft_valid(void) {
    if (draft_red < TIME_MIN_RED || draft_red > TIME_MAX_EDIT) return 0;
    if (draft_yellow < TIME_MIN_EDIT || draft_yellow > TIME_MAX_YELLOW_GREEN) return 0;
    if (draft_green < TIME_MIN_EDIT || draft_green > TIME_MAX_YELLOW_GREEN) return 0;
    return (draft_red == (draft_green + draft_yellow)) ? 1 : 0;
}

void fsm_tuning_run(void) {
    // 1. Trạng thái hiển thị thông báo kết quả (SAVED / ERR / RESET) bằng one-shot task
    if (fsm_state == TUN_NOTICE) {
        // Nhấn giữ BTN_3 (BTN_SET) 1s trong lúc xem thông báo -> khôi phục mặc định 5-2-3
        if (get_current_notice_type() != NOTICE_RESET && isButtonLongPressed(BTN_SET)) {
            time_red     = TIME_DEFAULT_RED;
            time_yellow  = TIME_DEFAULT_YELLOW;
            time_green   = TIME_DEFAULT_GREEN;
            draft_red    = TIME_DEFAULT_RED;
            draft_yellow = TIME_DEFAULT_YELLOW;
            draft_green  = TIME_DEFAULT_GREEN;
            enter_tuning_notice(NOTICE_RESET, "RESET DEFAULT!", AUTO_RED1_GREEN2, 0, 1000);
            return;
        }

        // Nhấn BTN_1 (BTN_MODE) để bỏ qua nhanh thông báo (hủy one-shot task bằng SCH_Delete_Task)
        if (isButtonPressed(BTN_MODE)) {
            finish_tuning_notice_now();
        }
        return;
    }

    if (fsm_state != TUN_SET_RED &&
        fsm_state != TUN_SET_YELLOW &&
        fsm_state != TUN_SET_GREEN) {
        return;
    }

    // 2. Nhấn BTN_1 (BTN_MODE) để chuyển vòng: SET RED -> SET YEL -> SET GRN -> thoát về AUTO (giữ cấu hình đã lưu)
    if (isButtonPressed(BTN_MODE)) {
        if (fsm_state == TUN_SET_RED) {
            enter_tuning_mode(TUN_SET_YELLOW, 0);
        } else if (fsm_state == TUN_SET_YELLOW) {
            enter_tuning_mode(TUN_SET_GREEN, 0);
        } else {
            enter_auto_mode();
        }
        return;
    }

    // 3. Chớp tắt 2Hz đèn màu đang được chỉnh (tuyệt đối không để 2 tuyến cùng sáng Xanh)
    if (isTimerExpired(TIMER_BLINK)) {
        setTimer(TIMER_BLINK, 250);
        blink_status = !blink_status;

        if (fsm_state == TUN_SET_RED) {
            TrafficLightState_t c = blink_status ? LIGHT_RED : LIGHT_OFF;
            set_both_traffic_lights(c, c);
        } else if (fsm_state == TUN_SET_YELLOW) {
            TrafficLightState_t c = blink_status ? LIGHT_YELLOW : LIGHT_OFF;
            set_both_traffic_lights(c, c);
        } else {
            // TUN_SET_GREEN: Tuyến 1 nháy Xanh/Tắt, Tuyến 2 giữ cứng Đỏ
            set_both_traffic_lights(blink_status ? LIGHT_GREEN : LIGHT_OFF, LIGHT_RED);
        }
    }

    // 4. Nhấn hoặc nhấn giữ BTN_2 (BTN_INC) để TĂNG giá trị thời gian nháp (1..99s)
    if (isButtonPressed(BTN_INC) || isButtonLongPressed(BTN_INC)) {
        int *val = get_active_draft_ptr();
        (*val)++;
        if (*val > TIME_MAX_EDIT) {
            *val = TIME_MIN_EDIT;
        }
        display_tuning_lcd();
    }

    // 5. Nhấn hoặc nhấn giữ BTN_4 (BTN_DEC) để GIẢM giá trị thời gian nháp (1..99s)
    if (isButtonPressed(BTN_DEC) || isButtonLongPressed(BTN_DEC)) {
        int *val = get_active_draft_ptr();
        (*val)--;
        if (*val < TIME_MIN_EDIT) {
            *val = TIME_MAX_EDIT;
        }
        display_tuning_lcd();
    }

    // 6. Nhấn BTN_3 (BTN_SET) để kiểm tra ràng buộc (Đỏ == Xanh + Vàng) và lưu cấu hình
    if (isButtonPressed(BTN_SET)) {
        if (is_draft_valid()) {
            time_red    = draft_red;
            time_yellow = draft_yellow;
            time_green  = draft_green;
            enter_tuning_notice(NOTICE_SAVED, "SAVED! R=G+Y OK", AUTO_RED1_GREEN2, 0, 1200);
        } else {
            // Từ chối lưu khi vi phạm ràng buộc, báo lỗi rõ trên LCD rồi quay lại màn hình đang chỉnh
            enter_tuning_notice(NOTICE_ERROR, "ERR: R != G + Y", fsm_state, 0, 1500);
        }
        return;
    }
}
