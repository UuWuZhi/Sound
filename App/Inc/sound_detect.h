#ifndef SOUND_SOUND_DETECTOR_H
#define SOUND_SOUND_DETECTOR_H

#include <stdint.h>

void SoundDetect_Init(void);
void SoundDetect_Process(const uint16_t *buffer, uint16_t size);
void SoundDetect_ProcessMulti(const uint16_t *ch0, const uint16_t *ch1,
                              const uint16_t *ch2, const uint16_t *ch3,
                              uint16_t size, float tdoa_confidence, uint8_t tdoa_valid);
uint8_t SoundDetect_IsSoundPresent(void);
void SoundDetect_SetThreshold(uint16_t threshold);
uint16_t SoundDetect_GetLastAmplitude(void);

#endif //SOUND_SOUND_DETECTOR_H
