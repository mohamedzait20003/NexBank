#pragma once

#include <time.h>
#include <stdint.h>

typedef enum {
    TCAT_ACCOUNT = 0,
    TCAT_TRANSACTION,
    TCAT_LOAN,
    TCAT_INVESTMENT,
    TCAT_TECHNICAL,
    TCAT_OTHER
} TicketCategory;

typedef enum {
    TPRI_LOW = 0,
    TPRI_MEDIUM,
    TPRI_HIGH,
    TPRI_CRITICAL
} TicketPriority;

typedef enum {
    TSTAT_OPEN = 0,
    TSTAT_IN_PROGRESS,
    TSTAT_RESOLVED,
    TSTAT_CLOSED
} TicketStatus;

typedef struct {
    uint32_t ticket_id;
    uint32_t user_id;
    uint32_t assigned_to;

    char subject[256];
    TicketCategory category;
    TicketPriority priority;
    TicketStatus status;
    
    time_t created_at;
    time_t resolved_at;

    char username[65];
    char assigned_to_name[65];
} SupportTicket;

typedef struct {
    uint32_t message_id;
    uint32_t ticket_id;
    uint32_t sender_id;

    char sender_name[65];
    char message[4096];
    
    int is_internal_note;
    time_t created_at;
} TicketMessage;
