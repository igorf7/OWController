/*!
 \file   scheduler.c
 \date   December-2022 (created)
 \brief  task scheduler module
*/
#include "scheduler.h"

/* Task queue */
static QueueItem_t TaskQueue[TASK_QUEUE_SIZE];
/* Queue pointers are shared between the ISR (PutTask) and the main loop */
static QueueItem_t *volatile writePointer = NULL;
static QueueItem_t *volatile readPointer = NULL;
/* Pointer to background task */
static void (*BackgroundTask)(void);

/*!
 \brief Initializes the task queue
 \param Background task callback
 */
void InitTaskSheduler(void (*callback)(void))
{
	uint32_t i;
    
    BackgroundTask = callback;
	
    for(i = 0; i < TASK_QUEUE_SIZE; i++) {
		TaskQueue[i].taskfunc = NULL;
		TaskQueue[i].argument = NULL;
		TaskQueue[i].next = &TaskQueue[(i + 1) % TASK_QUEUE_SIZE];
	}
	writePointer = readPointer = &TaskQueue[0]; // initialize pointers
}

/*!
 \brief Puts a task to the queue for processing
 \param task to processing
 \param argument of the task
 */
void PutTask(void (*task)(void*), void *arg)
{
	uint32_t primask = __get_PRIMASK();

	__disable_irq();
	writePointer->taskfunc = task;
	writePointer->argument = arg;
	writePointer = writePointer->next;
	if (writePointer == readPointer) {
		/* Queue overflow: drop the oldest task. The owner of its argument
		   is responsible for releasing it - the scheduler does not know
		   how to free an opaque pointer. */
		readPointer = readPointer->next;
	}
	if (!primask) {
		__enable_irq();
	}
}

/*!
 \brief Manages the launch of tasks
 */
void RunTaskSheduler(void)
{
    void (*task)(void*) = NULL;
    void *arg = NULL;
    uint32_t primask;

    primask = __get_PRIMASK();
    __disable_irq();

    if (writePointer == readPointer) { // checks the task queue is empty or not
        if (!primask) {
            __enable_irq();
        }
        BackgroundTask();  // run backgroud task
        return;
    }

    /* Take the item and advance the pointer atomically, so PutTask() cannot
       race with the advance while the task itself runs outside the critical
       section. */
    task = readPointer->taskfunc;
    arg = readPointer->argument;
    readPointer = readPointer->next;

    if (!primask) {
        __enable_irq();
    }

    if (task != NULL) {
        task(arg);
    }
}
