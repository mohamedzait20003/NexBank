#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utils/logger.h"
#include "db/db_appointment.h"
#include "utils/error_codes.h"


static const char *appt_stat_str(AppointmentStatus s) {
    static const char *n[] = {
        "requested",
        "confirmed",
        "cancelled",
        "completed"
    };

    return (s>=0 && s<=APPT_COMPLETED) ? n[s] : "requested";
}

static const char *meet_str(MeetingType m) {
    if (m == MEET_VIDEO) 
        return "video";

    if (m == MEET_PHONE)
        return "phone";

    return "in_person";
}

static AppointmentStatus parse_appt_stat(const char *s) {
    if (!s) 
        return APPT_REQUESTED;

    if (strcmp(s,"confirmed") ==0)
        return APPT_CONFIRMED;

    if (strcmp(s,"cancelled") ==0)
        return APPT_CANCELLED;

    if (strcmp(s,"completed") ==0)
        return APPT_COMPLETED;

    return APPT_REQUESTED;
}

int db_appointment_request(MYSQL *conn, const Appointment *a) {
    const char *sql = "INSERT INTO appointments (user_id,subject,notes,requested_at,meeting_type) VALUES (?,?,?,FROM_UNIXTIME(?),?)";
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    
    if (!stmt) 
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND b[5]; memset(b, 0, sizeof(b));

    unsigned long uid = a->user_id;

    b[0].buffer_type = MYSQL_TYPE_LONG;
    b[0].buffer = &uid;
    b[0].is_unsigned = 1;

    unsigned long sublen = strlen(a->subject), nlen = strlen(a->notes);

    b[1].buffer_type = MYSQL_TYPE_STRING;
    b[1].buffer = (void*)a->subject;
    b[1].length = &sublen;

    b[2].buffer_type = MYSQL_TYPE_STRING;
    b[2].buffer = (void*)a->notes;
    b[2].length = &nlen;

    long long req_ts = (long long)a->requested_at;
    b[3].buffer_type = MYSQL_TYPE_LONGLONG;
    b[3].buffer = &req_ts;

    const char *mt = meet_str(a->meeting_type); 
    unsigned long mtlen = strlen(mt);

    b[4].buffer_type = MYSQL_TYPE_STRING;
    b[4].buffer = (void*)mt;
    b[4].length = &mtlen;

    mysql_stmt_bind_param(stmt, b);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    mysql_stmt_close(stmt);
    return rc;
}

static int fetch_appointments(MYSQL *conn, const char *where, uint32_t uid, Appointment *out, int *count) {
    char sql[512];
    snprintf(sql, sizeof(sql), "SELECT a.appointment_id,a.user_id,a.admin_id,a.subject,a.notes, UNIX_TIMESTAMP(a.requested_at),UNIX_TIMESTAMP(a.scheduled_at),"
        "a.status,a.meeting_type,u.username"
        " FROM appointments a LEFT JOIN users u ON a.user_id=u.user_id"
        " %s ORDER BY a.created_at DESC LIMIT 200", where
    );

    MYSQL_STMT *stmt = mysql_stmt_init(conn);

    if (!stmt) 
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt); return BANK_ERR_DB;
    }

    if (uid > 0) {
        MYSQL_BIND ib; memset(&ib, 0, sizeof(ib));
        unsigned long v = uid;
        ib.buffer_type = MYSQL_TYPE_LONG; ib.buffer = &v; ib.is_unsigned = 1;
        mysql_stmt_bind_param(stmt, &ib);
    }

    if (mysql_stmt_execute(stmt)) { 
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    char col[10][2049]; 
    my_bool isn[10];
    unsigned long cl[10];

    MYSQL_BIND ob[10]; 
    memset(ob, 0, sizeof(ob));

    for (int i = 0; i < 10; i++) {
        ob[i].buffer_type = MYSQL_TYPE_STRING;
        ob[i].buffer = col[i];
        ob[i].buffer_length = 2049;
        ob[i].is_null = &isn[i];
        ob[i].length = &cl[i];
    }

    mysql_stmt_bind_result(stmt, ob);
    mysql_stmt_store_result(stmt);
    int n = 0;

    while (mysql_stmt_fetch(stmt) == 0) {
        Appointment *ap = &out[n++];
        memset(ap, 0, sizeof(*ap));

        if (!isn[0]) 
            ap->appointment_id = (uint32_t)atoi(col[0]);

        if (!isn[1]) 
            ap->user_id = (uint32_t)atoi(col[1]);

        if (!isn[2]) 
            ap->admin_id = (uint32_t)atoi(col[2]);

        if (!isn[3]) 
            strncpy(ap->subject, col[3], 255);

        if (!isn[4]) 
            strncpy(ap->notes, col[4], 2047);

        if (!isn[5])
            ap->requested_at = (time_t)atoll(col[5]);

        if (!isn[6]) 
            ap->scheduled_at = (time_t)atoll(col[6]);

        if (!isn[7]) 
            ap->status = parse_appt_stat(col[7]);

        if (!isn[9])
            strncpy(ap->username, col[9], 64);
    }

    *count = n;
    mysql_stmt_close(stmt);
    return BANK_OK;
}

int db_appointment_get_by_user(MYSQL *conn, uint32_t uid, Appointment *out, int *count) {
    return fetch_appointments(conn, "WHERE a.user_id=?", uid, out, count);
}
int db_appointment_get_all(MYSQL *conn, Appointment *out, int *count) {
    return fetch_appointments(conn, "", 0, out, count);
}

int db_appointment_update_status(MYSQL *conn, uint32_t appointment_id, AppointmentStatus status, uint32_t admin_id, time_t scheduled_at) {
    const char *sql = "UPDATE appointments SET status=?,admin_id=?, scheduled_at=IF(?>'0',FROM_UNIXTIME(?),scheduled_at) WHERE appointment_id=?";
   
    MYSQL_STMT *stmt = mysql_stmt_init(conn);

    if (!stmt) 
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND b[5];
    memset(b, 0, sizeof(b));

    const char *ss = appt_stat_str(status);
    unsigned long slen = strlen(ss);

    b[0].buffer_type = MYSQL_TYPE_STRING;
    b[0].buffer = (void*)ss;
    b[0].length = &slen;

    unsigned long aid = admin_id;
    b[1].buffer_type = MYSQL_TYPE_LONG;
    b[1].buffer = &aid;
    b[1].is_unsigned = 1;

    long long ts = (long long)scheduled_at;

    b[2].buffer_type = MYSQL_TYPE_LONGLONG;
    b[2].buffer = &ts;

    b[3].buffer_type = MYSQL_TYPE_LONGLONG;
    b[3].buffer = &ts;

    unsigned long apid = appointment_id;

    b[4].buffer_type = MYSQL_TYPE_LONG;
    b[4].buffer = &apid;
    b[4].is_unsigned = 1;

    mysql_stmt_bind_param(stmt, b);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    mysql_stmt_close(stmt);
    return rc;
}
