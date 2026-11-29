# StudyNotes
StudyNotes is a desktop note-taking application designed for college students to organize notes by class or subject and share public notes with other students. Users can register, sign in, create, edit, and delete their own notes, and discover notes shared publicly. Administrators can review public notes in a dedicated moderation panel.

StudyNotes uses a centrally hosted PostgreSQL database through Neon, allowing multiple application instances to access the same persistent data.

## Team — StudyStars
| Member | Role |
| --- | --- |
| Martina Delger | Project Manager & Developer |
| Jason Baterna | Scrum Master |
| Lewis Wilson | Developer |
| Murat Atar | Developer |

## Technology stack
- **C++17** — application logic
- **Qt Widgets** — desktop user interface (`.ui` forms)
- **Qt SQL** with the **QPSQL** driver — PostgreSQL connectivity
- **PostgreSQL** — persistent users and notes
- **Neon** — centrally hosted PostgreSQL database
- **libsodium** — password hashing and verification
- **CMake 3.16+** — build configuration
- **Qt Creator** — recommended development IDE
- **GitHub Actions** — initial CI workflow configuration
- **CTest** — automated test execution

## Prerequisites
1. **Windows or macOS.** The current CMake configuration explicitly rejects other platforms.
2. **Qt 6** with the Widgets and SQL components, a compatible C++ compiler, and Qt Creator. Qt 6 is the recommended development configuration.
3. **CMake 3.16 or newer** (Qt's installed version may require a newer CMake release).
4. Access to a PostgreSQL database, either through Neon or a local PostgreSQL installation.
5. The PostgreSQL **QPSQL Qt SQL driver** and its required runtime dependencies installed for your Qt kit.
6. **libsodium**:
   - **Windows:** The project expects the following files relative to the repository root:
     - `third_party/libsodium/include/sodium.h`
     - `third_party/libsodium/lib/libsodium.dll.a`
     - `third_party/libsodium/bin/libsodium-26.dll`

     The import library must be compatible with the compiler selected in Qt Creator. The bundled library is intended for MinGW. CMake copies the DLL next to the executable after a successful build.
   - **macOS:** Install libsodium and `pkg-config` so that CMake can locate the library.

> Do not commit database passwords, database connection strings containing credentials, `.env` files containing secrets, or local build output.

## Clone the repository

```bash
git clone https://github.com/Martina-ui/StudyNotes.git
cd StudyNotes
```

## PostgreSQL setup

StudyNotes supports both a centrally hosted Neon database and a local PostgreSQL database.

### Option 1 — Central database using Neon

Neon is the central database solution used by the StudyNotes team. Multiple application instances can connect to the same database and access shared persistent data.

1. Open the [Neon Console](https://console.neon.tech/).
2. Create a PostgreSQL project or obtain authorized access to the existing StudyNotes project.
3. Select the appropriate project, branch, database, and database role.
4. Click **Connect** to obtain the database connection information.
5. Identify the hostname, database name, role username, role password, port, and connection options.
6. If setting up a new database, execute the project's `schema.sql` using the Neon SQL Editor to create the required tables.
7. Configure the application environment variables using the connection information.

A Neon connection string typically follows this format:

```text
postgresql://USERNAME:PASSWORD@HOST/DATABASE?sslmode=require&channel_binding=require
```

When configuring StudyNotes, enter the individual connection values rather than the entire connection string.

Use the PostgreSQL database role password, not the password used to sign into the Neon website.

For an existing shared StudyNotes database, do not recreate or reset its schema unnecessarily.

### Option 2 — Local PostgreSQL

1. Start PostgreSQL and create a database named `studynotes_db`, or choose a different name and set `STUDYNOTES_DB_NAME` accordingly.
2. Create or select a PostgreSQL login that has permission to connect to the database and work with its tables.
3. Run the project's `schema.sql` against that database to create the `users` and `notes` tables.

For example, from a terminal with `psql` available:

```bash
psql -h localhost -U postgres -d studynotes_db -f schema.sql
```

Alternatively, open `schema.sql` in pgAdmin's Query Tool for the selected database and execute it.

The schema creates users with the default role `Student` and notes with the default visibility `Private`.

Supported roles are `Student` and `Admin`. Supported note visibility values are `Private` and `Public`.

## Database configuration

`DatabaseManager` reads the following environment variables when the application starts:

| Variable | Default | Purpose |
| --- | --- | --- |
| `STUDYNOTES_DB_HOST` | `localhost` | PostgreSQL hostname |
| `STUDYNOTES_DB_PORT` | `5432` | PostgreSQL port |
| `STUDYNOTES_DB_NAME` | `studynotes_db` | Database name |
| `STUDYNOTES_DB_USER` | `postgres` | PostgreSQL database role |
| `STUDYNOTES_DB_PASSWORD` | *(unset)* | PostgreSQL database role password |
| `STUDYNOTES_DB_OPTIONS` | `sslmode=prefer` | Additional PostgreSQL connection options |

### Neon configuration example

The following values are examples. Replace the hostname, database name, username, and password with the information provided by Neon.

| Variable | Example value |
| --- | --- |
| `STUDYNOTES_DB_HOST` | `your-neon-hostname.neon.tech` |
| `STUDYNOTES_DB_PORT` | `5432` |
| `STUDYNOTES_DB_NAME` | `neondb` |
| `STUDYNOTES_DB_USER` | `your-database-role` |
| `STUDYNOTES_DB_PASSWORD` | `your-database-role-password` |
| `STUDYNOTES_DB_OPTIONS` | `sslmode=require;channel_binding=require` |

Neon connection options are passed through Qt's `setConnectOptions()` function. Multiple options must be separated by semicolons rather than the ampersands used in PostgreSQL connection URLs.

`sslmode=require` requires an encrypted database connection. `channel_binding=require` requires channel binding during authentication and depends on support from the PostgreSQL client library.

### Windows PowerShell example — Neon

```powershell
$env:STUDYNOTES_DB_HOST = "your-neon-hostname.neon.tech"
$env:STUDYNOTES_DB_PORT = "5432"
$env:STUDYNOTES_DB_NAME = "neondb"
$env:STUDYNOTES_DB_USER = "your-database-role"
$env:STUDYNOTES_DB_PASSWORD = "your-database-role-password"
$env:STUDYNOTES_DB_OPTIONS = "sslmode=require;channel_binding=require"
```

### Git Bash or macOS terminal example — Neon

```bash
export STUDYNOTES_DB_HOST="your-neon-hostname.neon.tech"
export STUDYNOTES_DB_PORT="5432"
export STUDYNOTES_DB_NAME="neondb"
export STUDYNOTES_DB_USER="your-database-role"
export STUDYNOTES_DB_OPTIONS="sslmode=require;channel_binding=require"

read -s -p "Database password: " STUDYNOTES_DB_PASSWORD
export STUDYNOTES_DB_PASSWORD
echo
```

### Local PostgreSQL configuration example

| Variable | Example value |
| --- | --- |
| `STUDYNOTES_DB_HOST` | `localhost` |
| `STUDYNOTES_DB_PORT` | `5432` |
| `STUDYNOTES_DB_NAME` | `studynotes_db` |
| `STUDYNOTES_DB_USER` | `postgres` |
| `STUDYNOTES_DB_PASSWORD` | `your-local-password` |
| `STUDYNOTES_DB_OPTIONS` | `sslmode=prefer` |

Environment variables must be available to the **running application**.

When launching through Qt Creator, configure them under **Projects → Run → Environment**, or launch Qt Creator from a shell that has those variables set.

Database credentials must not be hard-coded into application source files or committed to the repository.

## Build and run with Qt Creator

1. Open Qt Creator and choose **File → Open File or Project**.
2. Select the repository's `CMakeLists.txt`.
3. Select a **Qt 6 desktop kit** with a compatible compiler. On Windows, make sure the kit matches the bundled libsodium import library.
4. Configure the CMake project. Resolve any missing Qt or libsodium dependencies reported during configuration.
5. Add the database environment variables under **Projects → Run → Environment**.
6. Build the project (**Ctrl+B** on Windows, or the Build command in Qt Creator).
7. Click **Run** to launch `StudyNotesUI`.

The application attempts to connect to PostgreSQL at startup and reports the connection result in Application Output.

A successful connection displays:

```text
StudyNotes database connected successfully!
```

A failed database connection will prevent database-backed functionality from working correctly.

### Optional command-line build

From a shell configured with a compatible Qt 6 compiler/toolchain and Qt installation:

```bash
cmake -S . -B build
cmake --build build
```

If CMake cannot locate Qt, supply the appropriate Qt installation prefix through `CMAKE_PREFIX_PATH`.

Run the resulting `StudyNotesUI` executable from the build output directory. Its exact location depends on the generator and configuration.

When launching outside Qt Creator, ensure that the Qt runtime libraries, QPSQL driver, PostgreSQL client libraries, and other required runtime dependencies are available.

## Multiple-client database access

Multiple StudyNotes application instances can access the same centrally hosted PostgreSQL database.

To configure multiple clients:

1. Configure each application instance using the same Neon database endpoint and database name.
2. Provide valid database role credentials and the required SSL connection options.
3. Build and launch each application instance.
4. Verify that each instance connects successfully.

To verify shared data:

1. Log into two application instances using the same test account.
2. Create a note in the first instance.
3. Open My Notes in the second instance and verify that the note appears.
4. Edit the note in the second instance.
5. Reopen My Notes in the first instance and verify that the updated content appears.
6. Delete the note in the first instance.
7. Reopen My Notes in the second instance and verify that the note has been removed.

Public notes can also be retrieved by different authenticated users connected to the same database.

StudyNotes retrieves updated data when the corresponding notes page is reopened. The application does not currently provide real-time synchronization of open pages.

## Using StudyNotes

- **Register / Log in:** Create a student account or sign in with an existing account.
- **Create Note:** Add a title, content, category, and visibility setting.
- **My Notes:** Browse, sort, edit, and delete your own notes.
- **Public Notes:** Browse and sort notes marked public by users.
- **My Profile:** View authenticated account information.
- **Admin Panel:** Available only to authenticated Admin users. Admins can review public notes. The Delete Note control is disabled pending integration of the separate note-deletion issue.

## Automated testing

The project includes two automated test suites covering account management, session handling, note management, sharing, ownership enforcement, and Admin moderation.

Both test suites use temporary SQLite databases to avoid modifying the application's shared Neon PostgreSQL data.

### Account and Session Tests

The automated account and session tests are located in:

```text
tests/all_accounted_for/
```

These tests cover:

- Registration validation
- Duplicate username handling
- Successful and unsuccessful authentication
- Password hashing and verification
- Session creation and logout
- Student and Admin authorization
- Public note retrieval through the AdminService
- Rejection of unauthorized Admin operations

**Test results:** All 35 automated checks passed.

### Note Management and Moderation Tests

The automated note management and moderation tests are located in:

```text
tests/noted_and_managed/
```

These tests cover:

- Note creation and input validation
- User-specific note retrieval
- Empty note list retrieval
- Note editing and deletion
- Note ownership enforcement using supplied user IDs
- Rejection of unauthorized editing and deletion
- Public and private note visibility
- Visibility changes in both directions
- Public-note retrieval and private-note exclusion
- Database persistence following creation, editing, and deletion
- Admin moderation authorization
- Unauthorized moderation access prevention
- Admin session and database role verification
- Private-note exclusion from Admin moderation results

**Test results:** All 60 automated checks passed.

### Run Tests with Qt Creator

Each test suite is configured as a separate CMake project.

1. Open the appropriate `CMakeLists.txt` file as a separate project in Qt Creator:
   - Account and session tests: `tests/all_accounted_for/CMakeLists.txt`
   - Note management and moderation tests: `tests/noted_and_managed/CMakeLists.txt`
2. Select a compatible Qt desktop kit with the required SQLite driver.
3. Configure and build the project.
4. Run the corresponding test executable:
   - Account and session tests: `AccountTestFiles`
   - Note management and moderation tests: `NoteTestFiles`
5. Review the test results in Application Output.

### Run Tests with CTest

Both test suites are registered with CTest. From each suite's configured test build directory, run:

```bash
ctest --output-on-failure
```

Ensure that the required Qt runtime libraries are available when executing tests outside Qt Creator.

### Automated Test Results

| Test Suite | Passed Checks | Failed Checks |
| --- | ---: | ---: |
| Account and Session Tests | 35 | 0 |
| Note Management and Moderation Tests | 60 | 0 |
| **Total** | **95** | **0** |

All 95 automated checks passed successfully.

### Testing Limitations

- The automated tests use SQLite. PostgreSQL and Neon integration are verified separately through manual application testing.
- Note ownership tests verify enforcement using supplied user IDs. They do not independently verify the authenticated session within NoteService.
- Admin deletion (Issue #15) was not implemented before the final submission. Consequently, the moderation tests cover authorization and public-note retrieval but do not cover Admin deletion. The Admin Delete Note control remains disabled.

## Development workflow

1. Pull the latest `main` branch before beginning new work.
2. Create a feature branch for the assigned issue.
3. Make a focused change, build with Qt Creator, and test the affected functionality.
4. Review your changes with `git diff` and `git status` before committing.
5. Avoid adding secrets or generated build files.
6. Push your feature branch and open a pull request targeting `main`.
7. Reference the relevant GitHub issue and describe how the change was tested.
8. Obtain review and merge through the repository's branch-protection workflow.

## Troubleshooting

| Problem | What to check |
| --- | --- |
| `QPSQL driver not loaded` | Verify that the Qt SQL PostgreSQL driver is installed and that PostgreSQL client libraries are accessible. |
| Database connection failed | Verify the hostname, port, database name, role username, role password, and connection options. |
| Neon password authentication failed | Use the PostgreSQL database role password rather than the Neon website account password. Verify the selected database branch and role. |
| Neon SSL connection failed | Verify the required SSL options and PostgreSQL client library compatibility. |
| Database tables do not exist | Verify that `schema.sql` has been executed against the correct database. |
| Database connection is unavailable | Check Application Output for startup connection errors and verify the application's runtime environment. |
| Notes are not updated across clients | Verify that both clients connect to the same database and reopen the corresponding notes page. |
| CMake cannot find Qt | Select a configured Qt kit in Qt Creator or set `CMAKE_PREFIX_PATH` to the Qt installation. |
| libsodium header/import library/DLL not found on Windows | Verify the exact `third_party/libsodium` file paths expected by `CMakeLists.txt`. |
| libsodium not found on macOS | Install libsodium and `pkg-config`; ensure that `pkg-config` can locate libsodium. |
| App launches from Qt Creator but not standalone | Ensure the Qt runtime, Qt SQL driver, PostgreSQL client libraries, and other required runtime dependencies are available. |
| Automated tests fail to launch | Verify the Qt runtime libraries, SQLite driver, and libsodium dependency are available. |
