#pragma once

#include <mysql.h>
#include <stdint.h>

#include "models/support_ticket.h"

int db_ticket_create(MYSQL *conn, const SupportTicket *t);
int db_ticket_add_message(MYSQL *conn, const TicketMessage *msg);
int db_ticket_get_all(MYSQL *conn, SupportTicket *out, int *count);
int db_ticket_get_by_user(MYSQL *conn, uint32_t user_id, SupportTicket *out, int *count);
int db_ticket_get_messages(MYSQL *conn, uint32_t ticket_id, TicketMessage *out, int *count);
int db_ticket_update_status(MYSQL *conn, uint32_t ticket_id, TicketStatus status, uint32_t assigned_to);