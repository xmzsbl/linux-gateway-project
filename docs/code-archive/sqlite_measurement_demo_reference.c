#include <stdio.h>
#include <sqlite3.h>
#include "v1_protocol.h"

/* 保存一张测量单：成功返回0，失败返回1；连接由main管理。 */
static int save_measurement(sqlite3 *db, const struct Measurement *m)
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

int main(void)
{
    sqlite3 *db = NULL;
    int rc = sqlite3_open_v2("gateway_storage_lab.db", &db,
                             SQLITE_OPEN_READWRITE, NULL);
    if (rc != SQLITE_OK)
    {
        fprintf(stderr, "open: %s\n",
                db != NULL ? sqlite3_errmsg(db) : sqlite3_errstr(rc));
        if (db != NULL) sqlite3_close(db);
        return 1;
    }

    /* 手工准备的测试单，不冒充设备实际解析结果。 */
    const struct Measurement sample = {
        .device_id = 1,
        .sequence = 3,
        .temperature_tenths = -53,
        .status = 0
    };

    int exit_status = save_measurement(db, &sample);
    if (exit_status == 0)
    {
        printf("saved: id=%lld device=%u seq=%u temperature=%.1f status=%u\n",
               (long long)sqlite3_last_insert_rowid(db),
               (unsigned int)sample.device_id,
               (unsigned int)sample.sequence,
               sample.temperature_tenths / 10.0,
               (unsigned int)sample.status);
    }

    rc = sqlite3_close(db);
    if (rc != SQLITE_OK)
    {
        fprintf(stderr, "close: %s\n", sqlite3_errstr(rc));
        exit_status = 1;
    }
    return exit_status;
}
