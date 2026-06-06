#pragma once

#include <time.h>
#include <stdint.h>

typedef enum {
    APPT_REQUESTED = 0,
    APPT_CONFIRMED,
    APPT_CANCELLED,
    APPT_COMPLETED
} AppointmentStatus;

typedef enum {
    MEET_IN_PERSON = 0,
    MEET_VIDEO,
    MEET_PHONE
} MeetingType;

typedef struct {
    uint32_t appointment_id;
    uint32_t user_id;
    uint32_t admin_id;

    char subject[256];
    char notes[2048];

    time_t requested_at;
    time_t scheduled_at;

    AppointmentStatus status;
    MeetingType meeting_type;
    time_t created_at;

    char username[65];
    char admin_name[65];
} Appointment;
