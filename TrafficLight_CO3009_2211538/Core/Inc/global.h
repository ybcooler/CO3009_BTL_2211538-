#ifndef INC_GLOBAL_H_
#define INC_GLOBAL_H_

#include "main.h"

// Giới hạn thời gian hợp lệ (giây)
#define TIME_DEFAULT_RED        5
#define TIME_DEFAULT_YELLOW     2
#define TIME_DEFAULT_GREEN      3

#define TIME_MIN_EDIT           1
#define TIME_MAX_EDIT           99
#define TIME_MIN_RED            2
#define TIME_MAX_YELLOW_GREEN   98

// Tập hợp tất cả trạng thái của 3 máy trạng thái (Automatic, Manual, Tuning)
typedef enum {
    STATE_INIT = 0,

    // 1. Máy trạng thái tự động (fsm_automatic)
    AUTO_RED1_GREEN2,
    AUTO_RED1_YELLOW2,
    AUTO_GREEN1_RED2,
    AUTO_YELLOW1_RED2,

    // 2. Máy trạng thái điều khiển bằng tay (fsm_manual)
    MAN_RED1_GREEN2,
    MAN_RED1_YELLOW2,
    MAN_GREEN1_RED2,
    MAN_YELLOW1_RED2,

    // 3. Máy trạng thái chỉnh thời gian (fsm_tuning)
    TUN_SET_RED,
    TUN_SET_YELLOW,
    TUN_SET_GREEN,
    TUN_NOTICE
} SystemState_t;

typedef enum {
    NOTICE_NONE = 0,
    NOTICE_SAVED,
    NOTICE_ERROR,
    NOTICE_RESET
} NoticeType_t;

// Biến toàn cục dùng chung giữa các FSM
extern SystemState_t fsm_state;

extern int time_red;
extern int time_yellow;
extern int time_green;

extern int draft_red;
extern int draft_yellow;
extern int draft_green;

extern int counter_road1;
extern int counter_road2;
extern uint8_t blink_status;

// Các hàm chuyển đổi chế độ và hiển thị dùng chung
void         fsm_init(void);
void         enter_auto_mode(void);
void         enter_manual_mode(void);
void         enter_tuning_mode(SystemState_t target_mode, uint8_t reset_drafts);
void         enter_tuning_notice(NoticeType_t type, const char *header,
                                 SystemState_t next_state, uint8_t reset_drafts,
                                 uint32_t duration_ms);
void         finish_tuning_notice_now(void);
void         cancel_notice_task(void);
NoticeType_t get_current_notice_type(void);

void         display_auto_lcd(void);
void         display_tuning_lcd(void);

#endif /* INC_GLOBAL_H_ */
