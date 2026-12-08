/* 上位机 demo：只调用一个接口 */
#include "tg_alarm.h"
#include <stdio.h>

int main(void)
{
    int r = tg_alarm_start();
    printf("tg_alarm_start() = %d\n", r);
    return r == 0 ? 0 : 1;
}
