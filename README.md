# IPO Stalker

Reminder system for upcoming IPOs.  Features automatic built-in scraping mechanism that aggregates data from multiple data sources.

[![screenshot](assets/screenshot.png)](assets/screenshot.png)

## Data Sources

| Region | Marketplace | Name | Description |
|:-------|:------------|:-----|:------------|
| 🇺🇸 North America (US) | NASDAQ<br/>NYSE | `nasdaq.com` | Filed, upcoming, recently priced and withdrawn US IPOs |
| 🇺🇸 North America (US) | NASDAQ<br/>NYSE | `finnhub.io` 🔑 | Recently listed and upcoming US IPOs |
| 🇺🇸 North America (US) | OTC Markets | `otcbb.swingtradebot.com` | Recently listed OTC IPOs |
| 🇯🇵 East Asia (Japan) | TSE (Prime, Standard, Growth, TOKYO PRO) | `jpx.co.jp` | Recently listed and upcoming Japanese IPOs |
| 🇮🇳 South Asia (India) | NSE<br/>NSE Emerge (SME) | `nseindia.com` | Open, upcoming and recently listed Indian IPOs |
| 🇦🇺 Oceania (Australia) | ASX | `asx.com.au` | Upcoming Australian floats |
| 🇧🇪 Europe (Belgium)<br/>🇫🇷 Europe (France)<br/>🇮🇪 Europe (Ireland)<br/>🇮🇹 Europe (Italy)<br/>🇳🇱 Europe (Netherlands)<br/>🇳🇴 Europe (Norway)<br/>🇵🇹 Europe (Portugal) | Euronext<br/>Euronext Growth<br/>Euronext Access | `euronext.com` | Recently listed and upcoming European IPOs |

🔑 requires a free API key, see [Configuration](#configuration).


## Usage

* Double-click a row to flag it 🚩; flagged IPOs trigger a desktop notification 48 hours, 24 hours and 1 hour before their expected date
* Right-click a row to open the company website, copy the ticker or company name, edit personal notes 📝, or see the record's history (which data source changed what and when)
* Use the filter bar (<kbd>Ctrl</kbd>+<kbd>F</kbd>) to search by company, ticker, exchange, sector, or notes, or filter by region, status, or flagged IPOs
* Press <kbd>F5</kbd> / <kbd>Ctrl</kbd>+<kbd>R</kbd> (or click **Refresh**) to refresh all enabled data sources immediately; click the **Sources** indicator in the status bar to inspect per-source health
* Press <kbd>Ctrl</kbd>+<kbd>,</kbd> (or click **Settings**) to configure the Finnhub API key, toggle data sources, adjust visible history days, or toggle notifications
* Click column headers to sort
* <kbd>F1</kbd>, the version number in the bottom right corner or the tray menu show the About dialog; `ipo-stalker --version` prints the version
* Closing the window hides it into the system tray; launching IPO Stalker again raises the existing window, and <kbd>Ctrl</kbd>+<kbd>Q</kbd> or the tray menu quits


## Download

Prebuilt packages are attached to every [release](https://github.com/Nerd-Trader/IPO-Stalker/releases):

| Platform | File |
|:---------|:-----|
| GNU/Linux (x86_64) | `IPO-Stalker-x86_64.AppImage` |
| GNU/Linux (arm64) | `IPO-Stalker-aarch64.AppImage` |
| macOS (Apple silicon) | `IPO-Stalker-macos-aarch64.zip` |
| macOS (Intel) | `IPO-Stalker-macos-x86_64.zip` |
| Windows (x86_64) | `IPO-Stalker-windows-x86_64.zip` |

AppImages need to be made executable first (`chmod +x IPO-Stalker-*.AppImage`).
The macOS app isn't notarized: the first time, open it with right-click → Open.
The macOS app requires macOS 12 or newer.


## Build

Requirements: CMake 3.16+, a C++17 compiler, and Qt 6 (Core, Gui, Network, Sql with the SQLite driver, Widgets).
Qt 5.15 is still supported as a fallback when Qt 6 isn't installed.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --parallel

On Debian/Ubuntu the dependencies can be installed with:

    sudo apt install cmake g++ qt6-base-dev libqt6sql6-sqlite libgl-dev

For a debug build (prints scraper activity to the terminal) use `-DCMAKE_BUILD_TYPE=Debug`.

Offline tests for the scrapers' parsers and record merging:

    ctest --test-dir build --output-on-failure


## Release

The version lives in one place, the `project()` call in `CMakeLists.txt`.
Bump it, then create a GitHub release tagged with the same version (`v1.1.0` or `1.1.0`):
the CD workflow refuses to build releases whose tag doesn't match, and attaches packages for every platform to the release.


## Install

    sudo cmake --install build


## Uninstall

    sudo cmake --build build --target uninstall


## Configuration

Settings live in `~/.config/ipo-stalker/ipo-stalker.ini` (Linux), along with the database (`ipo-stalker.sqlite`).

To enable the `finnhub.io` data source, [get an API key](https://finnhub.io/register) and add it to the settings file:

    [Secrets]
    finnhubApiKey=your_secret_finnhub_api_key


## Customize

Placing a file named `ipo-stalker.qss` into `~/.config/ipo-stalker/` will serve as custom stylesheet for the program.
You can use [ipo-stalker.qss](res/stylesheets/ipo-stalker.qss) for reference.
