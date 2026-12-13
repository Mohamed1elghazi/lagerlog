# Produktionslager — Warehouse Management Desktop App

A desktop application for managing a production warehouse, built with **C++17**, **Qt (Widgets & SQL)** and **MySQL / MariaDB**. It features role-based screens, stored-procedure based stock bookings, salted password hashing and an inactivity auto-logout. The UI is in German.

> **New in 1.1.1:** safer role switching, isolated role views, and an expanded Streamlit dashboard. See [CHANGELOG.md](CHANGELOG.md).

## Features

### Role-based UI (`Typ` column of `mitarbeiter`)

| Role | What the user gets |
| :--- | :--- |
| `admin` | Database explorer (all tables, `*_backup` tables hidden), tabbed table editor with manual submit/revert, column toggles and search filters |
| `Lagermitarbeiter` | Live-searchable article list, low-stock counter (`bestand < mindestbestand`), click-to-fill booking forms: goods receipt (`zubuchen`), part consumption (`teilabbuchen`), raw material consumption (`rohstoffabbuchen`) |
| `Kaufleute` | Read-only views of `artikel`, `transaktionen`, `lieferanten`; forms for ordering parts/raw materials, selling assemblies, creating articles and changing sales prices |

All bookings go through stored procedures defined in `database/setup_produktionslager.sql`.

### Usability
* **Light and dark theme** (button in the top bar, remembered between starts); one central stylesheet in `src/theme.h`.
* **Searchable number fields:** article, raw material, assembly, supplier and carrier numbers can be picked from a list by typing the number *or* the name.
* **Input validation** with the offending field highlighted, plain-language error messages, and database details for unexpected booking failures to help identify the cause. Orders, sales and price changes require confirmation. Money values accept `19,90` and `19.90`.
* **Personnel number** is filled in automatically and read-only.
* **Warehouse view:** rows below the minimum stock are highlighted, "only low stock" filter, the booked article is selected after a booking.
* **Purchasing view:** search box on every list, plus type and time-range filters for transactions.
* **Admin editor:** tabs with unsaved changes are marked with `•`; closing a tab, logging out or quitting asks before discarding.
* **Login:** inline error message, show-password option, Caps Lock hint, optional "remember personnel number".
* **Session timeout warning** in the status bar one minute before the automatic logout.
* Column widths and sort order of the warehouse and purchasing tables are remembered.

### Streamlit dashboard

* Overview metrics for article count, critical stock, units, and inventory value.
* Interactive category, stock-status, and text filters.
* Stock charts comparing current inventory with minimum levels.
* Prioritized alerts for empty and critically low articles.
* Transaction filters by type and date, including daily movement charts.
* CSV export for the currently filtered article list.
* In-app guidance for stock statuses and dashboard behavior.

| Shortcut | Action |
| :--- | :--- |
| `Ctrl+F` | Focus the search field |
| `F5` | Refresh the current lists |
| `Ctrl+S` | Save changes (admin editor) |
| `Enter` | Next field / submit in the last field of a form |
| `Del` | Delete the selected row (admin editor, with confirmation) |

### Security
* **Salted SHA-256** (`salt$hash`, see `SecurityHelper`). Legacy 32-char MD5 hashes (used by the demo seed data) are upgraded automatically on first login.
* **Change password** dialog (minimum 6 characters).
* **Inactivity auto-logout** after `session_timeout_minutes` (default 15).

### Other
* CSV export of the currently visible table (`;`-delimited, UTF-8 with BOM for Excel).
* **Local database auto-start:** if nothing listens on the configured host/port, `LocalDbRunner` can start a local MariaDB/MySQL, initialise its data directory and import the seed script on first run.

### Existing database upgrades

Do not re-run `database/setup_produktionslager.sql` to repair an existing
database: it drops and recreates the application tables. Stop the app, back up
the database, and apply the numbered migration in
`database/migrations/` with a database administrator account instead. Migration
`001_article_fields_and_procedures.sql` adds the nullable `masse` and
`regal_nr` columns and installs the four application procedures without
rewriting existing inventory rows. The migration records its ID in
`app_schema_migrations`; future schema changes should use a new numbered file.

## Project structure

```text
Produktionslager/
├── CMakeLists.txt
├── .vscode/
│   └── tasks.json                # workspace-relative dashboard tasks
├── config.example.ini            # template for config.ini
├── database/
│   └── setup_produktionslager.sql  # schema, 1,000-row demo data per table, stored procedures
├── requirements-streamlit.txt    # optional companion dashboard dependencies
├── streamlit_app.py              # read-only inventory dashboard
└── src/
    ├── main.cpp
    ├── mainwindow.{h,cpp,ui}     # main window and procedure calls
    ├── anmeldeseite.{h,cpp,ui}   # login dialog
    ├── databasemanager.{h,cpp}   # connection, authentication, procedure wrapper
    ├── sessioncontroller.{h,cpp} # authenticated role and session lifecycle
    ├── purchasingviewcontroller.{h,cpp} # purchasing models and filters
    ├── warehouseviewcontroller.{h,cpp}  # warehouse model and filters
    ├── securityhelper.h          # password hashing
    ├── localdbrunner.h           # optional local MariaDB/MySQL launcher + seeding
    ├── theme.h                   # light/dark colour tokens and the global stylesheet
    ├── redesign.h                # runtime layout of the three role screens
    ├── uihelpers.h               # validation, completers, friendly error texts, form layout
    ├── tablemodels.h             # proxy model (low-stock highlight, filters) and filter bar
    └── pics/pics.qrc             # Qt resource file (icons)
```

## Getting started

### Streamlit inventory dashboard

The optional Streamlit companion runs separately from the Qt desktop app and
shows a read-only inventory dashboard.

1. In VS Code, select your Python interpreter.

2. Copy `config.example.ini` to `config.ini` in the project root and configure
   the database connection. For safer access, use a database account with only
   `SELECT` permission on `artikel`, `transaktionen`, and `lieferanten`.
   Alternatively, set `DB_HOST`,
   `DB_PORT`, `DB_NAME`, `DB_USER`, and `DB_PASSWORD` environment variables.
3. Choose **Terminal → Run Task → Streamlit: Run inventory dashboard**. To
   install its dependencies from VS Code, run **Streamlit: Install dashboard
   dependencies** from the same menu.

Both tasks use the current workspace folder, so they work without a fixed
project path.

The dashboard refreshes its cached data every 30 seconds; use **Daten
aktualisieren** to refresh immediately. `config.ini` is excluded from Git.
After rebuilding the Qt app, admins and `Kaufleute` can also start it with the
**Lager-Dashboard** button in the top bar. The app opens the local browser and
stops the dashboard when the user logs out or exits. Python and the Streamlit
dependencies must be available to the Qt process. On Windows it prefers
`py -3` over `python` on `PATH`. Set `STREAMLIT_PYTHON` to an interpreter
path to override this if needed.

### Private online access

For staff access from outside your network, use a named Cloudflare Tunnel
protected by a Cloudflare Access application (or an equivalent identity-aware
tunnel). Cloudflare's route requires an account and a domain you control that
is configured with Cloudflare; domain registration may have a cost. Configure
Access to allow only authorized staff accounts, then route the tunnel hostname
to `http://127.0.0.1:8501`. The VS Code task binds Streamlit to localhost only.

Do not use an unauthenticated quick tunnel, forward port 8501 on your router,
or expose the MySQL/MariaDB port. Keep tunnel credentials out of the project.
The PC running Streamlit and the database must stay online for the URL to work.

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

MariaDB does not know `cte_max_recursion_depth`; the application replaces it with `max_recursive_iterations` when importing the seed. Re-importing drops and recreates all tables.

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
* Tables are loaded completely into memory (fine for thousands of rows, not for millions).
* The UI texts are German only (not yet wrapped in `tr()`).
* Stock bookings are plain stored procedures; there are no triggers enforcing roles or order-before-receipt rules.
* `src/pics/pics.qrc` is empty; the icons referenced in `mainwindow.ui` (`submit.png`, `revert.png`, …) are not included, so those buttons show no icon.

## License

This project is licensed under the [MIT License](LICENSE).
