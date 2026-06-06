# NexBank — Banking System

A re-implementation of my Year 1 banking project, rebuilt from the ground up using professional-grade systems programming in C.

The original was a basic console application with flat-file storage. This version keeps the same problem domain but solves it the right way — proper architecture, real security, concurrency, and a GPU-accelerated GUI.

---

## Original vs. This Version

| Feature | Year 1 Version | NexBank |
|---|---|---|
| Language | C (basic) | C11 |
| Storage | Text files / arrays | MySQL 8 relational database |
| UI | Console (`printf`/`scanf`) | Raylib GPU-accelerated GUI |
| Security | Custom hand-written hash | OpenSSL SHA-256 + AES-256-CBC |
| Concurrency | Single-threaded | Multi-threaded (Windows API) |
| State sharing | Global variables | Shared memory (IPC) |
| Error handling | `if/else`, no strategy | Centralized error codes |
| Build system | Manual / Makefile | CMake 3.20 + Ninja |

> The Year 1 version already had a hand-written password hashing function — an honest first-principles attempt. NexBank replaces it with OpenSSL SHA-256, adds AES-256-CBC field encryption, and uses CSPRNG-generated salts.

---

## Tech Stack

| | |
|---|---|
| Language | C11 |
| GUI | Raylib 5.x |
| Database | MySQL 8.x via MariaDB Connector C |
| Build | CMake 3.20+ · Ninja · Clang (MSYS2 UCRT64) |
| Security | OpenSSL (SHA-256, AES-256-CBC, RAND_bytes) |
| Threading | Windows API (CreateThread, CRITICAL_SECTION) |
| IPC | Windows shared memory (CreateFileMapping) |
| Platform | Windows 10/11 x64 |

---

## Features

**User**
- Register and log in with secure password hashing
- View account balance and full paginated transaction history (CSV export)
- Deposit, withdraw, and send payments between accounts (atomic transfer)
- Request loans with amount, term, and purpose
- Submit investment requests (Fixed Deposit, Mutual Fund, Bonds)
- Request currency exchange
- Open support tickets and chat with bank staff
- Receive in-app notifications for approvals and rejections

**Admin**
- Live bank statistics dashboard (deposits, loans, active users)
- Approve or reject loan and investment requests
- Process currency exchange requests (set exchange rate)
- Manage support tickets (assign, reply, resolve)
- Schedule and manage customer appointments
- Generate bank reports (24-hour snapshots)

---

## Systems Programming Highlights

**Multi-threading**
- Thread pool (4 workers) for async GUI operations — the window never freezes during DB calls
- 4 background daemon threads: interest calculation (24 h), report snapshot (1 h), session cleanup (5 min), notification dispatch (continuous)
- Synchronization via `CRITICAL_SECTION` and `HANDLE` semaphores

**Shared Memory (IPC)**
- 4 KB pagefile-backed region (`CreateFileMapping`)
- Holds current session state, report cache, and notification count — readable from any thread
- Atomic reads/writes via `InterlockedExchange` / `InterlockedIncrement`

**Security**
- Passwords: `SHA-256(salt || password)`, salt from `RAND_bytes`
- Sensitive DB fields (national ID, address): AES-256-CBC encrypted
- AES key loaded from environment variable only — never hardcoded
- All DB queries use prepared statements — no SQL injection surface
- Account lockout after 5 failed attempts (15-minute lockout)
- Session tokens: 32 random bytes, stored hashed, expire after 30 minutes

**Database**
- Thread-safe connection pool (8 connections, semaphore-managed)
- 12-table normalized schema with foreign keys
- All monetary values stored as `DECIMAL(15,2)` — never `float`
- Soft deletes and audit logging

**GUI**
- Raylib main loop on the dedicated main thread (GPU requirement)
- Business logic dispatched to the thread pool
- Custom widget library: Button, TextInput, Table, Modal, Sidebar, Card, ToastManager
- Deep navy + gold theme, 1280×800 window, 19 screens

---

## Project Structure

```
Bank/
├── CMakeLists.txt
├── .env.example
├── sql/
│   ├── schema.sql          12-table MySQL schema
│   └── seed_admin.sql      Default admin seed
├── include/
│   ├── models/             Data structs (User, Account, Loan, ...)
│   ├── db/                 Database function declarations
│   ├── auth/               Auth, session, crypto
│   ├── threading/          Thread pool, bg jobs, notification queue
│   ├── ipc/                Shared memory
│   ├── gui/                GUI core, theme, widgets, screens
│   └── utils/              Logger, validation, string utils
├── src/                    Implementation files (mirrors include/)
├── tests/                  Unit tests (crypto, auth, db pool, validation)
└── assets/
    ├── fonts/              Roboto-Regular.ttf, Roboto-Bold.ttf
    └── icons/              bank_logo.png
```

---

## Building

### Prerequisites

Install [MSYS2](https://www.msys2.org), then open the **MSYS2 UCRT64** terminal and run:

```bash
pacman -Syu && pacman -Su
pacman -S \
  mingw-w64-ucrt-x86_64-clang \
  mingw-w64-ucrt-x86_64-llvm \
  mingw-w64-ucrt-x86_64-cmake \
  mingw-w64-ucrt-x86_64-ninja \
  mingw-w64-ucrt-x86_64-raylib \
  mingw-w64-ucrt-x86_64-openssl \
  mingw-w64-ucrt-x86_64-mariadb-connector-c \
  mingw-w64-ucrt-x86_64-make
```

MySQL Server 8.x must be running locally (install from [dev.mysql.com](https://dev.mysql.com/downloads/mysql/)).

### 1. Apply the database schema

```bash
mysql -u root -p < sql/schema.sql
mysql -u root -p nexbank < sql/seed_admin.sql
```

### 2. Set environment variables

Copy `.env.example` to `.env` and fill in your values. In the MSYS2 UCRT64 terminal:

```bash
export DB_HOST="localhost"
export DB_USER="root"
export DB_PASS="your_mysql_password"
export DB_NAME="nexbank"
export BANK_AES_KEY="$(openssl rand -hex 32)"
```

> `BANK_AES_KEY` encrypts sensitive database fields. Generate a fresh one for every deployment — do not reuse the example value.

### 3. Build

```bash
cd /d/Projects/Bank
cmake -B build -G Ninja -DCMAKE_C_COMPILER=clang
cmake --build build
```

### 4. Run

```bash
./build/bin/NexBank
```

### 5. Tests (optional)

```bash
cd build && ctest --output-on-failure
```

---

## Default Credentials

After seeding, the default admin account is:

| | |
|---|---|
| Username | `admin` |
| Password | `Admin@1234` |

Change both immediately after first login.

---

## Author

Mohamed Zaitoun · Faculty of Engineering — Computer Engineering
