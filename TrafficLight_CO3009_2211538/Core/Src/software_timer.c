#include "software_timer.h"

static uint32_t timer_counter[MAX_TIMERS] = {0};
static uint8_t  timer_flag[MAX_TIMERS]    = {0};

/**
 * @brief  Khởi tạo thời gian đếm ngược cho một kênh timer mềm
 * @param  index: Chỉ số kênh (0 .. MAX_TIMERS - 1)
 * @param  duration_ms: Thời gian tính bằng mili-giây (bội số của 10 ms)
 */
void setTimer(uint8_t index, uint32_t duration_ms) {
    if (index >= MAX_TIMERS) return;

    uint32_t ticks = duration_ms / TIMER_CYCLE;
    if (ticks == 0 && duration_ms > 0) {
        ticks = 1;
    }

    timer_counter[index] = ticks;
    timer_flag[index]    = 0;
}

/**
 * @brief  Dừng và xóa cờ của một kênh timer mềm (dùng khi chuyển chế độ)
 */
void stopTimer(uint8_t index) {
    if (index >= MAX_TIMERS) return;

    timer_counter[index] = 0;
    timer_flag[index]    = 0;
}

/**
 * @brief  Kiểm tra xem kênh timer đã hết giờ chưa (tự động xóa cờ sau khi đọc)
 * @param  index: Chỉ số kênh cần kiểm tra
 * @retval 1 nếu đã hết thời gian, 0 nếu đang đếm
 */
uint8_t isTimerExpired(uint8_t index) {
    if (index >= MAX_TIMERS) return 0;

    if (timer_flag[index] == 1) {
        timer_flag[index] = 0;
        return 1;
    }
    return 0;
}

/**
 * @brief  Task cập nhật các bộ đếm timer mềm, được Scheduler gọi định kỳ mỗi 10 ms
 */
void timerRun(void) {
    for (uint8_t i = 0; i < MAX_TIMERS; i++) {
        if (timer_counter[i] > 0) {
            timer_counter[i]--;
            if (timer_counter[i] == 0) {
                timer_flag[i] = 1;
            }
        }
    }
}

