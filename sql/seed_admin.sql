-- Seed (or reset) the default admin account.
--
--   Username : admin
--   Password : Admin@1234
--
-- The app stores password_hash = SHA-256(salt_bytes || password), where
-- salt_bytes is the hex-decoded password_salt (see crypto_sha256_hash in
-- src/auth/crypto.c). MySQL reproduces that exactly with:
--   SHA2(CONCAT(UNHEX(salt_hex), password), 256)
-- so no external hash-generation tool is needed.
--
-- Re-running this file resets the admin's password and re-activates it.

USE nexbank;

SET @salt = '61646d696e73616c743132333435363738393031323334353637383930313233';
SET @pass = 'Admin@1234';

INSERT INTO users
    (username, email, password_hash, password_salt, full_name, role, status, is_active)
VALUES (
    'admin',
    'admin@nexbank.local',
    SHA2(CONCAT(UNHEX(@salt), @pass), 256),
    @salt,
    'Bank Administrator',
    'admin',
    'active',
    1
)
ON DUPLICATE KEY UPDATE
    password_hash = SHA2(CONCAT(UNHEX(@salt), @pass), 256),
    password_salt = @salt,
    role          = 'admin',
    status        = 'active',
    is_active     = 1;

-- Create the default account for the admin (required by FK).
INSERT IGNORE INTO accounts (user_id, account_number, balance, currency, account_type)
SELECT user_id,
       CONCAT('ACC', LPAD(user_id, 10, '0')),
       0.00, 'USD', 'checking'
FROM users WHERE username = 'admin';
