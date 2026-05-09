#include "ui_screen.h"
#include <stdio.h>
#include <string.h>
#include "u8g2_hal.h"
#include "math.h"

static u8g2_t u8g2;
static uint8_t initialized = 0;

// 静态存储上一帧数据，用于动态擦除
static int16_t last_angle = -1;
static float last_distance = -1.0f;
static uint8_t last_valid = 0;
static uint8_t last_sound_present = 0;

// 坐标宏
#define SCREEN_W 128
#define SCREEN_H 64
#define RADAR_CX 32
#define RADAR_CY 32
#define RADAR_R  28
#define SEP_X    64        // 分割线 x 坐标
#define TEXT_AREA_START_X 68
#define ANGLE_LABEL_X 70
#define ANGLE_VAL_X  110
#define DIST_LABEL_X 70
#define DIST_VAL_X   110
#define ANGLE_Y 12
#define DIST_Y  45
#define POINTER_LEN 22

static void draw_static_background(void) {
    u8g2_ClearBuffer(&u8g2);
    // 外框
    u8g2_DrawFrame(&u8g2, 0, 0, SCREEN_W, SCREEN_H);
    // 垂直分割线
    u8g2_DrawLine(&u8g2, SEP_X, 0, SEP_X, SCREEN_H);
    // 水平分割线 (可选)
    u8g2_DrawLine(&u8g2, SEP_X+2, 32, SCREEN_W-2, 32);
    // 圆盘
    u8g2_DrawCircle(&u8g2, RADAR_CX, RADAR_CY, RADAR_R, U8G2_DRAW_ALL);
    u8g2_DrawDisc(&u8g2, RADAR_CX, RADAR_CY, 2, U8G2_DRAW_ALL);
    // 刻度线 ...
    u8g2_DrawLine(&u8g2, RADAR_CX, RADAR_CY-RADAR_R, RADAR_CX, RADAR_CY-RADAR_R+4);
    u8g2_DrawLine(&u8g2, RADAR_CX, RADAR_CY+RADAR_R-4, RADAR_CX, RADAR_CY+RADAR_R);
    u8g2_DrawLine(&u8g2, RADAR_CX-RADAR_R, RADAR_CY, RADAR_CX-RADAR_R+4, RADAR_CY);
    u8g2_DrawLine(&u8g2, RADAR_CX+RADAR_R-4, RADAR_CY, RADAR_CX+RADAR_R, RADAR_CY);
    // 标签文字 (静态)
    u8g2_SetFont(&u8g2, u8g2_font_6x10_tf);
    u8g2_DrawUTF8(&u8g2, ANGLE_LABEL_X, ANGLE_Y-2, "Angle:");
    u8g2_DrawUTF8(&u8g2, DIST_LABEL_X, DIST_Y-2, "Dist:");
    // 单位/后缀 (静态)
    // u8g2_DrawUTF8(&u8g2, 10, 10, ""); // 无需额外
    u8g2_SendBuffer(&u8g2);
}

void UI_Init(void) {
    if (!initialized) {
        u8g2_Init(&u8g2, 0x78);
        initialized = 1;
        draw_static_background();
    }
}

void UI_UpdateDirection(float angle, float distance, uint8_t valid, uint8_t sound_present) {
    if (!initialized) return;

    // 如果角度整数部分没变，且距离整数部分没变，且有效状态没变，则跳过（避免重复擦写）
    int16_t curr_angle_int = (int16_t)angle;
    int16_t curr_dist_int = (int16_t)(distance + 0.5f);
    if (curr_angle_int == last_angle && curr_dist_int == (uint16_t)last_distance &&
        valid == last_valid && sound_present == last_sound_present) {
        return;
    }

    // 1. 清除旧指针：用背景色在旧角度位置画线
    if (last_angle >= 0) {
        u8g2_SetDrawColor(&u8g2, 0);  // 设置背景色（白色）
        float rad = (float)last_angle * 3.14159f / 180.0f;
        int16_t x_end = RADAR_CX + (int16_t)(POINTER_LEN * cosf(rad));
        int16_t y_end = RADAR_CY + (int16_t)(POINTER_LEN * sinf(rad));
        u8g2_DrawLine(&u8g2, RADAR_CX, RADAR_CY, x_end, y_end);
        u8g2_DrawDisc(&u8g2, x_end, y_end, 2, U8G2_DRAW_ALL);
        u8g2_SetDrawColor(&u8g2, 1);  // 恢复前景色
    }

    // 2. 清除动态文本区域，避免状态切换残影
    u8g2_SetDrawColor(&u8g2, 0);
    u8g2_DrawBox(&u8g2, TEXT_AREA_START_X, 1, SCREEN_W - TEXT_AREA_START_X - 1, SCREEN_H - 2);
    u8g2_SetDrawColor(&u8g2, 1);
    u8g2_DrawLine(&u8g2, SEP_X, 0, SEP_X, SCREEN_H);
    u8g2_DrawLine(&u8g2, SEP_X + 2, 32, SCREEN_W - 2, 32);
    u8g2_SetFont(&u8g2, u8g2_font_6x10_tf);
    u8g2_DrawUTF8(&u8g2, ANGLE_LABEL_X, ANGLE_Y-2, "Angle:");
    u8g2_DrawUTF8(&u8g2, DIST_LABEL_X, DIST_Y-2, "Dist:");

    // 3. 画新指针（如果有效）
    if (valid) {
        float rad = angle * 3.14159f / 180.0f;
        int16_t x_end = RADAR_CX + (int16_t)(POINTER_LEN * cosf(rad));
        int16_t y_end = RADAR_CY + (int16_t)(POINTER_LEN * sinf(rad));
        u8g2_DrawLine(&u8g2, RADAR_CX, RADAR_CY, x_end, y_end);
        u8g2_DrawDisc(&u8g2, x_end, y_end, 2, U8G2_DRAW_ALL);
    }

    // 4. 无角度解时按声音状态显示提示文案
    if (!valid) {
        u8g2_SetFont(&u8g2, u8g2_font_6x10_tf);
        if (sound_present) {
            u8g2_DrawUTF8(&u8g2, ANGLE_LABEL_X, ANGLE_Y+10, "Solving...");
            u8g2_DrawUTF8(&u8g2, DIST_LABEL_X, DIST_Y+10, "Hold source");
        } else {
            u8g2_DrawUTF8(&u8g2, ANGLE_LABEL_X, ANGLE_Y+10, "No Signal");
            u8g2_DrawUTF8(&u8g2, DIST_LABEL_X, DIST_Y+10, "No Signal");
        }
    } else
    {
        // 5. 写新数字
        char angle_str[8];
        snprintf(angle_str, sizeof(angle_str), "%3d°", (int)angle);
        char dist_str[16];
        if (distance < 0.0f) {
            snprintf(dist_str, sizeof(dist_str), "N/A");
        } else if (distance < 100.0f) {
            snprintf(dist_str, sizeof(dist_str), "%.0f cm", distance);
        } else {
            snprintf(dist_str, sizeof(dist_str), "%.1f m", distance / 100.0f);
        }
        u8g2_SetFont(&u8g2, u8g2_font_7x13_tf);
        u8g2_DrawUTF8(&u8g2, ANGLE_VAL_X, ANGLE_Y, angle_str);
        u8g2_DrawUTF8(&u8g2, DIST_VAL_X, DIST_Y, dist_str);
    }

    u8g2_SendBuffer(&u8g2);

    // 更新备份
    last_angle = curr_angle_int;
    last_distance = curr_dist_int;
    last_valid = valid;
    last_sound_present = sound_present;
}
