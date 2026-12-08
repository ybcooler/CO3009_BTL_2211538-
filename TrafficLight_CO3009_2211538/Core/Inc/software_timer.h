#ifndef INC_SOFTWARE_TIMER_H_
#define INC_SOFTWARE_TIMER_H_

#include "main.h"

#define TIMER_CYCLE     10      // Chu kỳ tick của Scheduler (TIM2) = 10 ms
#define MAX_TIMERS      4       // Số lượng kênh timer mềm tối đa

// Quy ước chỉ số các kênh Timer dùng trong toàn dự án
#define TIMER_TRAFFIC   0       // Kênh 0: Đếm ngược 1s cho đèn giao thông ở chế độ AUTO
#define TIMER_BLINK     1       // Kênh 1: Chớp tắt đèn 2Hz (250ms) ở chế độ TUNING

void    setTimer(uint8_t index, uint32_t duration_ms);
void    stopTimer(uint8_t index);
uint8_t isTimerExpired(uint8_t index);
void    timerRun(void);         // Task chạy định kỳ mỗi 10ms trên Scheduler

#endif /* INC_SOFTWARE_TIMER_H_ */
