#ifndef __HMI_H
#define __HMI_H

#include "stm32f10x.h"

/* 淘晶驰 TJC 串口屏，USART3（PB10/PB11），115200 8N1
 * 对象约定：t0 状态、t2 方向、t3 提示、t4 目标转速、n0 实际转速
 *           b0 正转、b1 反转、b2 停止、b3 急停、b4 下发
 */
void HMI_Init(void);
void HMI_Task(void);
void HMI_Report(void);

#endif
