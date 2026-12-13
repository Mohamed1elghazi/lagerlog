# Changelog

## Unreleased

### Reliability
- Rejected unsupported database roles before activating a session.
- Fixed purchasing view cleanup so every table model and filter is released during logout.

### Repository
- Added an MIT license and repository metadata.
- Removed the internal troubleshooting document and its references.
- Expanded Python and generated-file exclusions in `.gitignore`.

## 1.1.1 — Stable role switching and richer dashboard

### Role lifecycle
- Added a dedicated session controller with typed roles and explicit session lifecycle.
- Moved purchasing and warehouse models, filters, and cleanup into independent view controllers.
- Removed shared role-model state from `MainWindow` to prevent stale widgets and crashes during role changes.
- Prevented accidental closing of the final admin table tab.

### Streamlit dashboard
- Added overview, stock analysis, and transaction tabs.
- Added stock-status, category, text, type, and date filters.
- Added inventory-value metrics, stock warnings, and movement charts.
- Added CSV export for filtered article lists and in-app usage guidance.
- Kept all dashboard database operations read-only.

## 1.1.0 — Usability and new look

### New look
- Calmer colour palette with a **light and a dark theme** (toggle in the top bar, remembered between starts).
- Light sidebars, cleaner form cards with a compact status banner, taller table rows without grid lines.
- Readable column titles ("Art.-Nr." instead of `artikel_id`).
- Field labels in the purchasing forms were hidden by a stylesheet rule and are visible again.

### Faster, safer data entry
- Article, raw material, assembly, supplier and carrier numbers can be picked from a searchable list (by number or name).
- Input validation with the offending field highlighted; plain-language error messages instead of raw SQL errors.
- Confirmation dialog before orders, sales and price changes.
- Personnel number is filled in automatically and read-only.
- `Enter` jumps to the next field and submits in the last one.
- Order amounts are stored as `DECIMAL(10,2)`, so cents are no longer lost.
- Commas in text fields are no longer replaced by dots (this affected descriptions).

### Lists and tables
- Warehouse: rows below the minimum stock are highlighted, "only low stock" filter, the booked article is selected after a booking.
- Purchasing: search on every list, type and time-range filter for transactions.
- Column widths and sort order are remembered.
- Keyboard shortcuts: `Ctrl+F` search, `F5` refresh, `Ctrl+S` save.

### Admin editor and session
- Tabs with unsaved changes are marked with `•`; closing a tab, logging out or quitting asks before discarding.
- Warning in the status bar one minute before the inactivity logout.

### Login
- Inline error message, show-password option, Caps Lock hint, optional "remember personnel number".
- Demo-account hint and pre-filled demo values removed from the dialog.

### Build
- New headers `theme.h`, `uihelpers.h`, `tablemodels.h`; `/utf-8` for MSVC.

## 1.0.0 — First public version
- Role-based screens (`admin`, `Lagermitarbeiter`, `Kaufleute`), stored-procedure bookings, salted SHA-256 passwords, inactivity logout, CSV export, optional local MariaDB auto-start.
- Cleaned-up repository layout, CMake post-build copy of the SQL/config files, merged troubleshooting guide.
- Added the missing stored procedures (`zubuchen`, `ekArtErst`, `teilErst`, `verkPrAendern`) and aligned column names between code and schema.
