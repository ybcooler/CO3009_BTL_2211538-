#include "scheduler.h"
#include <stddef.h>
#include <limits.h>

static sTask             SCH_tasks_G[SCH_MAX_TASKS];
static volatile uint8_t  SCH_count = 0;
static volatile uint32_t sch_overrun_ticks = 0;
static uint32_t          next_task_id = 1;
static uint32_t          current_running_task_id = NO_TASK_ID;
static uint8_t           current_task_deleted = 0;

/**
 * @brief  Vào vùng găng (tắt ngắt và lưu trạng thái PRIMASK) để bảo vệ Delta-Queue
 */
static inline uint32_t sch_enter_critical(void) {
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    return primask;
}

/**
 * @brief  Thoát vùng găng (khôi phục trạng thái PRIMASK trước đó)
 */
static inline void sch_exit_critical(uint32_t primask) {
    __set_PRIMASK(primask);
}

/**
 * @brief  Hàm nội bộ chèn task vào Delta-Queue (PHẢI gọi bên trong vùng găng)
 * @note   Bất biến:
 *         - Với phần tử đầu (pos == 0): RunMe == 1 <=> Delay == 0
 *         - Với mọi phần tử sau (pos > 0): RunMe luôn bằng 0
 */
static uint32_t SCH_Insert_Task_Locked(void (*pFunc)(void), uint32_t DELAY, uint32_t PERIOD, uint32_t id) {
    if (SCH_count >= SCH_MAX_TASKS || pFunc == NULL) {
        return NO_TASK_ID;
    }

    uint32_t sum_delay = 0;
    uint8_t  pos = 0;

    // Tìm vị trí chèn sao cho tổng độ trễ tích lũy vẫn tăng dần
    while (pos < SCH_count) {
        if (sum_delay + SCH_tasks_G[pos].Delay > DELAY) {
            break;
        }
        sum_delay += SCH_tasks_G[pos].Delay;
        pos++;
    }

    uint32_t rel_delay = DELAY - sum_delay;

    // Cập nhật độ trễ tương đối của task đứng ngay sau và dịch mảng sang phải
    if (pos < SCH_count) {
        SCH_tasks_G[pos].Delay -= rel_delay;
        for (uint8_t i = SCH_count; i > pos; i--) {
            SCH_tasks_G[i] = SCH_tasks_G[i - 1];
        }
    }

    SCH_tasks_G[pos].pTask  = pFunc;
    SCH_tasks_G[pos].Delay  = rel_delay;
    SCH_tasks_G[pos].Period = PERIOD;
    SCH_tasks_G[pos].RunMe  = (pos == 0 && rel_delay == 0) ? 1 : 0;
    SCH_tasks_G[pos].TaskID = id;
    SCH_count++;

    return id;
}

/**
 * @brief  Khởi tạo bộ lập lịch
 */
void SCH_Init(void) {
    uint32_t primask = sch_enter_critical();

    SCH_count = 0;
    sch_overrun_ticks = 0;
    next_task_id = 1;
    current_running_task_id = NO_TASK_ID;
    current_task_deleted = 0;

    for (uint8_t i = 0; i < SCH_MAX_TASKS; i++) {
        SCH_tasks_G[i].pTask  = NULL;
        SCH_tasks_G[i].Delay  = 0;
        SCH_tasks_G[i].Period = 0;
        SCH_tasks_G[i].RunMe  = 0;
        SCH_tasks_G[i].TaskID = NO_TASK_ID;
    }

    sch_exit_critical(primask);
}

/**
 * @brief  Thêm một task mới vào scheduler (DELAY và PERIOD tính bằng số tick 10ms)
 */
uint32_t SCH_Add_Task(void (*pFunc)(void), uint32_t DELAY, uint32_t PERIOD) {
    if (pFunc == NULL) {
        return NO_TASK_ID;
    }

    uint32_t primask = sch_enter_critical();
    if (SCH_count >= SCH_MAX_TASKS) {
        sch_exit_critical(primask);
        return NO_TASK_ID;
    }

    uint32_t assigned_id = next_task_id++;
    if (next_task_id == NO_TASK_ID) {
        next_task_id = 1;
    }

    uint32_t result = SCH_Insert_Task_Locked(pFunc, DELAY, PERIOD, assigned_id);
    sch_exit_critical(primask);
    return result;
}

/**
 * @brief  Xóa một task bất kỳ theo TaskID mà không làm sai lệch thời điểm các task còn lại
 * @retval 1 nếu xóa thành công, 0 nếu không tìm thấy TaskID
 */
uint8_t SCH_Delete_Task(uint32_t taskID) {
    if (taskID == NO_TASK_ID) {
        return 0;
    }

    uint32_t primask = sch_enter_critical();

    // Hỗ trợ trường hợp một task định kỳ tự xóa chính mình khi đang thực thi
    if (taskID == current_running_task_id) {
        current_task_deleted = 1;
        sch_exit_critical(primask);
        return 1;
    }

    if (SCH_count == 0) {
        sch_exit_critical(primask);
        return 0;
    }

    uint8_t pos = 0;
    while (pos < SCH_count && SCH_tasks_G[pos].TaskID != taskID) {
        pos++;
    }

    if (pos >= SCH_count) {
        sch_exit_critical(primask);
        return 0;
    }

    // Cộng dồn thời gian chờ của task bị xóa cho task đứng kế sau nó
    if (pos + 1 < SCH_count) {
        SCH_tasks_G[pos + 1].Delay += SCH_tasks_G[pos].Delay;
    }

    for (uint8_t i = pos; i < SCH_count - 1; i++) {
        SCH_tasks_G[i] = SCH_tasks_G[i + 1];
    }

    SCH_count--;
    SCH_tasks_G[SCH_count].pTask  = NULL;
    SCH_tasks_G[SCH_count].Delay  = 0;
    SCH_tasks_G[SCH_count].Period = 0;
    SCH_tasks_G[SCH_count].RunMe  = 0;
    SCH_tasks_G[SCH_count].TaskID = NO_TASK_ID;

    // Duy trì bất biến cho phần tử đầu mới nếu xóa tại vị trí 0
    if (pos == 0 && SCH_count > 0) {
        SCH_tasks_G[0].RunMe = (SCH_tasks_G[0].Delay == 0) ? 1 : 0;
    }

    sch_exit_critical(primask);
    return 1;
}

/**
 * @brief  Cập nhật bộ đếm mỗi tick 10ms trong ngắt TIM2 - Độ phức tạp O(1)
 */
void SCH_Update(void) {
    if (SCH_count == 0) return;

    if (SCH_tasks_G[0].Delay > 0) {
        SCH_tasks_G[0].Delay--;
        if (SCH_tasks_G[0].Delay == 0) {
            SCH_tasks_G[0].RunMe = 1;
        }
    } else {
        // Task đầu đã sẵn sàng (Delay == 0); ghi nhận tick để bù ở Dispatch, tránh trôi thời gian
        SCH_tasks_G[0].RunMe = 1;
        if (sch_overrun_ticks < UINT32_MAX) {
            sch_overrun_ticks++;
        }
    }
}

/**
 * @brief  Thực thi các task đã đến hạn trong vòng lặp chính while(1)
 */
void SCH_Dispatch_Tasks(void) {
    while (1) {
        uint32_t primask = sch_enter_critical();

        // Bù tick (nếu có) khi phần tử đầu đang có Delay > 0
        while (SCH_count > 0 && SCH_tasks_G[0].RunMe == 0 && sch_overrun_ticks > 0) {
            if (SCH_tasks_G[0].Delay > 0) {
                SCH_tasks_G[0].Delay--;
                sch_overrun_ticks--;
            }
            if (SCH_tasks_G[0].Delay == 0) {
                SCH_tasks_G[0].RunMe = 1;
            }
        }

        if (SCH_count == 0 || SCH_tasks_G[0].RunMe == 0) {
            sch_exit_critical(primask);
            break;
        }

        sTask current_task = SCH_tasks_G[0];

        // Lấy task khỏi đầu hàng đợi
        for (uint8_t i = 0; i < SCH_count - 1; i++) {
            SCH_tasks_G[i] = SCH_tasks_G[i + 1];
        }
        SCH_count--;
        SCH_tasks_G[SCH_count].pTask  = NULL;
        SCH_tasks_G[SCH_count].Delay  = 0;
        SCH_tasks_G[SCH_count].Period = 0;
        SCH_tasks_G[SCH_count].RunMe  = 0;
        SCH_tasks_G[SCH_count].TaskID = NO_TASK_ID;

        // Nếu task kế tiếp có độ trễ tương đối bằng 0, đánh dấu sẵn sàng chạy ngay trong cùng tick
        if (SCH_count > 0 && SCH_tasks_G[0].Delay == 0) {
            SCH_tasks_G[0].RunMe = 1;
        }

        current_running_task_id = current_task.TaskID;
        current_task_deleted = 0;
        sch_exit_critical(primask);

        // Thực thi hàm của task ngoài vùng găng để không chặn ngắt TIM2
        if (current_task.pTask != NULL) {
            (*current_task.pTask)();
        }

        // Nếu là task định kỳ (Period > 0) và chưa bị xóa thì chèn lại; one-shot (Period == 0) tự hủy
        primask = sch_enter_critical();
        uint8_t was_deleted = current_task_deleted;
        current_running_task_id = NO_TASK_ID;
        current_task_deleted = 0;

        if (current_task.Period > 0 && !was_deleted) {
            SCH_Insert_Task_Locked(current_task.pTask, current_task.Period, current_task.Period, current_task.TaskID);
        }
        sch_exit_critical(primask);
    }
}
