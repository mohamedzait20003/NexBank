#pragma once

#include <mysql.h>
#include <stdint.h>

#include "models/appointment.h"

int db_appointment_request(MYSQL *conn, const Appointment *a);
int db_appointment_get_all(MYSQL *conn, Appointment *out, int *count);
int db_appointment_get_by_user(MYSQL *conn, uint32_t user_id, Appointment *out, int *count);
int db_appointment_update_status(MYSQL *conn, uint32_t appointment_id, AppointmentStatus status, uint32_t admin_id, time_t scheduled_at);
