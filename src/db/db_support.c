#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "db/db_support.h"
#include "utils/logger.h"
#include "utils/error_codes.h"

static const char *tcat_str(TicketCategory c) {
    static const char *s[] = {
        "account",
        "transaction",
        "loan",
        "investment",
        "technical",
        "other"
    };

    return (c>=0 && c<=TCAT_OTHER) ? s[c] : "other";
}

static const char *tpri_str(TicketPriority p) {
    static const char *s[] = {
        "low",
        "medium",
        "high",
        "critical"
    };

    return (p>=0 && p<=TPRI_CRITICAL) ? s[p] : "medium";
}

static const char *tstat_str(TicketStatus s) {
    static const char *n[] = {
        "open",
        "in_progress",
        "resolved",
        "closed"
    };

    return (s>=0 && s<=TSTAT_CLOSED) ? n[s] : "open";
}

static TicketStatus parse_tstat(const char *s) {
    if (!s) 
        return TSTAT_OPEN;

    if (strcmp(s,"in_progress") == 0)
        return TSTAT_IN_PROGRESS;

    if (strcmp(s,"resolved") == 0)
        return TSTAT_RESOLVED;

    if (strcmp(s,"closed") == 0)
        return TSTAT_CLOSED;
    
    return TSTAT_OPEN;
}

int db_ticket_create(MYSQL *conn, const SupportTicket *t) {
    const char *sql = "INSERT INTO support_tickets (user_id,subject,category,priority) VALUES (?,?,?,?)";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND b[4];
    memset(b, 0, sizeof(b));

    unsigned long uid = t->user_id;

    b[0].buffer_type = MYSQL_TYPE_LONG;
    b[0].buffer = &uid;
    b[0].is_unsigned = 1;

    unsigned long slen = strlen(t->subject), clen, plen;

    b[1].buffer_type = MYSQL_TYPE_STRING;
    b[1].buffer = (void*)t->subject;
    b[1].length = &slen;

    const char *cat = tcat_str(t->category); 
    clen = strlen(cat);

    b[2].buffer_type = MYSQL_TYPE_STRING;
    b[2].buffer = (void*)cat;
    b[2].length = &clen;

    const char *pri = tpri_str(t->priority); 
    plen = strlen(pri);

    b[3].buffer_type = MYSQL_TYPE_STRING;
    b[3].buffer = (void*)pri;
    b[3].length = &plen;

    mysql_stmt_bind_param(stmt, b);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    mysql_stmt_close(stmt);
    return rc;
}

static int fetch_tickets(MYSQL *conn, const char *where, uint32_t uid, SupportTicket *out, int *count) {
    char sql[512];

    snprintf(sql, sizeof(sql), "SELECT t.ticket_id,t.user_id,t.subject,t.category,t.priority,t.status,"
        "t.assigned_to,t.created_at,u.username FROM support_tickets t LEFT JOIN users u ON t.user_id=u.user_id"
        " %s ORDER BY t.created_at DESC LIMIT 200", where
    );

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    if (uid > 0) {
        MYSQL_BIND ib;
        memset(&ib, 0, sizeof(ib));
        unsigned long v = uid;

        ib.buffer_type = MYSQL_TYPE_LONG;
        ib.buffer = &v;
        ib.is_unsigned = 1;

        mysql_stmt_bind_param(stmt, &ib);
    }

    if (mysql_stmt_execute(stmt)) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    char col[9][256];
    my_bool isn[9];
    unsigned long cl[9];
    MYSQL_BIND ob[9];

    memset(ob, 0, sizeof(ob));

    for (int i = 0; i < 9; i++) {
        ob[i].buffer_type = MYSQL_TYPE_STRING;

        ob[i].buffer = col[i];
        ob[i].buffer_length = 256;
        ob[i].is_null = &isn[i];
        ob[i].length = &cl[i];
    }

    mysql_stmt_bind_result(stmt, ob);
    mysql_stmt_store_result(stmt);

    int n = 0;

    while (mysql_stmt_fetch(stmt) == 0) {
        SupportTicket *tk = &out[n++];
        memset(tk, 0, sizeof(*tk));

        if (!isn[0])
            tk->ticket_id = (uint32_t)atoi(col[0]);

        if (!isn[1])
            tk->user_id = (uint32_t)atoi(col[1]);

        if (!isn[2])
            strncpy(tk->subject, col[2], 255);

        if (!isn[5])
            tk->status = parse_tstat(col[5]);

        if (!isn[6])
            tk->assigned_to = (uint32_t)atoi(col[6]);

        if (!isn[8])
            strncpy(tk->username, col[8], 64);
    }

    *count = n;
    mysql_stmt_close(stmt);
    return BANK_OK;
}

int db_ticket_get_by_user(MYSQL *conn, uint32_t uid, SupportTicket *out, int *count) {
    return fetch_tickets(conn, "WHERE t.user_id=?", uid, out, count);
}
int db_ticket_get_all(MYSQL *conn, SupportTicket *out, int *count) {
    return fetch_tickets(conn, "", 0, out, count);
}

int db_ticket_update_status(MYSQL *conn, uint32_t ticket_id, TicketStatus status, uint32_t assigned_to) {
    const char *sql = "UPDATE support_tickets SET status=?,assigned_to=?, resolved_at=IF(?='resolved',NOW(),NULL) WHERE ticket_id=?";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND b[4];
    memset(b, 0, sizeof(b));

    const char *ss = tstat_str(status);
    unsigned long slen = strlen(ss);

    b[0].buffer_type = MYSQL_TYPE_STRING;
    b[0].buffer = (void*)ss;
    b[0].length = &slen;

    unsigned long at = assigned_to;
    my_bool at_null = (assigned_to == 0);

    b[1].buffer_type = MYSQL_TYPE_LONG;
    b[1].buffer = &at;
    b[1].is_unsigned = 1;
    b[1].is_null = &at_null;

    b[2].buffer_type = MYSQL_TYPE_STRING;
    b[2].buffer = (void*)ss;
    b[2].length = &slen;

    unsigned long tid = ticket_id;

    b[3].buffer_type = MYSQL_TYPE_LONG;
    b[3].buffer = &tid;
    b[3].is_unsigned = 1;

    mysql_stmt_bind_param(stmt, b);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    mysql_stmt_close(stmt);
    return rc;
}

int db_ticket_add_message(MYSQL *conn, const TicketMessage *msg) {
    const char *sql = "INSERT INTO ticket_messages (ticket_id,sender_id,message,is_internal_note) VALUES (?,?,?,?)";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND b[4];
    memset(b, 0, sizeof(b));

    unsigned long tid = msg->ticket_id, sid = msg->sender_id, mlen = strlen(msg->message);

    b[0].buffer_type = MYSQL_TYPE_LONG;
    b[0].buffer = &tid;
    b[0].is_unsigned = 1;

    b[1].buffer_type = MYSQL_TYPE_LONG;
    b[1].buffer = &sid;
    b[1].is_unsigned = 1;

    b[2].buffer_type = MYSQL_TYPE_STRING;
    b[2].buffer = (void*)msg->message;
    b[2].length = &mlen;

    int note = msg->is_internal_note;
    b[3].buffer_type = MYSQL_TYPE_LONG;
    b[3].buffer = &note;

    mysql_stmt_bind_param(stmt, b);
    int rc = mysql_stmt_execute(stmt) ? BANK_ERR_DB : BANK_OK;
    mysql_stmt_close(stmt);
    return rc;
}

int db_ticket_get_messages(MYSQL *conn, uint32_t ticket_id, TicketMessage *out, int *count) {
    const char *sql = "SELECT m.message_id,m.ticket_id,m.sender_id,u.username,m.message, m.is_internal_note,m.created_at FROM ticket_messages m LEFT JOIN users u ON m.sender_id=u.user_id WHERE m.ticket_id=? ORDER BY m.created_at ASC";
    
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt)
        return BANK_ERR_DB;

    if (mysql_stmt_prepare(stmt, sql, (unsigned long)strlen(sql))) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    MYSQL_BIND ib;
    memset(&ib, 0, sizeof(ib));

    unsigned long tid = ticket_id;

    ib.buffer_type = MYSQL_TYPE_LONG;
    ib.buffer = &tid;

    ib.is_unsigned = 1;
    mysql_stmt_bind_param(stmt, &ib);

    if (mysql_stmt_execute(stmt)) {
        mysql_stmt_close(stmt);
        return BANK_ERR_DB;
    }

    char col_s[5][256];
    char msg_buf[4097];

    my_bool isn[7];
    unsigned long cl[7];

    MYSQL_BIND ob[7];
    memset(ob, 0, sizeof(ob));

    for (int i = 0; i < 7; i++) {
        ob[i].buffer_type = MYSQL_TYPE_STRING;
        
        ob[i].buffer = col_s[i < 5 ? i : 0];
        ob[i].buffer_length = 256;
        ob[i].is_null = &isn[i];
        ob[i].length = &cl[i];
    }

    ob[4].buffer = msg_buf;
    ob[4].buffer_length = 4097;

    mysql_stmt_bind_result(stmt, ob);
    mysql_stmt_store_result(stmt);

    int n = 0;

    while (mysql_stmt_fetch(stmt) == 0) {
        TicketMessage *m = &out[n++];
        memset(m, 0, sizeof(*m));

        if (!isn[0])
            m->message_id = (uint32_t)atoi(col_s[0]);

        if (!isn[1])
            m->ticket_id = (uint32_t)atoi(col_s[1]);

        if (!isn[2])
            m->sender_id = (uint32_t)atoi(col_s[2]);

        if (!isn[3])
            strncpy(m->sender_name, col_s[3], 64);

        if (!isn[4])
            strncpy(m->message, msg_buf, 4095);

        if (!isn[5])
            m->is_internal_note = atoi(col_s[4]);
    }
    
    *count = n;
    mysql_stmt_close(stmt);
    return BANK_OK;
}
