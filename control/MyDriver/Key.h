/**
 * Key_Read 返回瞬时键值。0 表示所有按键均未按下，1 至 4 对应各输入口。持续按下时每次轮询都会返回键值。
 */
#include "main.h"

unsigned char Key_Read(void);
