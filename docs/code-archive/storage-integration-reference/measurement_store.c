#include <stdio.h>
#include "measurement_store.h"

/* 保存一张测量单：成功返回0，失败返回1；连接由main管理。 */
int save_measurement(sqlite3 *db, const struct Measurement *m)
{
    if (db == NULL || m == NULL)
    {
        fprintf(stderr, "save: invalid argument\n");
        return 1;
    }

    sqlite3_stmt *stmt = NULL;
    int result = 1;
    const char *sql =
        "INSERT INTO measurements "
        "(device_id, sequence, temperature_tenths, status) "
        "VALUES (?, ?, ?, ?);";

    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) goto error;

    rc = sqlite3_bind_int(stmt, 1, m->device_id);
    if (rc != SQLITE_OK) goto error;
    rc = sqlite3_bind_int(stmt, 2, m->sequence);
    if (rc != SQLITE_OK) goto error;
    rc = sqlite3_bind_int(stmt, 3, m->temperature_tenths);
    if (rc != SQLITE_OK) goto error;
    rc = sqlite3_bind_int(stmt, 4, m->status);
    if (rc != SQLITE_OK) goto error;

    rc = sqlite3_step(stmt);
    if (rc != SQLITE_DONE) goto error;

    result = 0;
    goto cleanup;

error:
    fprintf(stderr, "save: %s\n", sqlite3_errmsg(db));
cleanup:
    if (stmt != NULL)
    {
        rc = sqlite3_finalize(stmt);
        if (rc != SQLITE_OK)
        {
            fprintf(stderr, "finalize: %s\n", sqlite3_errstr(rc));
            result = 1;
        }
    }
    return result;
}

