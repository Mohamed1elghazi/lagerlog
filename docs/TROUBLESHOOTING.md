# Troubleshooting

## Build / IDE

### VS Code: `there is no registered task type 'cmake'`
The **CMake Tools** extension is missing, disabled, or no compiler kit is selected.
1. Install **CMake Tools** (Microsoft) and reload VS Code.
2. `Ctrl+Shift+P` → **CMake: Select a Kit** → pick your compiler (e.g. `GCC ... mingw32 (ucrt64)`).
3. Build and run with the CMake buttons in the bottom status bar, **not** the single-file "Compile & Run" button in the editor corner.

### `QCheckBox: No such file or directory` / `QApplication` not found
A single-file compile was used (no Qt include paths, no `.ui` processing). Build via CMake instead (see above).

### `The current CMakeCache.txt directory ... is different than the directory ...`
The project folder was moved or copied together with an old `build/` folder. Delete `build/`, then run **CMake: Delete Cache and Reconfigure**.

### `Cannot find source file: .../build/QT` or `build.ninja` missing
`QT += network` is qmake syntax and does not belong in `CMakeLists.txt`. Use `find_package(Qt6 ... COMPONENTS Widgets Sql Network)` and link `Qt6::Network`. A failed configure can leave a broken `build/`; delete it and reconfigure.

### Red squiggles under `#include <QApplication>`
IntelliSense has not indexed `build/compile_commands.json`. Run **CMake: Configure**, then **C/C++: Reset IntelliSense Database**.

### Linker: `cannot open output file Produktionslager.exe: Permission denied`
An instance is still running (the app may be in the tray/background or in the task manager). Close it or run:
```powershell
taskkill /F /IM Produktionslager.exe
```

### `redefinition of 'class LocalDbRunner'` / `'SecurityHelper' has not been declared`
A header contains duplicated or partially pasted code. Each header must hold a single class definition; replace the whole file contents and save all files before building.

### Tables look empty (white text on white background)
On Windows dark mode Qt can inherit white text. The `QTableView` rule in `src/redesign.h` must set an explicit text color:
```css
QTableView { background-color: #ffffff; color: #0f172a; /* ... */ }
```

## Database

### MSYS2: `target not found: mingw-w64-ucrt-x86_64-mariadb`
MSYS2 only ships the MariaDB **client library** (`mingw-w64-ucrt-x86_64-libmariadbclient`, needed for the QMYSQL driver), not the server. Install the server separately, e.g.:
```powershell
winget install -e --id MariaDB.Server
```
(or use XAMPP / the MySQL Installer).

### `Can't connect to server on '127.0.0.1' (10061)`
No server is listening on the configured port. Having the client library is not enough.
* `winget` unpacks MariaDB into `C:\Program Files\MariaDB <version>\bin` but registers no Windows service and creates no data directory.
* With `auto_start=true` (default in `config.ini`), `LocalDbRunner` searches `PATH` and `C:\Program Files\MariaDB*` / `MySQL*`, initialises `C:\mariadb_data` if needed, starts `mariadbd` and stops it again on exit.
* To use an existing server instead, set `auto_start=false` in `[LocalServer]` and point `[Database]` to it.

### `mariadbd.exe` exits immediately / corrupted `C:\mariadb_data`
An interrupted first initialisation leaves an incomplete data directory that is never re-initialised. Delete it and let the app (or the tool below) recreate it:
```powershell
Remove-Item "C:\mariadb_data" -Recurse -Force -ErrorAction SilentlyContinue
& "C:\Program Files\MariaDB 13.0\bin\mariadb-install-db.exe" --datadir="C:\mariadb_data"
```
Adjust the version folder to your installation.

### Importing `setup_produktionslager.sql` (PowerShell / MariaDB)
* PowerShell has no `<` redirection (`RedirectionNotSupported`); pipe `Get-Content` into the client.
* `ERROR 1193: Unknown system variable 'cte_max_recursion_depth'` — MariaDB uses `max_recursive_iterations`. The app applies this replacement automatically when seeding with a MariaDB client.
* Re-running the script is safe: tables and procedures are dropped first.
* **Partial seed:** an interrupted import can leave `mitarbeiter` filled while `artikel` is empty. The app checks `artikel`, so it re-runs the full seed on the next start.

Manual import (MariaDB, PowerShell):
```powershell
$mariadb = (Get-ChildItem "C:\Program Files\MariaDB*\bin\mariadb.exe" | Select-Object -First 1).FullName
(Get-Content ".\database\setup_produktionslager.sql" -Encoding UTF8) -replace 'cte_max_recursion_depth', 'max_recursive_iterations' | & $mariadb -u root
```
With Oracle MySQL omit the `-replace`.

### Red squiggles inside the `.sql` file in VS Code
VS Code treats `.sql` as T-SQL by default. Switch the language mode (bottom-right) to **MySQL** or **SQL**.

## Login

### "Ungültige Personalnummer oder falsches Passwort"
1. The app reads **`config.ini`** next to the executable, not `config.example.ini`.
2. Don't quote values: `password=""` is passed as two quote characters. Use `password=` for an empty password.
3. `setup_produktionslager.sql` must be next to the executable (the CMake post-build step copies it) so the first-run seed can find it.
4. Enter the numeric **PersonalNr** (`1`, `2`, `3`, …), not a name. Demo password: `12345`.

Demo roles: `PersonalNr % 3 == 1` → admin, `== 2` → Lagermitarbeiter, `== 0` → Kaufleute.

## Git hygiene
* Never commit `build/`, `mariadb_data/` / `C:\mariadb_data` or `config.ini` (all covered by `.gitignore`).
* If `build/` was committed earlier: `git rm -r --cached build`.
* Keep `database/setup_produktionslager.sql` tracked; it is the reproducible database blueprint.
