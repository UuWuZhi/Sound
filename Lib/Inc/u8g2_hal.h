//
// Created by UuWuZhi on 2026/3/8.
//

#ifndef TESTPROJECT_U8G2_HAL_H
#define TESTPROJECT_U8G2_HAL_H

#include "u8g2.h"
#include "i2c.h"

uint8_t u8x8_byte_stm32_hw_i2c(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr);
uint8_t u8x8_gpio_and_delay_stm32(u8x8_t *u8x8, uint8_t msg, uint8_t arg_int, void *arg_ptr);
void u8g2_Init(u8g2_t *u8g2, uint8_t addr);
void u8g2_ClearAndSend(u8g2_t *u8g2);

#endif //TESTPROJECT_U8G2_HAL_H