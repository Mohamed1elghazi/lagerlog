# Produktionslager — Warehouse Management Desktop App

A desktop application for managing a production warehouse, built with **C++17**, **Qt (Widgets & SQL)** and **MySQL / MariaDB**. It features role-based screens, stored-procedure based stock bookings, salted password hashing and an inactivity auto-logout. The UI is in German.

## Features

### Role-based UI (`Typ` column of `mitarbeiter`)

| Role | What the user gets |
| :--- | :--- |
| `admin` | Database explorer (all tables, `*_backup` tables hidden), tabbed table editor with manual submit/revert, column toggles and search filters |
| `Lagermitarbeiter` | Live-searchable article list, low-stock counter (`bestand < mindestbestand`), click-to-fill booking forms: goods receipt (`zubuchen`), part consumption (`teilabbuchen`), raw material consumption (`rohstoffabbuchen`) |
| `Kaufleute` | Read-only views of `artikel`, `transaktionen`, `lieferanten`; forms for ordering parts/raw materials, selling assemblies, creating articles and changing sales prices |

All bookings go through stored procedures defined in `database/setup_produktionslager.sql`.

### Security
* **Salted SHA-256** (`salt$hash`, see `SecurityHelper`). Legacy 32-char MD5 hashes (used by the demo seed data) are upgraded automatically on first login.
* **Change password** dialog (minimum 6 characters).
* **Inactivity auto-logout** after `session_timeout_minutes` (default 15).

### Other
* CSV export of the currently visible table (`;`-delimited, UTF-8 with BOM for Excel).
* **Local database auto-start:** if nothing listens on the configured host/port, `LocalDbRunner` can start a local MariaDB/MySQL, initialise its data directory and import the seed script on first run.

## Project structure

```text
Produktionslager/
├── CMakeLists.txt
├── config.example.ini            # template for config.ini
├── database/
│   └── setup_produktionslager.sql  # schema, 1,000-row demo data per table, stored procedures
├── docs/
│   └── TROUBLESHOOTING.md
└── src/
    ├── main.cpp
    ├── mainwindow.{h,cpp,ui}     # main window, role views, procedure calls
    ├── anmeldeseite.{h,cpp,ui}   # login dialog
    ├── databasemanager.{h,cpp}   # connection, authentication, procedure wrapper
    ├── securityhelper.h          # password hashing
    ├── localdbrunner.h           # optional local MariaDB/MySQL launcher + seeding
    ├── redesign.h                # runtime stylesheet / layout refinements
    └── pics/pics.qrc             # Qt resource file (icons)
```

## Getting started

### Prerequisites
* C++17 compiler (GCC / MinGW-w64 / MSVC / Clang)
* CMake 3.16+
* Qt 6 with `Widgets`, `Sql`, `Network` and the **QMYSQL** driver (Qt 5.15 should work but is untested)
* MySQL 8.0+ or MariaDB 10.5+ server

### Build

```bash
cmake -S . -B build
cmake --build build
```

The build copies `setup_produktionslager.sql` and `config.example.ini` next to the executable.

### Configure

Copy `config.example.ini` to `config.ini` **next to the executable** and set your credentials. If no `config.ini` exists, the app creates one with defaults (`root`, empty password). `config.ini` is git-ignored.

### Database

On first start the app seeds the database automatically if a MySQL/MariaDB client binary can be found and the `artikel` table is empty. To import manually:

```bash
# MySQL
mysql -u root -p < database/setup_produktionslager.sql
```

MariaDB does not know `cte_max_recursion_depth`; use `max_recursive_iterations` instead (PowerShell example in [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md)). Re-importing drops and recreates all tables.

## Demo accounts

The seed script creates employees `1`–`1000`, all with the password **`12345`**. The role depends on `PersonalNr % 3`:

| PersonalNr | Role |
| :--- | :--- |
| `1`, `4`, `7`, … | `admin` |
| `2`, `5`, `8`, … | `Lagermitarbeiter` |
| `3`, `6`, `9`, … | `Kaufleute` |

> **Demo data only.** Change the passwords and the database `root` password before using this anywhere real.

## Known limitations

* The DB password is passed on the command line to the `mysql`/`mariadb` client when seeding (visible in the process list).
* Stock bookings are plain stored procedures; there are no triggers enforcing roles or order-before-receipt rules.
* `src/pics/pics.qrc` is empty; the icons referenced in `mainwindow.ui` (`submit.png`, `revert.png`, …) are not included, so those buttons show no icon.

## Troubleshooting

See [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md).
