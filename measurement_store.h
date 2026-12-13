#ifndef MEASUREMENT_STORE_H
#define MEASUREMENT_STORE_H
#include <sqlite3.h>
#include "v1_protocol.h"
/* 借用连接和测量单；本函数只释放自己准备的SQL语句。 */
int save_measurement(sqlite3 *db, const struct Measurement *m);
#endif
