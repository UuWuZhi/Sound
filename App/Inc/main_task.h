#ifndef SOUND_MAIN_TASK_H
#define SOUND_MAIN_TASK_H
#include <stdint.h>

void mainTaskInit(void);
void mainTaskLoop(void);
void TDOA_OnNewData(const uint16_t *buffer, uint16_t size);
#endif //SOUND_MAIN_TASK_H