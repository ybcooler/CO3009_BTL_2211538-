#ifndef INC_SCHEDULER_H_
#define INC_SCHEDULER_H_

#include "main.h"

#define SCH_MAX_TASKS   15      // Số lượng task tối đa chạy đồng thời
#define NO_TASK_ID      0       // Mã trả về khi thêm/xóa task thất bại

typedef struct {
    void     (*pTask)(void);    // Con trỏ tới hàm thực thi của task
    uint32_t Delay;             // Số tick (10ms) còn lại tương đối so với task đứng trước
    uint32_t Period;            // Chu kỳ lặp lại (tick); bằng 0 nếu là one-shot task
    uint8_t  RunMe;             // Cờ báo hiệu task đã đến hạn thực thi
    uint32_t TaskID;            // Mã định danh duy nhất của task
} sTask;

void     SCH_Init(void);
uint32_t SCH_Add_Task(void (*pFunc)(void), uint32_t DELAY, uint32_t PERIOD);
uint8_t  SCH_Delete_Task(uint32_t taskID);
void     SCH_Update(void);
void     SCH_Dispatch_Tasks(void);

#endif /* INC_SCHEDULER_H_ */
