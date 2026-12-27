# IPO Stalker — Architecture

This document explains how IPO Stalker works, why it is built the way it is, and what is
left to do. It is written for whoever picks the project up next, human or AI, without
access to earlier conversations. It describes `main` as of version **1.1.0**
(commit `b5a90f3`, November 2026).

Contents:

1. [What the program does](#1-what-the-program-does)
2. [Repository map](#2-repository-map)
3. [Runtime architecture](#3-runtime-architecture)
4. [Data model](#4-data-model)
5. [Data sources](#5-data-sources)
6. [Merging records](#6-merging-records)
7. [User interface](#7-user-interface)
8. [Build, tests, CI and releases](#8-build-tests-ci-and-releases)
9. [Conventions](#9-conventions)
10. [How to add a data source](#10-how-to-add-a-data-source)
11. [Technical debt and known issues](#11-technical-debt-and-known-issues)
12. [Planned and pending tasks](#12-planned-and-pending-tasks)
13. [History](#13-history)


## 1. What the program does

IPO Stalker is a small Qt Widgets desktop app (C++17, Qt 6 with a Qt 5.15 fallback,
GPLv3). It lives in the system tray and:

1. periodically scrapes public websites and APIs listing upcoming and recent IPOs
   (US, Europe, Japan, India, Australia);
2. merges what it finds into one local SQLite database, one row per company;
3. shows IPOs from roughly the last month and the future in a sortable table;
4. reminds the user about IPOs they flagged with tray notifications 48 hours, 24 hours and
   1 hour before the expected date.

It has no server component and no accounts. All data stays on the user's machine.


## 2. Repository map

```
CMakeLists.txt            Build definition; the only place the version number lives
README.md                 User-facing docs (data sources, build, release, config)
Architecture.md           This file
LICENSE                   GPLv3

inc/, src/                Headers and sources (one .hpp per .cpp, same name)
  main.cpp                Entry point: QApplication, --help/--version, single-instance guard
  mainwindow.*            Main window: table, status bar, tray, notifications, About dialog
  traymenu.*              Tray icon context menu (Toggle, About, Quit)
  scraper.*               Owns all data sources and the shared QNetworkAccessManager
  data-source.*           Base class for data sources (async HTTP GET helper, timer)
  data-sources/*          One class per website/API (see section 5)
  db.*                    SQLite storage, in-memory cache, record merging
  html.*                  Tiny regex-based HTML helpers (entities, text, table rows)
  ipo.hpp                 The Ipo struct and the IpoStatus/IpoRegion enums
  settings.*              Thin QSettings (INI) wrapper
  runguard.*              Single-instance lock (QLockFile)
  common.hpp              IntKeyStrValPair, used for enum <-> string tables

ui/mainwindow.ui          Qt Designer form (just a QTreeWidget in a QMainWindow)
res/
  resources.qrc           Embedded resources (SVG icon, stylesheet)
  images/                 ipo-stalker.svg (master), .png (1024 px), .ico (Windows)
  stylesheets/ipo-stalker.qss   Default dark theme
  ipo-stalker.rc.in       Windows resource template (icon, VERSIONINFO), configured by CMake

tests/tests.cpp           Offline tests: parsers against fixtures, merge rules (no QtTest)
dist/
  ipo-stalker.desktop     Linux desktop entry (installed by CMake)
  macos-app.sh            Turns build/ipo-stalker.app into a deployable, signed, zipped .app
assets/screenshot.png     README screenshot (outdated, predates 1.1.0)
.github/workflows/
  ci.yml                  Build and test on push/PR (Ubuntu Qt 6 + Qt 5, macOS, Windows)
  cd.yml                  On release creation: build packages and attach them to the release
```


## 3. Runtime architecture

```
                      ┌─────────────────────────── main thread (only thread) ────────────────────────────┐
                      │                                                                                   │
 QTimer per source ──►│  DataSource subclasses ──get()──► QNetworkAccessManager (shared, cookie jar)     │
                      │        │  parse HTML/JSON in reply callback                                      │
                      │        ▼                                                                          │
                      │  emit ipoInfoObtainedSignal(QList<Ipo>)                                           │
                      │        │  (Scraper connects every source)                                         │
                      │        ▼                                                                          │
                      │  Db::processNewlyObtainedData() ── match + merge ──► SQLite (INSERT/UPDATE)       │
                      │        │  emit ipoRecordsRetrievedSignal(changed records)                         │
                      │        ▼                                                                          │
                      │  MainWindow: redrawTable() from Db::ipos(), checkNotifications() ──► tray message │
                      └───────────────────────────────────────────────────────────────────────────────────┘
```

Key decisions:

- **Single-threaded, fully asynchronous.** There are no worker threads. `DataSource::get()`
  wraps `QNetworkAccessManager::get()` and calls a handler lambda when the reply finishes.
  Parsing is fast and happens in that callback. Before 1.1.0, sources were `QThread`
  subclasses that busy-waited on `processEvents()` (and one slept for 5 s, freezing the
  UI). Don't reintroduce blocking calls.
- **One shared `QNetworkAccessManager`**, owned by `Scraper`. Its default cookie jar is
  what lets `nseindia.com` work: the site has to be visited before its API is called.
- **Requests**: browser-like `User-Agent` (`DATA_SOURCE_USER_AGENT` in `data-source.hpp`),
  `Accept-Language: en-US`, redirects followed unless they downgrade security
  (`NoLessSafeRedirectPolicy`), 30 s transfer timeout. Per-request extra headers are passed
  as `DataSource::Headers`.
- **Scheduling**: each source sets its own interval (`setQueryInterval`, 1 to 8 hours). On
  startup `Scraper::start()` spreads the first runs over 30 s. Sources needing several
  requests (Nasdaq months, Euronext pages, NSE endpoints) space them out with
  `QTimer::singleShot`.
- **Lifetime safety**: reply handlers capture a `QPointer<DataSource>`, so a reply arriving
  after the source is destroyed is ignored. Replies are `deleteLater()`'d.
- **The database is the source of truth for the UI.** `Db` keeps every record in memory
  (`allIpos`) and the UI always redraws from `Db::ipos()`, not from signal payloads.
- **Single instance**: `RunGuard` takes a `QLockFile` named after a SHA-1 of the program name
  plus the user name, in the runtime dir (or temp dir). A second instance prints
  "already running" and exits.
- **Tray-first**: `setQuitOnLastWindowClosed(false)`. Closing the window hides it if a tray
  exists, and quits otherwise. Ctrl+Q quits, Esc hides, F1 shows About.

### Files on disk

Paths come from `QSettings(IniFormat, UserScope, "ipo-stalker", "ipo-stalker")`. On Linux,
everything lives in `~/.config/ipo-stalker/`:

| File | Purpose |
|:-----|:--------|
| `ipo-stalker.ini` | Settings: `geometry` (hex), `sortColumn`, `sortOrder` (`asc`/`desc`), `Secrets/finnhubApiKey` |
| `ipo-stalker.sqlite` | The database |
| `ipo-stalker.qss` | Optional user stylesheet, appended to the built-in one |


## 4. Data model

### `Ipo` (inc/ipo.hpp)

| Field | Notes |
|:------|:------|
| `id` | SQLite rowid, 0 for records not stored yet |
| `is_important` | "Flagged" by the user (🚩), drives notifications |
| `last_notification` | Last reminder threshold sent, in hours (48, 24, 1); 0 = none yet. Reset when the expected date changes or the IPO gets re-flagged |
| `filed_date`, `expected_date`, `priced_date`, `withdrawn_date` | `QDateTime`, date-only in practice (midnight local time), invalid when unknown |
| `company_name` | As given by the first source that saw it |
| `ticker`, `stock_exchange`, `market_sector`, `company_website` | Last non-empty value from any source wins |
| `status` | `IpoStatus`, see below |
| `region` | `IpoRegion`, one per record (see debt) |
| `sources` | Names of data sources that contributed, e.g. `nasdaq.com,finnhub.io` |
| `notes`, `meta` | Present in schema, unused so far |
| `log` | Append-only, human-readable history of every change (shown via right-click → Show history) |

**Status lifecycle:** `FILED → EXPECTED → PRICED`, with `WITHDRAWN` possible from any state.
`PRICED` means listed/trading, and the UI calls it "listed" (DB code `lst`). Statuses never
move backwards. A record with a withdrawal date is always `WITHDRAWN`.

### SQLite schema

One table, `initial_offerings`, created with `CREATE TABLE IF NOT EXISTS` in
`Db::createTables()`. Columns mirror the struct plus an unused `type VARCHAR`. Storage
conventions:

- dates are ISO-8601 strings (`Qt::ISODate`), NULL when unknown; rows written by 1.0.x
  may have millisecond-precision strings, and `dbToDate()` accepts both;
- `status` is a 3-letter code (`fld`, `exp`, `lst`, `wdr`, `unk`);
- `region` is a short code (`us`, `ja`, `fr`, `as`, …; see `regionEnumRegionStrTable` in `db.cpp`);
- `sources` is comma-separated.

**Never change existing region/status codes**: they are persisted. Enum *values* are not
persisted, so new enum entries can go anywhere.

There is no schema version or migration mechanism yet (see debt).


## 5. Data sources

| Class | Name (= `sources` entry) | Region | Interval | What it fetches |
|:------|:-------------------------|:-------|:---------|:----------------|
| `DataSourceNasdaq` | `nasdaq.com` | US | 6 h | `api.nasdaq.com/api/ipo/calendar?date=YYYY-MM` for this and next month: priced, upcoming, filed, withdrawn. Needs `Accept`/`Origin`/`Referer` headers like the website sends. Dates are `M/d/yyyy` and not zero-padded |
| `DataSourceFinnhub` | `finnhub.io` | US | 1 h | `finnhub.io/api/v1/calendar/ipo` from −1 to +3 months. **Disabled without** `Secrets/finnhubApiKey` (free key) |
| `DataSourceOtcbbSwingtradebot` | `otcbb.swingtradebot.com` | US (OTC) | 6 h | HTML table of recent IPOs. Columns located by header name; listing date from a date column or "days since IPO" |
| `DataSourceEuronext` | `euronext.com` | BE, FR, IE, IT, NL, NO, PT | 8 h | HTML `live.euronext.com/en/ipo-showcase` pages 0–1 (20 rows each, newest first). Columns: Date (dd/MM/yyyy), Company, Ticker, ISIN, Location, Market. Future date → `EXPECTED`, otherwise `PRICED` |
| `DataSourceJpx` | `jpx.co.jp` | Japan | 4 h | HTML `jpx.co.jp/english/listing/stocks/new/index.html`. Two `<tr>` per company: (date of listing + approval date, name, code) then (market segment). Approval date stored as `filed_date` |
| `DataSourceNseIndia` | `nseindia.com` | India | 3 h | Visits `www.nseindia.com/` for cookies, then JSON `/api/ipo-current-issue`, `/api/all-upcoming-issues?category=ipo`, `/api/public-past-issues` (last 30 days). Issue end date → expected date, listing date → priced. SME issues → exchange "NSE Emerge" |
| `DataSourceAsx` | `asx.com.au` | Australia | 6 h | HTML `asx.com.au/listings/upcoming-floats-and-listings`: one `<h2-4>` heading per company ("Name - Thursday 12 November 2026 …") followed by a label/value table (Listing date, Security code, Contact details, Principal activities). "Withdrawn" → `WITHDRAWN`, no date → `FILED` |

Every parser is a **static, network-free function** (`parsePage`, `parseCalendar`,
`parseIssues`) so it can be tested with fixtures. Finnhub is the exception (see debt).
Functions that depend on "today" take it as a parameter.

**Live verification status:** the 1.1.0 parsers were written against each site's structure
as observed in November 2026 (via web research), and are covered by fixture tests. They
were developed in a sandbox that could not reach these sites, so **none of them has been run
against the live sites by the developer.** Verify each with a Debug build first (see
section 12).

Removed in 1.1.0: `edelweiss.in` (business became Nuvama, API gone) and
`ipo-cal.appspot.com` (API requires an auth key since Nov 2023). They were replaced by
`nseindia.com` and `jpx.co.jp`.


## 6. Merging records

`Db::processNewlyObtainedData(list, sourceName)` runs for every batch a source emits. For each
retrieved IPO it looks for an existing record with `Db::checkIfSameIpo()`:

1. if both regions are known and differ → **not** the same;
2. same non-empty ticker (case-insensitive) **and** same region → same;
3. otherwise same `Db::normalizeCompanyName()`: lowercase, `&`→`and`, dots removed,
   non-word characters → spaces, Japanese `（株）`/`株式会社` removed, then trailing
   legal-form words stripped (`inc`, `corp`, `ltd`, `plc`, `sa`, `nv`, `ag`, `asa`,
   `holdings`, `group`, …, see list in `db.cpp`) and a leading `the`. It never strips down to
   an empty string.

If matched, `Db::mergeIpo()` applies these rules (all pure and unit-tested):

- a date is only overwritten by a **valid** different date (sources often know only one
  date; 1.0.x wiped the others);
- a new expected date resets `last_notification`;
- status is recomputed from known dates and the retrieved status, never moving backwards;
  withdrawal always wins;
- ticker / exchange / sector / website / region: a non-empty (known) retrieved value overwrites;
- the source name is added to `sources`;
- every change appends a line to `log`.

Only changed records are written (`UPDATE … WHERE id = :id`) and re-emitted. Unmatched IPOs
are inserted. Matching is a linear scan over all records ever stored (fine for thousands of
rows, see debt).


## 7. User interface

- `QTreeWidget` used as a flat table. Hidden column 0 holds the record id
  (`UI_ROLE_IPO_ID`) and a "most relevant date" sort key, which is the default sort
  (descending). Every column has a `UI_ROLE_SORT_KEY` (dates as `yyyyMMddHHmm`), and
  `IpoTreeWidgetItem::operator<` compares those. The chosen sort column/order is saved.
- `redrawTable()` rebuilds all items from `Db::ipos()` while preserving selection and
  scroll position. It runs on new data and every 15 minutes, so "past" date colouring and the
  visible window stay current.
- **Visible rows**: any date within the last 31 days or in the future, plus flagged IPOs that
  haven't listed or been withdrawn yet.
- Past dates use the palette's disabled text colour. The listing date of withdrawn IPOs is
  struck through. Websites are underlined, and double-clicking one opens it.
- **Interactions**: double-click toggles the flag (on the Website column it opens the URL);
  right-click menu has Flag/Unflag, Open company website, Copy ticker, Copy company name,
  Show history.
- **Status bar**: "N IPOs shown · last update at HH:MM", plus a `vX.Y.Z` button
  (`#versionButton`) opening the About dialog.
- **Notifications**: `checkNotifications()` every 60 s and after new data. Only when a tray
  with message support exists.
- Strings for statuses/regions are `#define`s with emoji (flags render as letters on
  systems without colour-emoji fonts, e.g. Windows).
- Theme: `res/stylesheets/ipo-stalker.qss` (dark). Under Qt 5 a hack adds a top margin to the
  vertical scrollbar so it doesn't overlap the header.


## 8. Build, tests, CI and releases

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # Debug defines DEBUG → scraper logging via qDebug
cmake --build build --parallel
ctest --test-dir build --output-on-failure        # offline tests
```

- Targets: `ipo-stalker-core` (static library: everything but the GUI, links Core/Network/Sql),
  `ipo-stalker` (GUI executable), `ipo-stalker-tests` (option `IPO_STALKER_BUILD_TESTS`, ON by
  default), `install`/`uninstall`.
- Compile definitions: `PROG_NAME="ipo-stalker"`, `PROG_VERSION="1.1.0"` (from `project()`),
  `DEBUG` in Debug builds.
- `find_package(QT NAMES Qt6 Qt5 …)`: Qt 6 preferred, Qt 5.15 minimum. Linux needs the
  SQLite driver (`libqt6sql6-sqlite`) at runtime.
- `tests/tests.cpp` is a plain executable with `CHECK`/`CHECK_EQ` macros. It has 82 checks
  covering HTML helpers, every parser except Finnhub, name normalization, matching and merge
  rules. Its fixtures mirror the sites' real markup and JSON. When a site changes, update the
  fixture first, watch the test fail, then fix the parser.
- **CI** (`ci.yml`, push/PR to `main`): Ubuntu 24.04 + system Qt 6, Ubuntu 22.04 + system Qt 5,
  macOS 14 + Qt 6.8.3, Windows 2022 + Qt 6.8.3 (MSVC); build and ctest.
- **CD** (`cd.yml`, on GitHub release *created*, modelled on Y2Z/monolith's CD):
  1. `version` job: fails unless the tag (with or without leading `v`) equals the CMake version;
  2. `linux_appimage` (x86_64 on `ubuntu-22.04`, aarch64 on `ubuntu-22.04-arm`): distro Qt 6.2,
     linuxdeploy + Qt plugin (X11 + Wayland platform plugins) → `IPO-Stalker-<arch>.AppImage`;
  3. `macos_app` (both on `macos-latest`/Apple silicon; Intel cross-compiled with
     `CMAKE_OSX_ARCHITECTURES`, Qt's universal binaries): `dist/macos-app.sh` runs macdeployqt,
     thins to one arch with `ditto --arch`, generates the `.icns`, ad-hoc signs, zips →
     `IPO-Stalker-macos-{aarch64,x86_64}.zip`; deployment target macOS 12;
  4. `windows`: windeployqt → `IPO-Stalker-windows-x86_64.zip`.
  Uploads use `gh release upload "$TAG" … --clobber`.
- **Releasing**: bump `VERSION` in `CMakeLists.txt` (the only place), merge, create a GitHub
  release tagged `vX.Y.Z`.


## 9. Conventions

- **Code style**: 4-space indent, braces on the same line except for function bodies,
  `#pragma once`, one class per file pair, `inc/x.hpp` ↔ `src/x.cpp`. Includes sorted: Qt
  first, then project headers. Constants are `#define`s prefixed by module
  (`DATA_SOURCE_NASDAQ_…`, `UI_…`, `DB_…`). Member functions in `.cpp` files appear in
  alphabetical order.
- Data source names (`setName`) are the site's domain. They are persisted in `sources`, so
  don't rename them casually.
- Keep the program small. Qt Core/Gui/Network/Sql/Widgets only; QtWebEngine was
  deliberately dropped in 1.1.0.
- **Delivering changes (maintainer's workflow)**: the maintainer works on an air-gapped
  machine and moves changes over by USB as patch files, **one patch per commit**, applied
  with `git apply` (not `git am`). Name them with the project prefix and apply-order
  number, e.g. `ipo-stalker-0001-short-description.patch`. Create them with
  `git format-patch --binary <base>..HEAD` and rename. Check they apply in order on a fresh
  clone of `main` before handing them over. The maintainer's Linux test laptop has only
  Qt 5, so keep the Qt 5.15 fallback compiling.
- Commit messages: imperative subject, body explaining why, bullet lists for multiple changes.


## 10. How to add a data source

1. Create `inc/data-sources/<name>.hpp` and `src/data-sources/<name>.cpp` with a class deriving
   from `DataSource`. In the constructor call `setName("<domain>")` and
   `setQueryInterval(<seconds>)`.
2. Put parsing in a **static** function taking the response (and "today" if relevant) and
   returning `QList<Ipo>`. Use `Html::tableRows()` / `Html::elements()` / `Html::toText()`
   for HTML and `QJsonDocument` for JSON. Dates: `QDateTime(date, QTime(0, 0))`. Never use
   `currentDateTime()` for record dates, or records get rewritten on every scrape.
3. `queryData()` calls `get(url, handler, headers)`. The handler checks `status == 200`, parses,
   and emits `ipoInfoObtainedSignal(ipos)` if non-empty. Space out multiple requests with
   `QTimer::singleShot`.
4. If the region is new: add it to `IpoRegion` (`ipo.hpp`), a **new unique** persisted code in
   `db.cpp` (`regionEnumRegionStrTable`), and a display string with a flag in `mainwindow.cpp`
   (`ipoRegionKeyUiIpoRegionValTable`).
5. Register it in `Scraper::Scraper()` and add both files to `ipo-stalker-core` in
   `CMakeLists.txt`.
6. Add a fixture-based test in `tests/tests.cpp` and a row to the README's data source table.


## 11. Technical debt and known issues

Roughly ordered by impact.

**Data quality / scraping**
- **Scrapers unverified against live sites** (section 5). Expect at least one to need fixes,
  most likely `nseindia.com` (aggressive bot protection) and `otcbb.swingtradebot.com`
  (unknown whether the OTC subdomain still exists; SwingTradeBot's main site lists NYSE/NASDAQ
  IPOs, which would duplicate Nasdaq).
- **Field flip-flopping between sources**: "last non-empty value wins" for ticker, exchange,
  sector and website. If two sources disagree (e.g. Nasdaq "NASDAQ Global" vs Finnhub
  "NASDAQ Global Select"), each scrape overwrites the other's value, causing an UPDATE and
  a log line every time. Fix with per-field source priority, or by only filling empty fields
  unless the source is authoritative for that field.
- **Scrape failures are silent** outside Debug builds. No per-source "last success / last
  error" state, no UI indication, no retry/backoff (just the next interval).
- **Single `region` per record**: Euronext dual listings (e.g. "Paris, Brussels") keep only
  the first (`TODO` in `euronext.cpp`). Same company listing in two regions becomes two records
  (by design of `checkIfSameIpo`), which may or may not be desired.
- **Name matching is heuristic**: stripping `group`/`holdings` can merge distinct companies
  ("Foo Group" vs "Foo Holdings"). No manual merge/split in the UI.
- **No time zones**: all dates are midnight local time. An expected date of "12 Nov" in Tokyo
  triggers "1 hour before" at 23:00 on 11 Nov local time. Expected dates mean different things
  per source (Nasdaq: pricing date; NSE: subscription close; Euronext/JPX/ASX: listing date).
- `html.cpp` is regex-based: nested tables, comments containing markup or `<tr>` inside
  attributes will confuse it. Fine for the current pages.
- Finnhub has no static parser and no test. Its parsing lives in `parseReply()`.
- `DataSource::lastUsed` is set but never read.

**Database**
- No schema version or migrations; `CREATE TABLE IF NOT EXISTS` only. Add a
  `PRAGMA user_version` check before the next schema change.
- Every record ever seen stays in memory and in the DB forever; matching is O(records) per
  retrieved IPO. No indexes. Fine up to tens of thousands of rows; add pruning/archiving or a
  normalized-name index eventually.
- Unused columns: `type`, `notes`, `meta`. Notes are planned (section 12); `type` was meant for
  equity/debt/direct listing.
- The Finnhub API key is stored in plain text in the INI file.

**UI**
- Whole-table rebuild on every change (fine for hundreds of visible rows). A
  `QAbstractTableModel` + `QSortFilterProxyModel` + `QTableView` would be cleaner and enable
  filtering.
- No search/filter (by region, status, flagged), no settings dialog (API key, intervals,
  enabled sources, visible window length), no translations (strings are `tr()`-wrapped but no
  `.ts` files), screenshot in README is outdated.
- Starting a second instance just exits; it should bring the running instance's window to
  front (e.g. via `QLocalServer`/`QLocalSocket`).
- Region/status display strings are `#define`s with emoji. Flag emoji don't render on Windows.
- `TrayMenu` uses old string-based `SIGNAL()`/`SLOT()` connects and manually deletes child
  actions (harmless, but inconsistent with the rest).
- Qt 5 scrollbar margin hack in `MainWindow::applyStyle()`; remove when Qt 5 support is dropped.

**Build / packaging**
- **CD has never run** on GitHub yet. The Linux packaging path was only partly exercised
  locally (with a Qt lacking the xcb plugin), and the macOS/Windows packaging steps weren't run
  at all. The Windows `.rc` (icon + VERSIONINFO) was only checked by configuring the template.
- The **Qt 5.15 fallback was never compiled by the developer** (only CI's Ubuntu 22.04 Qt 5 job
  covers it).
- macOS app is ad-hoc signed, not notarized (users must right-click → Open). The Intel build
  isn't tested in CD (it's cross-compiled; tests run only on arm64).
- windeployqt/macdeployqt ship every SQL driver plugin (only SQLite is needed); packages could be
  slimmer.
- AppImages are built against Ubuntu 22.04's Qt 6.2. Newer Qt features (6.5+) would require
  switching the Linux CD job to install-qt-action.
- No Flatpak/Snap/Homebrew/winget packaging; no Windows arm64 build.


## 12. Planned and pending tasks

**Next up**
1. Run a Debug build on a connected machine and verify every data source against the live
   site; fix parsers, updating fixtures first (section 8).
2. Cut the first release (`v1.1.0`) to exercise CD end to end; fix whatever breaks in
   packaging. Check the AppImage on X11 and Wayland, both macOS zips, and the Windows zip
   (icon, version in file properties).
3. Fix field flip-flopping between sources (section 11).
4. Surface per-source health: last successful scrape time and last error, e.g. in a
   tooltip or a "Sources" dialog.

**More markets** (requested: "more markets added")
- **Hong Kong (HKEX)**: researched briefly, no clean source found yet (hkexnews "New Listing
  Information" pages are candidates).
- **Canada (TSX/TSXV)**: `IPO_REGION_NA_CANADA` already exists but has no source.
- **United Kingdom (LSE)**, **Nasdaq Nordic/Baltic** (Stockholm, Copenhagen, Helsinki, …),
  **Singapore (SGX)**, **South Korea (KRX/KIND)**, **mainland China (SSE/SZSE)**, **Germany
  (Deutsche Börse)**, **Warsaw (GPW)**.
- BSE India (NSE already covers most Indian IPOs).

**Features**
- Notes per IPO (the `notes` column exists).
- Filter/search bar; region and status filters; "flagged only" view.
- Settings dialog (Finnhub key, enabled sources, intervals, history window, notification
  thresholds).
- Bring the existing instance to front on second launch.
- Export (CSV/iCal) of flagged IPOs.
- Translations.
- Refreshed README screenshot.

**Packaging**
- macOS notarization (needs an Apple Developer ID), Windows code signing.
- Optional: Flatpak, Homebrew cask, winget, Windows arm64.


## 13. History

- **1.0.x (2021)**: qmake + Qt 5 (+ QtWebEngine for two scrapers), `QThread`-based blocking
  scrapers; sources: nasdaq.com, finnhub.io, euronext.com, otcbb.swingtradebot.com,
  ipo-cal.appspot.com (Japan), edelweiss.in (India).
- **1.1.0 (Nov 2026)**, revival:
  - CMake and Qt 6 (Qt 5.15 fallback); async single-threaded networking; QtWebEngine and
    Core5Compat dropped.
  - Database fixes: date wiping, status regressions, unsafe destructor, NULL handling; better
    company matching.
  - UI: sortable columns, context menu, status bar, tray fallback, notifications for flagged
    IPOs.
  - Scraper updates: Nasdaq date format, Euronext URL; NSE replaces Edelweiss, JPX replaces
    ipo-cal; new ASX source.
  - Offline tests; CD release packaging; version shown in the app (About dialog, `--version`,
    status bar, Windows file properties).
