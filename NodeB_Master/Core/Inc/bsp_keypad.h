#ifndef __BSP_KEYPAD_H
#define __BSP_KEYPAD_H

#include "main.h"

/* 非阻塞扫描 4x4 矩阵键盘，有新按键按下时返回 ASCII 字符，否则返回 0 */
char Keypad_Scan(void);

#endif /* __BSP_KEYPAD_H */
