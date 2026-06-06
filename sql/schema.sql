-- NexBank MySQL Schema
-- Run against MySQL 8.x:
--   mysql -u root -p < sql/schema.sql

CREATE DATABASE IF NOT EXISTS nexbank
    CHARACTER SET utf8mb4
    COLLATE utf8mb4_unicode_ci;

USE nexbank;

-- USERS & AUTH
CREATE TABLE IF NOT EXISTS users (
    user_id        INT UNSIGNED     NOT NULL AUTO_INCREMENT,
    username       VARCHAR(64)      NOT NULL,
    email          VARCHAR(255)     NOT NULL,
    password_hash  VARCHAR(128)     NOT NULL,
    password_salt  VARCHAR(64)      NOT NULL,
    full_name      VARCHAR(255)     NOT NULL,
    phone          VARCHAR(32),
    national_id    VARBINARY(512),
    address        VARBINARY(512),
    role    ENUM('user','admin') NOT NULL DEFAULT 'user',
    status  ENUM('pending','active','rejected') NOT NULL DEFAULT 'pending',
    rejection_reason VARCHAR(255),
    is_active        TINYINT(1)       NOT NULL DEFAULT 0,
    failed_logins    TINYINT UNSIGNED NOT NULL DEFAULT 0,
    locked_until     DATETIME,
    created_at     DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at     DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    PRIMARY KEY (user_id),
    UNIQUE KEY uq_username (username),
    UNIQUE KEY uq_email (email),
    INDEX idx_role (role),
    INDEX idx_status (status)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS sessions (
    session_id   INT UNSIGNED NOT NULL AUTO_INCREMENT,
    user_id      INT UNSIGNED NOT NULL,
    token        CHAR(64)     NOT NULL,
    ip_address   VARCHAR(45),
    expires_at   DATETIME     NOT NULL,
    is_revoked   TINYINT(1)   NOT NULL DEFAULT 0,
    created_at   DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (session_id),
    UNIQUE KEY uq_token (token),
    INDEX idx_user_id (user_id),
    FOREIGN KEY (user_id) REFERENCES users(user_id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ============================================================
-- ACCOUNTS
-- ============================================================
CREATE TABLE IF NOT EXISTS accounts (
    account_id     INT UNSIGNED    NOT NULL AUTO_INCREMENT,
    user_id        INT UNSIGNED    NOT NULL,
    account_number VARCHAR(20)     NOT NULL,    -- 'ACC' + zero-padded user_id
    balance        DECIMAL(15,2)   NOT NULL DEFAULT 0.00,
    currency       CHAR(3)         NOT NULL DEFAULT 'USD',
    account_type   ENUM('checking','savings') NOT NULL DEFAULT 'checking',
    is_frozen      TINYINT(1)      NOT NULL DEFAULT 0,
    created_at     DATETIME        NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (account_id),
    UNIQUE KEY uq_user_id (user_id),
    UNIQUE KEY uq_account_number (account_number),
    FOREIGN KEY (user_id) REFERENCES users(user_id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ============================================================
-- TRANSACTIONS
-- ============================================================
CREATE TABLE IF NOT EXISTS transactions (
    transaction_id INT UNSIGNED   NOT NULL AUTO_INCREMENT,
    account_id     INT UNSIGNED   NOT NULL,
    type           ENUM('deposit','withdrawal','payment','transfer_in',
                        'transfer_out','interest','loan_disbursement',
                        'loan_repayment','fee') NOT NULL,
    amount         DECIMAL(15,2)  NOT NULL,
    balance_after  DECIMAL(15,2)  NOT NULL,
    description    VARCHAR(512),
    reference_id   INT UNSIGNED,
    reference_type VARCHAR(32),
    created_at     DATETIME       NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (transaction_id),
    INDEX idx_account_id (account_id),
    INDEX idx_created_at (created_at),
    INDEX idx_type (type),
    FOREIGN KEY (account_id) REFERENCES accounts(account_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ============================================================
-- LOANS
-- ============================================================
CREATE TABLE IF NOT EXISTS loans (
    loan_id           INT UNSIGNED   NOT NULL AUTO_INCREMENT,
    user_id           INT UNSIGNED   NOT NULL,
    account_id        INT UNSIGNED   NOT NULL,
    amount_requested  DECIMAL(15,2)  NOT NULL,
    amount_approved   DECIMAL(15,2),
    interest_rate     DECIMAL(5,2),
    term_months       TINYINT UNSIGNED NOT NULL,
    monthly_payment   DECIMAL(15,2),
    purpose           VARCHAR(512),
    status            ENUM('pending','approved','rejected','active',
                           'paid_off','defaulted') NOT NULL DEFAULT 'pending',
    admin_notes       TEXT,
    approved_by       INT UNSIGNED,
    disbursed_at      DATETIME,
    due_date          DATETIME,
    created_at        DATETIME       NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at        DATETIME       NOT NULL DEFAULT CURRENT_TIMESTAMP
                                     ON UPDATE CURRENT_TIMESTAMP,
    PRIMARY KEY (loan_id),
    INDEX idx_user_id (user_id),
    INDEX idx_status (status),
    FOREIGN KEY (user_id)     REFERENCES users(user_id),
    FOREIGN KEY (account_id)  REFERENCES accounts(account_id),
    FOREIGN KEY (approved_by) REFERENCES users(user_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ============================================================
-- INVESTMENTS
-- ============================================================
CREATE TABLE IF NOT EXISTS investments (
    investment_id    INT UNSIGNED   NOT NULL AUTO_INCREMENT,
    user_id          INT UNSIGNED   NOT NULL,
    account_id       INT UNSIGNED   NOT NULL,
    investment_type  ENUM('fixed_deposit','mutual_fund','bonds') NOT NULL,
    amount           DECIMAL(15,2)  NOT NULL,
    expected_return  DECIMAL(5,2)   NOT NULL,
    duration_months  TINYINT UNSIGNED NOT NULL,
    status           ENUM('pending','active','matured','cancelled') NOT NULL DEFAULT 'pending',
    admin_notes      TEXT,
    approved_by      INT UNSIGNED,
    maturity_date    DATETIME,
    created_at       DATETIME       NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at       DATETIME       NOT NULL DEFAULT CURRENT_TIMESTAMP
                                    ON UPDATE CURRENT_TIMESTAMP,
    PRIMARY KEY (investment_id),
    INDEX idx_user_id (user_id),
    INDEX idx_status (status),
    FOREIGN KEY (user_id)     REFERENCES users(user_id),
    FOREIGN KEY (account_id)  REFERENCES accounts(account_id),
    FOREIGN KEY (approved_by) REFERENCES users(user_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ============================================================
-- SUPPORT
-- ============================================================
CREATE TABLE IF NOT EXISTS support_tickets (
    ticket_id    INT UNSIGNED  NOT NULL AUTO_INCREMENT,
    user_id      INT UNSIGNED  NOT NULL,
    subject      VARCHAR(255)  NOT NULL,
    category     ENUM('account','transaction','loan','investment', 'technical','other') NOT NULL,
    priority     ENUM('low','medium','high','critical') NOT NULL DEFAULT 'medium',
    status       ENUM('open','in_progress','resolved','closed') NOT NULL DEFAULT 'open',
    assigned_to  INT UNSIGNED,
    created_at   DATETIME      NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at   DATETIME      NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
    resolved_at  DATETIME,
    PRIMARY KEY (ticket_id),
    INDEX idx_user_id (user_id),
    INDEX idx_status (status),
    INDEX idx_assigned_to (assigned_to),
    FOREIGN KEY (user_id)     REFERENCES users(user_id),
    FOREIGN KEY (assigned_to) REFERENCES users(user_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

CREATE TABLE IF NOT EXISTS ticket_messages (
    message_id       INT UNSIGNED NOT NULL AUTO_INCREMENT,
    ticket_id        INT UNSIGNED NOT NULL,
    sender_id        INT UNSIGNED NOT NULL,
    message          TEXT         NOT NULL,
    is_internal_note TINYINT(1)   NOT NULL DEFAULT 0,
    created_at       DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (message_id),
    INDEX idx_ticket_id (ticket_id),
    FOREIGN KEY (ticket_id)  REFERENCES support_tickets(ticket_id) ON DELETE CASCADE,
    FOREIGN KEY (sender_id)  REFERENCES users(user_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ============================================================
-- CURRENCY CHANGE REQUESTS
-- ============================================================
CREATE TABLE IF NOT EXISTS currency_requests (
    request_id       INT UNSIGNED  NOT NULL AUTO_INCREMENT,
    user_id          INT UNSIGNED  NOT NULL,
    account_id       INT UNSIGNED  NOT NULL,
    from_currency    CHAR(3)       NOT NULL,
    to_currency      CHAR(3)       NOT NULL,
    amount           DECIMAL(15,2) NOT NULL,
    exchange_rate    DECIMAL(10,6),
    converted_amount DECIMAL(15,2),
    status           ENUM('pending','approved','rejected') NOT NULL DEFAULT 'pending',
    admin_notes      VARCHAR(512),
    processed_by     INT UNSIGNED,
    created_at       DATETIME      NOT NULL DEFAULT CURRENT_TIMESTAMP,
    processed_at     DATETIME,
    PRIMARY KEY (request_id),
    INDEX idx_user_id (user_id),
    INDEX idx_status (status),
    FOREIGN KEY (user_id)      REFERENCES users(user_id),
    FOREIGN KEY (account_id)   REFERENCES accounts(account_id),
    FOREIGN KEY (processed_by) REFERENCES users(user_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ============================================================
-- APPOINTMENTS
-- ============================================================
CREATE TABLE IF NOT EXISTS appointments (
    appointment_id INT UNSIGNED  NOT NULL AUTO_INCREMENT,
    user_id        INT UNSIGNED  NOT NULL,
    admin_id       INT UNSIGNED,
    subject        VARCHAR(255)  NOT NULL,
    notes          TEXT,
    requested_at   DATETIME      NOT NULL,
    scheduled_at   DATETIME,
    status         ENUM('requested','confirmed','cancelled','completed') NOT NULL DEFAULT 'requested',
    meeting_type   ENUM('in_person','video','phone') NOT NULL DEFAULT 'in_person',
    created_at     DATETIME      NOT NULL DEFAULT CURRENT_TIMESTAMP,
    updated_at     DATETIME      NOT NULL DEFAULT CURRENT_TIMESTAMP
                                 ON UPDATE CURRENT_TIMESTAMP,
    PRIMARY KEY (appointment_id),
    INDEX idx_user_id (user_id),
    INDEX idx_scheduled_at (scheduled_at),
    FOREIGN KEY (user_id)  REFERENCES users(user_id),
    FOREIGN KEY (admin_id) REFERENCES users(user_id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ============================================================
-- NOTIFICATIONS
-- ============================================================
CREATE TABLE IF NOT EXISTS notifications (
    notification_id INT UNSIGNED  NOT NULL AUTO_INCREMENT,
    user_id         INT UNSIGNED  NOT NULL,
    type            VARCHAR(64)   NOT NULL,
    title           VARCHAR(255)  NOT NULL,
    body            TEXT,
    is_read         TINYINT(1)    NOT NULL DEFAULT 0,
    created_at      DATETIME      NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (notification_id),
    INDEX idx_user_unread (user_id, is_read),
    FOREIGN KEY (user_id) REFERENCES users(user_id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ============================================================
-- AUDIT LOG
-- ============================================================
CREATE TABLE IF NOT EXISTS audit_log (
    log_id      INT UNSIGNED NOT NULL AUTO_INCREMENT,
    user_id     INT UNSIGNED,
    action      VARCHAR(128) NOT NULL,
    entity_type VARCHAR(64),
    entity_id   INT UNSIGNED,
    old_value   TEXT,
    new_value   TEXT,
    ip_address  VARCHAR(45),
    created_at  DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (log_id),
    INDEX idx_user_id (user_id),
    INDEX idx_action (action),
    INDEX idx_created_at (created_at)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;
