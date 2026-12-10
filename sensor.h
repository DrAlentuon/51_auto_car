#ifndef __SENSOR_H__
#define __SENSOR_H__

#include "common.h"

void sensor_init(void);
u8   sensor_edge(void);       /* 1 = 检测到桌边/无地面反射 */
u8   sensor_obstacle(void);   /* 1 = 前方有障碍物 */
void sensor_check(void);      /* 触发则立即停车 */

#endif
