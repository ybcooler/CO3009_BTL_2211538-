#include "global.h"
#include "scheduler.h"
#include "software_timer.h"
#include "button.h"
#include "traffic_light.h"
#include "i2c_lcd.h"
#include "dht20.h"
#include <stdio.h>

SystemState_t fsm_state = STATE_INIT;

// Thời gian đang áp dụng (giây): luôn bảo toàn bất biến time_red == time_green + time_yellow
int time_red    = TIME_DEFAULT_RED;
int time_yellow = TIME_DEFAULT_YELLOW;
int time_green  = TIME_DEFAULT_GREEN;

// Bộ giá trị nháp khi người dùng chỉnh trong chế độ TUNING
int draft_red    = TIME_DEFAULT_RED;
int draft_yellow = TIME_DEFAULT_YELLOW;
int draft_green  = TIME_DEFAULT_GREEN;

int counter_road1 = 0;
int counter_road2 = 0;
uint8_t blink_status = 0;

// Quản lý one-shot task hiển thị thông báo SAVED / ERR / RESET trên LCD
static uint32_t      notice_task_id      = NO_TASK_ID;
static SystemState_t notice_next_state   = AUTO_RED1_GREEN2;
static uint8_t       notice_reset_drafts = 0;
static NoticeType_t  notice_type         = NOTICE_NONE;

/**
 * @brief  One-shot callback chạy trên Scheduler để kết thúc màn hình thông báo sau thời gian trễ
 */
static void task_notice_timeout(void) {
    SystemState_t next  = notice_next_state;
    uint8_t       reset = notice_reset_drafts;

    notice_task_id = NO_TASK_ID;
    notice_type    = NOTICE_NONE;

    if (next == AUTO_RED1_GREEN2) {
        enter_auto_mode();
    } else {
        enter_tuning_mode(next, reset);
    }
}

void cancel_notice_task(void) {
    if (notice_task_id != NO_TASK_ID) {
        SCH_Delete_Task(notice_task_id);
        notice_task_id = NO_TASK_ID;
    }
    notice_type = NOTICE_NONE;
}

void finish_tuning_notice_now(void) {
    SystemState_t next  = notice_next_state;
    uint8_t       reset = notice_reset_drafts;

    cancel_notice_task();

    if (next == AUTO_RED1_GREEN2) {
        enter_auto_mode();
    } else {
        enter_tuning_mode(next, reset);
    }
}

NoticeType_t get_current_notice_type(void) {
    return notice_type;
}

/**
 * @brief  Hiển thị chế độ Auto, nhiệt độ/độ ẩm DHT20 và thời gian đếm ngược lên LCD 16x2
 */
void display_auto_lcd(void) {
    char line0[24];
    char line1[24];

    if (!dht20_is_connected()) {
        snprintf(line0, sizeof(line0), "AUTO  DHT20: ERR");
    } else if (!dht20_has_data()) {
        snprintf(line0, sizeof(line0), "AUTO  --.-C  --%%");
    } else {
        int16_t t = dht20_get_temp_x10();
        uint8_t h = dht20_get_humidity();
        if (t < 0) {
            int16_t abs_t = (int16_t)(-t);
            snprintf(line0, sizeof(line0), "AUTO -%1d.%dC  %2d%%", abs_t / 10, abs_t % 10, h);
        } else {
            snprintf(line0, sizeof(line0), "AUTO  %2d.%dC  %2d%%", t / 10, t % 10, h);
        }
    }

    snprintf(line1, sizeof(line1), "R1:%02ds   R2:%02ds", counter_road1, counter_road2);

    lcd_print_line(0, line0);
    lcd_print_line(1, line1);
}

/**
 * @brief  Hiển thị màn hình chế độ Tuning gồm đèn đang chọn và bộ giá trị nháp R/Y/G
 */
void display_tuning_lcd(void) {
    char line0[24];
    char line1[24];

    if (fsm_state == TUN_SET_RED) {
        snprintf(line0, sizeof(line0), "SET RED   [%02ds]", draft_red);
    } else if (fsm_state == TUN_SET_YELLOW) {
        snprintf(line0, sizeof(line0), "SET YEL   [%02ds]", draft_yellow);
    } else {
        snprintf(line0, sizeof(line0), "SET GRN   [%02ds]", draft_green);
    }

    snprintf(line1, sizeof(line1), "R:%02d  Y:%02d  G:%02d", draft_red, draft_yellow, draft_green);

    lcd_print_line(0, line0);
    lcd_print_line(1, line1);
}

/**
 * @brief  Chuyển về Chế độ 1 (Tự động)
 * @note   Nếu trở về từ MANUAL, bảo toàn đúng pha đèn hiện tại để không cắt bỏ pha Vàng
 */
void enter_auto_mode(void) {
    SystemState_t prev_state = fsm_state;

    cancel_notice_task();
    stopTimer(TIMER_BLINK);
    button_clear_all_flags();

    switch (prev_state) {
        case MAN_RED1_YELLOW2:
            fsm_state     = AUTO_RED1_YELLOW2;
            counter_road1 = time_yellow;
            counter_road2 = time_yellow;
            set_both_traffic_lights(LIGHT_RED, LIGHT_YELLOW);
            break;

        case MAN_GREEN1_RED2:
            fsm_state     = AUTO_GREEN1_RED2;
            counter_road1 = time_green;
            counter_road2 = time_red;
            set_both_traffic_lights(LIGHT_GREEN, LIGHT_RED);
            break;

        case MAN_YELLOW1_RED2:
            fsm_state     = AUTO_YELLOW1_RED2;
            counter_road1 = time_yellow;
            counter_road2 = time_yellow;
            set_both_traffic_lights(LIGHT_YELLOW, LIGHT_RED);
            break;

        case MAN_RED1_GREEN2:
        default:
            fsm_state     = AUTO_RED1_GREEN2;
            counter_road1 = time_red;
            counter_road2 = time_green;
            set_both_traffic_lights(LIGHT_RED, LIGHT_GREEN);
            break;
    }

    setTimer(TIMER_TRAFFIC, 1000);
    display_auto_lcd();
}

/**
 * @brief  Chuyển sang Chế độ 2 (Bằng tay), bảo toàn đúng pha đèn đang chạy của chế độ AUTO
 */
void enter_manual_mode(void) {
    SystemState_t prev_state = fsm_state;

    cancel_notice_task();
    stopTimer(TIMER_TRAFFIC);
    stopTimer(TIMER_BLINK);
    button_clear_all_flags();

    lcd_print_line(0, "MODE 2: MANUAL");

    switch (prev_state) {
        case AUTO_RED1_YELLOW2:
            fsm_state = MAN_RED1_YELLOW2;
            set_both_traffic_lights(LIGHT_RED, LIGHT_YELLOW);
            lcd_print_line(1, "R1:RED   R2:YEL");
            break;

        case AUTO_GREEN1_RED2:
            fsm_state = MAN_GREEN1_RED2;
            set_both_traffic_lights(LIGHT_GREEN, LIGHT_RED);
            lcd_print_line(1, "R1:GRN   R2:RED");
            break;

        case AUTO_YELLOW1_RED2:
            fsm_state = MAN_YELLOW1_RED2;
            set_both_traffic_lights(LIGHT_YELLOW, LIGHT_RED);
            lcd_print_line(1, "R1:YEL   R2:RED");
            break;

        case AUTO_RED1_GREEN2:
        default:
            fsm_state = MAN_RED1_GREEN2;
            set_both_traffic_lights(LIGHT_RED, LIGHT_GREEN);
            lcd_print_line(1, "R1:RED   R2:GRN");
            break;
    }
}

/**
 * @brief  Chuyển sang Chế độ 3 (Chỉnh thời gian) cho từng màu đèn, đảm bảo không bao giờ 2 tuyến cùng Xanh
 */
void enter_tuning_mode(SystemState_t target_mode, uint8_t reset_drafts) {
    cancel_notice_task();
    stopTimer(TIMER_TRAFFIC);
    button_clear_all_flags();

    if (reset_drafts) {
        draft_red    = time_red;
        draft_yellow = time_yellow;
        draft_green  = time_green;
    }

    fsm_state    = target_mode;
    blink_status = 1;
    setTimer(TIMER_BLINK, 250);

    if (target_mode == TUN_SET_RED) {
        set_both_traffic_lights(LIGHT_RED, LIGHT_RED);
    } else if (target_mode == TUN_SET_YELLOW) {
        set_both_traffic_lights(LIGHT_YELLOW, LIGHT_YELLOW);
    } else {
        // Khi chỉnh Xanh: chỉ nháy Xanh ở Tuyến 1, Tuyến 2 khóa cứng Đỏ để không bao giờ 2 tuyến cùng Xanh
        set_both_traffic_lights(LIGHT_GREEN, LIGHT_RED);
    }

    display_tuning_lcd();
}

/**
 * @brief  Hiển thị thông báo kết quả (SAVED / ERR / RESET) trong duration_ms bằng one-shot task của Scheduler
 */
void enter_tuning_notice(NoticeType_t type, const char *header,
                         SystemState_t next_state, uint8_t reset_drafts,
                         uint32_t duration_ms) {
    cancel_notice_task();
    stopTimer(TIMER_TRAFFIC);
    stopTimer(TIMER_BLINK);
    button_clear_all_flags();

    fsm_state           = TUN_NOTICE;
    notice_type         = type;
    notice_next_state   = next_state;
    notice_reset_drafts = reset_drafts;

    // Trạng thái đèn an toàn tuyệt đối (cả 2 tuyến Đỏ) trong lúc hiển thị thông báo
    set_both_traffic_lights(LIGHT_RED, LIGHT_RED);

    char line1[24];
    snprintf(line1, sizeof(line1), "R:%02d  Y:%02d  G:%02d", draft_red, draft_yellow, draft_green);
    lcd_print_line(0, header);
    lcd_print_line(1, line1);

    uint32_t delay_ticks = duration_ms / TIMER_CYCLE;
    if (delay_ticks == 0) delay_ticks = 1;

    notice_task_id = SCH_Add_Task(task_notice_timeout, delay_ticks, 0); // Period = 0 -> one-shot task
    if (notice_task_id == NO_TASK_ID) {
        task_notice_timeout();
    }
}

void fsm_init(void) {
    fsm_state = STATE_INIT;
    enter_auto_mode();
}
