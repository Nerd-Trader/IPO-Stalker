#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDebug>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSpinBox>
#include <QStatusBar>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "common.hpp"
#include "mainwindow.hpp"
#include "ui_mainwindow.h"

#define UI_TABLE_COLUMN_INDEX_ID                       0
#define UI_TABLE_COLUMN_INDEX_IMPORTANT                1
#define UI_TABLE_COLUMN_INDEX_NAME                     2
#define UI_TABLE_COLUMN_INDEX_TICKER                   3
#define UI_TABLE_COLUMN_INDEX_STATUS                   4
#define UI_TABLE_COLUMN_INDEX_FILING_DATE              5
#define UI_TABLE_COLUMN_INDEX_EXPECTED_DATE            6
#define UI_TABLE_COLUMN_INDEX_LISTED_OR_WITHDRAWN_DATE 7
#define UI_TABLE_COLUMN_INDEX_REGION                   8
#define UI_TABLE_COLUMN_INDEX_EXCHANGE                 9
#define UI_TABLE_COLUMN_INDEX_SECTOR                   10
#define UI_TABLE_COLUMN_INDEX_WEBSITE                  11

#define UI_IPO_IMPORTANT_STR "🚩"
#define UI_IPO_NOTES_STR     "📝"

#define UI_ROLE_SORT_KEY    (Qt::UserRole + 1)
#define UI_ROLE_IPO_ID      (Qt::UserRole + 2)
#define UI_ROLE_REGION      (Qt::UserRole + 3)
#define UI_ROLE_STATUS      (Qt::UserRole + 4)
#define UI_ROLE_IMPORTANT   (Qt::UserRole + 5)
#define UI_ROLE_SEARCH_TEXT (Qt::UserRole + 6)

#define UI_VISIBLE_HISTORY_DAYS   31
#define UI_REFRESH_INTERVAL       (15 * 60) // Seconds

#define NOTIFICATION_CHECK_INTERVAL 60 // Seconds
#define NOTIFICATION_DURATION       15 // Seconds

#define UI_IPO_STATUS_SEPARATOR_STR " → "
#define UI_IPO_STATUS_FILED_STR     "📝"
#define UI_IPO_STATUS_EXPECTED_STR  UI_IPO_STATUS_FILED_STR UI_IPO_STATUS_SEPARATOR_STR "🕑"
#define UI_IPO_STATUS_PRICED_STR    UI_IPO_STATUS_EXPECTED_STR UI_IPO_STATUS_SEPARATOR_STR "✅"
#define UI_IPO_STATUS_WITHDRAWN_STR UI_IPO_STATUS_EXPECTED_STR UI_IPO_STATUS_SEPARATOR_STR "❌"
#define UI_IPO_STATUS_UNKNOWN_STR   ""

#define UI_IPO_REGION_EA_JAPAN_STR       "🇯🇵 East Asia (Japan)"
#define UI_IPO_REGION_EU_BELGIUM_STR     "🇧🇪 Europe (Belgium)"
#define UI_IPO_REGION_EU_FRANCE_STR      "🇫🇷 Europe (France)"
#define UI_IPO_REGION_EU_IRELAND_STR     "🇮🇪 Europe (Ireland)"
#define UI_IPO_REGION_EU_ITALY_STR       "🇮🇹 Europe (Italy)"
#define UI_IPO_REGION_EU_NETHERLANDS_STR "🇳🇱 Europe (Netherlands)"
#define UI_IPO_REGION_EU_NORWAY_STR      "🇳🇴 Europe (Norway)"
#define UI_IPO_REGION_EU_PORTUGAL_STR    "🇵🇹 Europe (Portugal)"
#define UI_IPO_REGION_EU_UK_STR          "🇬🇧 Europe (UK)"
#define UI_IPO_REGION_NA_CANADA_STR      "🇨🇦 North America (Canada)"
#define UI_IPO_REGION_NA_USA_STR         "🇺🇸 North America (US)"
#define UI_IPO_REGION_OC_AUSTRALIA_STR   "🇦🇺 Oceania (Australia)"
#define UI_IPO_REGION_SA_INDIA_STR       "🇮🇳 South Asia (India)"
#define UI_IPO_REGION_GLOBAL_STR         "🌎 Global"
#define UI_IPO_REGION_UNKNOWN_STR        "Unknown"

const struct IntKeyStrValPair ipoRegionKeyUiIpoRegionValTable[] = {
    { IPO_REGION_EA_JAPAN,       UI_IPO_REGION_EA_JAPAN_STR },
    { IPO_REGION_EU_BELGIUM,     UI_IPO_REGION_EU_BELGIUM_STR },
    { IPO_REGION_EU_FRANCE,      UI_IPO_REGION_EU_FRANCE_STR },
    { IPO_REGION_EU_IRELAND,     UI_IPO_REGION_EU_IRELAND_STR },
    { IPO_REGION_EU_ITALY,       UI_IPO_REGION_EU_ITALY_STR },
    { IPO_REGION_EU_NETHERLANDS, UI_IPO_REGION_EU_NETHERLANDS_STR },
    { IPO_REGION_EU_NORWAY,      UI_IPO_REGION_EU_NORWAY_STR },
    { IPO_REGION_EU_PORTUGAL,    UI_IPO_REGION_EU_PORTUGAL_STR },
    { IPO_REGION_EU_UK,          UI_IPO_REGION_EU_UK_STR },
    { IPO_REGION_NA_CANADA,      UI_IPO_REGION_NA_CANADA_STR },
    { IPO_REGION_NA_USA,         UI_IPO_REGION_NA_USA_STR },
    { IPO_REGION_OC_AUSTRALIA,   UI_IPO_REGION_OC_AUSTRALIA_STR },
    { IPO_REGION_SA_INDIA,       UI_IPO_REGION_SA_INDIA_STR },
    { IPO_REGION_GLOBAL,         UI_IPO_REGION_GLOBAL_STR },
    { IPO_REGION_UNKNOWN,        UI_IPO_REGION_UNKNOWN_STR },
};

namespace {

// Tree widget item which sorts by hidden sort keys (dates, flags) rather than by display text
class IpoTreeWidgetItem : public QTreeWidgetItem
{
public:
    IpoTreeWidgetItem() : QTreeWidgetItem(static_cast<QTreeWidget*>(nullptr)) {}

    bool operator<(const QTreeWidgetItem& other) const override
    {
        const int column = treeWidget() ? treeWidget()->sortColumn() : 0;
        const QVariant l = data(column, UI_ROLE_SORT_KEY);
        const QVariant r = other.data(column, UI_ROLE_SORT_KEY);

        if (l.isValid() || r.isValid()) {
            return l.toString() < r.toString();
        }

        return text(column).compare(other.text(column), Qt::CaseInsensitive) < 0;
    }
};

QString dateSortKey(const QDateTime& date)
{
    // Empty dates sort before everything else
    return date.isValid() ? date.toUTC().toString("yyyyMMddHHmm") : QString("0");
}

bool isSafeExternalUrl(const QUrl& url)
{
    if (!url.isValid() || url.isEmpty()) {
        return false;
    }

    const QString scheme = url.scheme().toLower();
    return scheme == "http" || scheme == "https";
}

// When a source provides only a date (00:00:00), anchor reminders to 09:00 local time
// instead of midnight so the 1-hour reminder fires on the morning of the IPO.
QDateTime notificationTargetTime(const QDateTime& expectedDate)
{
    if (!expectedDate.isValid()) {
        return expectedDate;
    }

    if (expectedDate.time() == QTime(0, 0)) {
        return QDateTime(expectedDate.date(), QTime(9, 0));
    }

    return expectedDate;
}

// The most relevant date of an IPO, used for default ordering
QDateTime mostRecentDate(const Ipo* ipo)
{
    QDateTime date = ipo->filed_date;

    if (ipo->expected_date > date) {
        date = ipo->expected_date;
    }
    if (ipo->priced_date > date) {
        date = ipo->priced_date;
    }
    if (ipo->withdrawn_date > date) {
        date = ipo->withdrawn_date;
    }

    return date;
}

}

MainWindow::MainWindow() : QMainWindow(), ui(new Ui::MainWindow)
{
    settings = new Settings();

    {
        const QFileInfo settingsFileInfo(settings->filePath());
        const QString dbDirPath = settingsFileInfo.absolutePath();
        db = new Db(dbDirPath, this);
        connect(db, &Db::ipoRecordsRetrievedSignal, this, &MainWindow::processIpoRecordsRetrievedSlot);
    }

    scraper = new Scraper(db, this);
    applySourceSettings();
    connect(scraper, &Scraper::sourceStatusChangedSignal, this, &MainWindow::updateSourcesStatusButton);

    ui->setupUi(this);

    setMinimumSize(800, 400);
    setWindowIcon(QIcon(":/images/" PROG_NAME ".svg"));

    if (settings->get("geometry").size() > 0) {
        restoreGeometry(
            QByteArray::fromHex(settings->get("geometry").toLatin1())
        );
    }
    windowGeometry = saveGeometry();

    prepareFilterBar();
    prepareTable();

    applyStyle();

    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        trayMenu = new TrayMenu(this);
        connect(trayMenu, &TrayMenu::toggleRequested, this, &MainWindow::toggleHidden);
        connect(trayMenu, &TrayMenu::refreshRequested, this, &MainWindow::refreshSources);
        connect(trayMenu, &TrayMenu::sourcesStatusRequested, this, &MainWindow::showSourcesStatus);
        connect(trayMenu, &TrayMenu::settingsRequested, this, &MainWindow::showSettings);
        connect(trayMenu, &TrayMenu::aboutRequested, this, &MainWindow::showAbout);
        connect(trayMenu, &TrayMenu::quitRequested, this, &MainWindow::quitApplication);

        trayIcon = new QSystemTrayIcon(this);
        trayIcon->setContextMenu(trayMenu);
        trayIcon->setIcon(QIcon(":/images/" PROG_NAME ".svg"));
        trayIcon->setToolTip(windowTitle());
        trayIcon->show();

        connect(trayIcon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
            if (reason == QSystemTrayIcon::Trigger) {
                toggleHidden();
            }
        });
        connect(trayIcon, &QSystemTrayIcon::messageClicked, this, &MainWindow::showAndRaise);
    }

    // Also persist geometry when quitting via OS/Dock/Cmd+Q
    connect(qApp, &QCoreApplication::aboutToQuit, this, &MainWindow::saveWindowGeometry);

    bindShortcuts();

    // Data sources status and version in the bottom right corner
    {
        sourcesStatusButton = new QToolButton(this);
        sourcesStatusButton->setObjectName("sourcesStatusButton");
        sourcesStatusButton->setAutoRaise(true);
        sourcesStatusButton->setCursor(Qt::PointingHandCursor);
        connect(sourcesStatusButton, &QToolButton::clicked, this, &MainWindow::showSourcesStatus);
        statusBar()->addPermanentWidget(sourcesStatusButton);
        updateSourcesStatusButton();

        QToolButton* versionButton = new QToolButton(this);
        versionButton->setObjectName("versionButton");
        versionButton->setText("v" PROG_VERSION);
        versionButton->setToolTip(tr("About IPO Stalker (F1)"));
        versionButton->setAutoRaise(true);
        versionButton->setCursor(Qt::PointingHandCursor);
        connect(versionButton, &QToolButton::clicked, this, &MainWindow::showAbout);
        statusBar()->addPermanentWidget(versionButton);
    }

    // Periodically re-evaluate which IPOs are visible and which dates are in the past
    refreshTimer = new QTimer(this);
    connect(refreshTimer, &QTimer::timeout, this, &MainWindow::redrawTable);
    refreshTimer->start(UI_REFRESH_INTERVAL * 1000);

    // Remind about flagged IPOs that are about to happen
    notificationTimer = new QTimer(this);
    connect(notificationTimer, &QTimer::timeout, this, &MainWindow::checkNotifications);
    notificationTimer->start(NOTIFICATION_CHECK_INTERVAL * 1000);

    ready = true;

    db->readRecords();
    redrawTable();
    checkNotifications();

    show();

    scraper->start();
}

MainWindow::~MainWindow()
{
    delete ui;
    delete settings;
}

void MainWindow::applyStyle()
{
    QString styleSheet;

    {
        QFile styleFile(":/stylesheets/" PROG_NAME ".qss");
        if (styleFile.open(QFile::ReadOnly)) {
            styleSheet = QString::fromUtf8(styleFile.readAll());
            styleFile.close();
        }
    }

    {
        QFileInfo settingsFileInfo(settings->filePath());
        QFile customStyleFile(settingsFileInfo.absolutePath() + QDir::separator() + PROG_NAME ".qss");
        if (customStyleFile.open(QFile::ReadOnly)) {
            styleSheet += QString::fromUtf8(customStyleFile.readAll());
            customStyleFile.close();
        }
    }

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    // Hacky fix to ensure that the scrollbar does not reach outside the scrollable area into the header row
    {
        const QSize headerSize = ui->treeWidget->header()->sizeHint();
        styleSheet += QString("QScrollBar:vertical { margin-top: %1px; }").arg(headerSize.height() + 2);
    }
#endif

    setStyleSheet(styleSheet);
}

void MainWindow::bindShortcuts()
{
    // Connect the quit shortcut (Ctrl+Q)
    QAction* quitAction = new QAction(this);
    quitAction->setShortcut(QKeySequence::Quit);
    if (quitAction->shortcut().isEmpty()) {
        quitAction->setShortcut(QKeySequence("Ctrl+Q"));
    }
    addAction(quitAction);
    connect(quitAction, &QAction::triggered, this, &MainWindow::quitApplication);

    // About dialog (F1)
    QAction* aboutAction = new QAction(this);
    aboutAction->setShortcut(QKeySequence::HelpContents);
    if (aboutAction->shortcut().isEmpty()) {
        aboutAction->setShortcut(QKeySequence(Qt::Key_F1));
    }
    addAction(aboutAction);
    connect(aboutAction, &QAction::triggered, this, &MainWindow::showAbout);

    // Refresh all data sources (F5 / Ctrl+R / Cmd+R)
    QAction* refreshAction = new QAction(this);
    {
        QList<QKeySequence> shortcuts = QKeySequence::keyBindings(QKeySequence::Refresh);
        if (!shortcuts.contains(QKeySequence(Qt::Key_F5))) {
            shortcuts.append(QKeySequence(Qt::Key_F5));
        }
        refreshAction->setShortcuts(shortcuts);
    }
    addAction(refreshAction);
    connect(refreshAction, &QAction::triggered, this, &MainWindow::refreshSources);

    // Focus filter bar (Ctrl+F / Cmd+F)
    QAction* findAction = new QAction(this);
    findAction->setShortcut(QKeySequence::Find);
    addAction(findAction);
    connect(findAction, &QAction::triggered, this, [this]() {
        if (searchInput != nullptr) {
            searchInput->setFocus();
            searchInput->selectAll();
        }
    });

    // Settings dialog (Ctrl+, / Cmd+,)
    QAction* settingsAction = new QAction(this);
    settingsAction->setShortcut(QKeySequence::Preferences);
    if (settingsAction->shortcut().isEmpty()) {
        settingsAction->setShortcut(QKeySequence("Ctrl+,"));
    }
    addAction(settingsAction);
    connect(settingsAction, &QAction::triggered, this, &MainWindow::showSettings);

    // Clear active search or hide the window (Escape)
    QAction* hideAction = new QAction(this);
    hideAction->setShortcut(QKeySequence(Qt::Key_Escape));
    addAction(hideAction);
    connect(hideAction, &QAction::triggered, this, [this]() {
        if (searchInput != nullptr && (searchInput->hasFocus() || !searchInput->text().isEmpty())) {
            searchInput->clear();
            ui->treeWidget->setFocus();
            return;
        }
        if (trayIcon != nullptr) {
            hide();
        }
    });
}

void MainWindow::checkNotifications()
{
    // Hours before the expected date at which to remind about flagged IPOs
    static const int thresholds[] = { 48, 24, 1 };

    if (!settings->getBool("Notifications/enabled", true) ||
        trayIcon == nullptr || !QSystemTrayIcon::supportsMessages()) {
        return;
    }

    const QDateTime now = QDateTime::currentDateTime();
    QStringList messages;
    QList<QPair<int, int>> pendingUpdates;

    for (const Ipo& ipo : db->ipos()) {
        if (!ipo.is_important || !ipo.expected_date.isValid() ||
            ipo.status == IPO_STATUS_PRICED || ipo.status == IPO_STATUS_WITHDRAWN) {
            continue;
        }

        const QDateTime targetTime = notificationTargetTime(ipo.expected_date);
        const qint64 secondsLeft = now.secsTo(targetTime);
        if (secondsLeft < 0) {
            continue;
        }

        // Find the smallest threshold already reached
        int reached = 0;
        for (const int threshold : thresholds) {
            if (secondsLeft <= threshold * 3600) {
                reached = threshold;
            }
        }

        // last_notification holds the last threshold notified about (0 = none yet)
        if (reached == 0 || (ipo.last_notification > 0 && ipo.last_notification <= reached)) {
            continue;
        }

        const int hoursLeft = static_cast<int>((secondsLeft + 1800) / 3600);
        QString name = ipo.company_name;
        if (!ipo.ticker.isEmpty()) {
            name += QString(" (%1)").arg(ipo.ticker);
        }
        QString message = hoursLeft > 0 ?
            tr("%1 is expected to IPO in about %n hour(s)", "", hoursLeft).arg(name) :
            tr("%1 is expected to IPO today").arg(name);
        if (!ipo.stock_exchange.isEmpty()) {
            message += " " + tr("on %1").arg(ipo.stock_exchange);
        }
        messages << message;

        pendingUpdates.append(qMakePair(ipo.id, reached));
    }

    db->setLastNotifications(pendingUpdates);

    if (!messages.isEmpty()) {
        trayIcon->showMessage(
            tr("Upcoming IPO", "", static_cast<int>(messages.size())),
            messages.join("\n"),
            QSystemTrayIcon::Information,
            NOTIFICATION_DURATION * 1000
        );
    }
}

QTreeWidgetItem* MainWindow::buildTreeWidgetItem(const Ipo* ipo) const
{
    QTreeWidgetItem* ipoItem = new IpoTreeWidgetItem();
    const QString dateFormat = QLocale().dateFormat(QLocale::ShortFormat);
    const QDate today = QDate::currentDate();
    const QColor pastDateColor("#777777");
    const bool isWithdrawn = ipo->status == IPO_STATUS_WITHDRAWN || ipo->withdrawn_date.isValid();

    ipoItem->setText(UI_TABLE_COLUMN_INDEX_ID, QString::number(ipo->id));
    ipoItem->setData(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_IPO_ID, ipo->id);
    ipoItem->setData(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_REGION, static_cast<int>(ipo->region));
    ipoItem->setData(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_STATUS, static_cast<int>(ipo->status));
    ipoItem->setData(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_IMPORTANT, ipo->is_important);
    ipoItem->setData(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_SEARCH_TEXT,
        (ipo->company_name + " " + ipo->ticker + " " + ipo->stock_exchange + " " +
         ipo->market_sector + " " + ipo->notes).toLower()
    );
    QString markers;
    if (ipo->is_important) {
        markers += UI_IPO_IMPORTANT_STR;
    }
    if (!ipo->notes.isEmpty()) {
        if (!markers.isEmpty()) {
            markers += " ";
        }
        markers += UI_IPO_NOTES_STR;
    }
    ipoItem->setText(UI_TABLE_COLUMN_INDEX_IMPORTANT, markers);
    ipoItem->setData(UI_TABLE_COLUMN_INDEX_IMPORTANT, UI_ROLE_SORT_KEY, ipo->is_important ? "1" : "0");
    ipoItem->setText(UI_TABLE_COLUMN_INDEX_NAME, ipo->company_name);
    ipoItem->setText(UI_TABLE_COLUMN_INDEX_TICKER, ipo->ticker);
    ipoItem->setText(UI_TABLE_COLUMN_INDEX_STATUS, ipoStatusToString(ipo->status));
    ipoItem->setData(UI_TABLE_COLUMN_INDEX_STATUS, UI_ROLE_SORT_KEY, QString::number(ipo->status));
    ipoItem->setText(UI_TABLE_COLUMN_INDEX_REGION, prettyPrintRegion(ipo->region));
    ipoItem->setText(UI_TABLE_COLUMN_INDEX_EXCHANGE, ipo->stock_exchange);
    ipoItem->setText(UI_TABLE_COLUMN_INDEX_SECTOR, ipo->market_sector);
    if (isSafeExternalUrl(ipo->company_website)) {
        ipoItem->setText(UI_TABLE_COLUMN_INDEX_WEBSITE, ipo->company_website.toDisplayString());
        QFont font = ipoItem->font(UI_TABLE_COLUMN_INDEX_WEBSITE);
        font.setUnderline(true);
        ipoItem->setFont(UI_TABLE_COLUMN_INDEX_WEBSITE, font);
        ipoItem->setForeground(UI_TABLE_COLUMN_INDEX_WEBSITE, QColor("#0de5e5"));
        ipoItem->setToolTip(UI_TABLE_COLUMN_INDEX_WEBSITE, tr("Double-click to open"));
    }

    // Dates
    {
        const struct { int column; QDateTime date; } dateCells[] = {
            { UI_TABLE_COLUMN_INDEX_FILING_DATE,              ipo->filed_date },
            { UI_TABLE_COLUMN_INDEX_EXPECTED_DATE,            ipo->expected_date },
            { UI_TABLE_COLUMN_INDEX_LISTED_OR_WITHDRAWN_DATE, isWithdrawn ? ipo->withdrawn_date : ipo->priced_date },
        };

        for (const auto& cell : dateCells) {
            ipoItem->setData(cell.column, UI_ROLE_SORT_KEY, dateSortKey(cell.date));

            if (!cell.date.isValid()) {
                continue;
            }

            ipoItem->setText(cell.column, QLocale().toString(cell.date.date(), dateFormat));
            if (cell.date.date() < today) {
                ipoItem->setForeground(cell.column, pastDateColor);
            }
        }

        if (isWithdrawn) {
            QFont font = ipoItem->font(UI_TABLE_COLUMN_INDEX_LISTED_OR_WITHDRAWN_DATE);
            font.setStrikeOut(true);
            ipoItem->setFont(UI_TABLE_COLUMN_INDEX_LISTED_OR_WITHDRAWN_DATE, font);
        }
    }

    ipoItem->setTextAlignment(UI_TABLE_COLUMN_INDEX_IMPORTANT, Qt::AlignCenter);
    QString nameTooltip = tr("Sources: %1").arg(ipo->sources.join(", "));
    if (!ipo->notes.isEmpty()) {
        nameTooltip += "\n" + tr("Notes: %1").arg(ipo->notes);
    }
    ipoItem->setToolTip(UI_TABLE_COLUMN_INDEX_NAME, nameTooltip);

    return ipoItem;
}

int MainWindow::visibleHistoryDays() const
{
    const int days = settings->getInt("UI/visibleHistoryDays", UI_VISIBLE_HISTORY_DAYS);
    return qBound(7, days, 365);
}

bool MainWindow::checkIfThisIpoShouldBeDisplayed(const Ipo* ipo) const
{
    const QDateTime startDate = QDateTime::currentDateTime().addDays(-visibleHistoryDays());

    // Always keep flagged IPOs that haven't happened yet
    if (ipo->is_important && ipo->status != IPO_STATUS_PRICED && ipo->status != IPO_STATUS_WITHDRAWN) {
        return true;
    }

    return (ipo->filed_date.isValid() && ipo->filed_date > startDate) ||
        (ipo->expected_date.isValid() && ipo->expected_date > startDate) ||
        (ipo->priced_date.isValid() && ipo->priced_date > startDate) ||
        (ipo->withdrawn_date.isValid() && ipo->withdrawn_date > startDate);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (trayIcon != nullptr && isVisible()) {
        // Minimize to tray
        event->ignore();

        QTimer::singleShot(0, this, &QWidget::hide);
    } else {
        // No tray to hide into, closing the window means quitting
        event->ignore();

        quitApplication();
    }
}

const Ipo* MainWindow::findIpo(int ipoId) const
{
    for (const Ipo& ipo : db->ipos()) {
        if (ipo.id == ipoId) {
            return &ipo;
        }
    }

    return nullptr;
}

QString MainWindow::ipoStatusToString(const IpoStatus status) {
    switch (status) {
        case IPO_STATUS_FILED:
            return UI_IPO_STATUS_FILED_STR;

        case IPO_STATUS_EXPECTED:
            return UI_IPO_STATUS_EXPECTED_STR;

        case IPO_STATUS_PRICED:
            return UI_IPO_STATUS_PRICED_STR;

        case IPO_STATUS_WITHDRAWN:
            return UI_IPO_STATUS_WITHDRAWN_STR;

        default:
        case IPO_STATUS_UNKNOWN:
            return UI_IPO_STATUS_UNKNOWN_STR;
    }
}

void MainWindow::moveEvent(QMoveEvent* event)
{
    if (ready && isVisible()) {
        windowGeometry = saveGeometry();
    }

    QMainWindow::moveEvent(event);
}

void MainWindow::prepareTable()
{
    {
        QTreeWidgetItem* header = ui->treeWidget->headerItem();
        header->setText(UI_TABLE_COLUMN_INDEX_IMPORTANT,                "");
        header->setText(UI_TABLE_COLUMN_INDEX_NAME,                     tr("Company Name"));
        header->setText(UI_TABLE_COLUMN_INDEX_STATUS,                   tr("Status"));
        header->setText(UI_TABLE_COLUMN_INDEX_FILING_DATE,              tr("Filed"));
        header->setText(UI_TABLE_COLUMN_INDEX_EXPECTED_DATE,            tr("Expected"));
        header->setText(UI_TABLE_COLUMN_INDEX_LISTED_OR_WITHDRAWN_DATE, tr("Listed"));
        header->setText(UI_TABLE_COLUMN_INDEX_REGION,                   tr("Region"));
        header->setText(UI_TABLE_COLUMN_INDEX_EXCHANGE,                 tr("Exchange"));
        header->setText(UI_TABLE_COLUMN_INDEX_SECTOR,                   tr("Market Sector"));
        header->setText(UI_TABLE_COLUMN_INDEX_TICKER,                   tr("Ticker"));
        header->setText(UI_TABLE_COLUMN_INDEX_WEBSITE,                  tr("Company Website"));
    }

    ui->treeWidget->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    ui->treeWidget->header()->setSortIndicatorShown(true);
    ui->treeWidget->hideColumn(UI_TABLE_COLUMN_INDEX_ID);
    ui->treeWidget->setAlternatingRowColors(true);
    ui->treeWidget->setIndentation(0);
    ui->treeWidget->setRootIsDecorated(false);
    ui->treeWidget->setUniformRowHeights(true);
    ui->treeWidget->setWordWrap(false);
    ui->treeWidget->setSortingEnabled(true);
    ui->treeWidget->setContextMenuPolicy(Qt::CustomContextMenu);

    // Restore sorting order, newest first by default
    {
        bool ok = false;
        int sortColumn = settings->get("sortColumn").toInt(&ok);
        if (!ok || sortColumn <= UI_TABLE_COLUMN_INDEX_ID || sortColumn > UI_TABLE_COLUMN_INDEX_WEBSITE) {
            sortColumn = -1;
        }
        const Qt::SortOrder sortOrder = settings->get("sortOrder") == "asc" ? Qt::AscendingOrder : Qt::DescendingOrder;
        // -1 means "by most relevant date", stored in the hidden ID column's sort key
        ui->treeWidget->sortByColumn(sortColumn < 0 ? UI_TABLE_COLUMN_INDEX_ID : sortColumn, sortOrder);
    }

    connect(ui->treeWidget->header(), &QHeaderView::sortIndicatorChanged, this, [this](int column, Qt::SortOrder order) {
        settings->set("sortColumn", QString::number(column));
        settings->set("sortOrder", order == Qt::AscendingOrder ? "asc" : "desc");
    });

    connect(ui->treeWidget, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item, int column) {
        const int id = item->data(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_IPO_ID).toInt();
        const Ipo* ipo = findIpo(id);

        if (ipo == nullptr) {
            return;
        }

        if (column == UI_TABLE_COLUMN_INDEX_WEBSITE && isSafeExternalUrl(ipo->company_website)) {
            QDesktopServices::openUrl(ipo->company_website);
            return;
        }

        db->toggleImportant(id);

        // Re-fetch after mutation; redraw if visibility changed (e.g. unflagged old IPO)
        const Ipo* updated = findIpo(id);
        if (updated == nullptr || !checkIfThisIpoShouldBeDisplayed(updated)) {
            redrawTable();
        } else {
            QString markers;
            if (updated->is_important) {
                markers += UI_IPO_IMPORTANT_STR;
            }
            if (!updated->notes.isEmpty()) {
                if (!markers.isEmpty()) {
                    markers += " ";
                }
                markers += UI_IPO_NOTES_STR;
            }
            item->setText(UI_TABLE_COLUMN_INDEX_IMPORTANT, markers);
            item->setData(UI_TABLE_COLUMN_INDEX_IMPORTANT, UI_ROLE_SORT_KEY, updated->is_important ? "1" : "0");
            item->setData(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_IMPORTANT, updated->is_important);
            applyFilters();
            if (updated->is_important) {
                checkNotifications();
            }
        }
    });

    connect(ui->treeWidget, &QWidget::customContextMenuRequested, this, &MainWindow::showContextMenu);
}

const char* MainWindow::prettyPrintRegion(const IpoRegion ipoRegion)
{
    for (const IntKeyStrValPair &ipoRegionKeyUiIpoRegionValPair : ipoRegionKeyUiIpoRegionValTable) {
        if (ipoRegionKeyUiIpoRegionValPair.key == ipoRegion) {
            return ipoRegionKeyUiIpoRegionValPair.str;
        }
    }

    return UI_IPO_REGION_UNKNOWN_STR;
}

void MainWindow::processIpoRecordsRetrievedSlot(const QList<Ipo>& ipos)
{
    (void)ipos;

    lastUpdate = QDateTime::currentDateTime();

    // The database keeps the authoritative in-memory copy of all records
    if (ready) {
        redrawTable();
        checkNotifications();
    }
}

void MainWindow::saveWindowGeometry()
{
    if (isVisible()) {
        windowGeometry = saveGeometry();
    }
    if (!windowGeometry.isEmpty()) {
        settings->set("geometry", QString::fromLatin1(windowGeometry.toHex()));
    }
}

void MainWindow::quitApplication()
{
    saveWindowGeometry();

    QApplication::quit();
}

void MainWindow::redrawTable()
{
    // Preserve selection and scroll position across redraws
    int selectedId = -1;
    if (QTreeWidgetItem* current = ui->treeWidget->currentItem()) {
        selectedId = current->data(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_IPO_ID).toInt();
    }
    const int scrollPosition = ui->treeWidget->verticalScrollBar()->value();

    QList<QTreeWidgetItem*> items;

    for (const Ipo& ipo : db->ipos()) {
        if (checkIfThisIpoShouldBeDisplayed(&ipo)) {
            QTreeWidgetItem* item = buildTreeWidgetItem(&ipo);
            // Default ordering (hidden column) is by most relevant date
            item->setData(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_SORT_KEY, dateSortKey(mostRecentDate(&ipo)));
            items.append(item);
        }
    }

    ui->treeWidget->setUpdatesEnabled(false);
    ui->treeWidget->clear();
    ui->treeWidget->insertTopLevelItems(0, items);

    if (selectedId > -1) {
        for (QTreeWidgetItem* item : items) {
            if (item->data(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_IPO_ID).toInt() == selectedId) {
                ui->treeWidget->setCurrentItem(item);
                break;
            }
        }
    }
    ui->treeWidget->verticalScrollBar()->setValue(scrollPosition);
    applyFilters();
    ui->treeWidget->setUpdatesEnabled(true);
}

void MainWindow::resizeEvent(QResizeEvent* event)
{
    if (ready && isVisible()) {
        windowGeometry = saveGeometry();
    }

    QMainWindow::resizeEvent(event);
}

void MainWindow::showAbout()
{
    if (!isVisible()) {
        toggleHidden();
    }

    QMessageBox::about(this, tr("About IPO Stalker"), QString(
        "<h3>IPO Stalker %1</h3>"
        "<p>%2</p>"
        "<p>%3</p>"
        "<p><a href=\"https://github.com/Nerd-Trader/IPO-Stalker\">github.com/Nerd-Trader/IPO-Stalker</a></p>"
        "<p><small>%4</small></p>"
    ).arg(
        PROG_VERSION,
        tr("Reminder system for upcoming IPOs."),
        tr("Built with Qt %1, running on Qt %2.").arg(QT_VERSION_STR, qVersion()),
        tr("Licensed under the GNU General Public License v3.0.")
    ));
}

void MainWindow::showContextMenu(const QPoint& pos)
{
    QTreeWidgetItem* item = ui->treeWidget->itemAt(pos);

    if (item == nullptr) {
        return;
    }

    const int id = item->data(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_IPO_ID).toInt();
    const Ipo* ipo = findIpo(id);

    if (ipo == nullptr) {
        return;
    }

    QMenu menu(this);

    menu.addAction(ipo->is_important ? tr("Unflag") : tr("Flag (notify before IPO)"), this, [this, id]() {
        db->toggleImportant(id);
        redrawTable();
        checkNotifications();
    });

    if (isSafeExternalUrl(ipo->company_website)) {
        const QUrl website = ipo->company_website;
        menu.addAction(tr("Open company website"), this, [website]() {
            QDesktopServices::openUrl(website);
        });
    }

    menu.addSeparator();

    if (!ipo->ticker.isEmpty()) {
        const QString ticker = ipo->ticker;
        menu.addAction(tr("Copy ticker"), this, [ticker]() {
            QApplication::clipboard()->setText(ticker);
        });
    }
    {
        const QString name = ipo->company_name;
        menu.addAction(tr("Copy company name"), this, [name]() {
            QApplication::clipboard()->setText(name);
        });
    }

    menu.addSeparator();

    menu.addAction(tr("Edit notes…"), this, [this, id]() {
        editIpoNotes(id);
    });

    menu.addAction(tr("Show history…"), this, [this, id]() {
        if (const Ipo* ipo = findIpo(id)) {
            showIpoHistory(ipo);
        }
    });

    menu.exec(ui->treeWidget->viewport()->mapToGlobal(pos));
}

void MainWindow::editIpoNotes(int ipoId)
{
    const Ipo* ipo = findIpo(ipoId);
    if (ipo == nullptr) {
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(tr("Notes — %1").arg(ipo->company_name));
    dialog.resize(480, 240);

    QVBoxLayout* layout = new QVBoxLayout(&dialog);

    QPlainTextEdit* editor = new QPlainTextEdit(&dialog);
    editor->setPlaceholderText(tr("Add personal notes about this IPO…"));
    editor->setPlainText(ipo->notes);
    layout->addWidget(editor);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    if (dialog.exec() == QDialog::Accepted) {
        db->setNotes(ipoId, editor->toPlainText().trimmed());
        redrawTable();
    }
}

void MainWindow::showIpoHistory(const Ipo* ipo)
{
    QDialog* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(ipo->company_name);
    dialog->resize(700, 300);

    QVBoxLayout* layout = new QVBoxLayout(dialog);

    QPlainTextEdit* text = new QPlainTextEdit(dialog);
    text->setReadOnly(true);
    text->setLineWrapMode(QPlainTextEdit::NoWrap);
    QString content = tr("Sources: %1").arg(ipo->sources.join(", "));
    if (!ipo->notes.isEmpty()) {
        content += "\n\n" + tr("Notes:") + "\n" + ipo->notes;
    }
    content += "\n\n" + ipo->log;
    text->setPlainText(content);
    layout->addWidget(text);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    layout->addWidget(buttons);

    dialog->show();
}

void MainWindow::prepareFilterBar()
{
    QWidget* filterBar = new QWidget(this);
    filterBar->setObjectName("filterBar");

    QHBoxLayout* layout = new QHBoxLayout(filterBar);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(6);

    searchInput = new QLineEdit(filterBar);
    searchInput->setPlaceholderText(tr("Filter by company, ticker, exchange, sector, notes… (Ctrl+F)"));
    searchInput->setClearButtonEnabled(true);
    layout->addWidget(searchInput, 1);

    regionFilter = new QComboBox(filterBar);
    regionFilter->addItem(tr("All Regions"), -1);
    for (const IntKeyStrValPair& pair : ipoRegionKeyUiIpoRegionValTable) {
        if (pair.key != IPO_REGION_UNKNOWN && pair.key != IPO_REGION_GLOBAL) {
            regionFilter->addItem(QString::fromUtf8(pair.str), pair.key);
        }
    }
    layout->addWidget(regionFilter);

    statusFilter = new QComboBox(filterBar);
    statusFilter->addItem(tr("All Statuses"), -1);
    statusFilter->addItem(tr("Filed"), static_cast<int>(IPO_STATUS_FILED));
    statusFilter->addItem(tr("Expected"), static_cast<int>(IPO_STATUS_EXPECTED));
    statusFilter->addItem(tr("Listed"), static_cast<int>(IPO_STATUS_PRICED));
    statusFilter->addItem(tr("Withdrawn"), static_cast<int>(IPO_STATUS_WITHDRAWN));
    layout->addWidget(statusFilter);

    flaggedOnlyFilter = new QCheckBox(tr("Flagged only"), filterBar);
    layout->addWidget(flaggedOnlyFilter);

    QToolButton* refreshButton = new QToolButton(filterBar);
    refreshButton->setText(tr("Refresh"));
    refreshButton->setToolTip(tr("Refresh all data sources (F5)"));
    refreshButton->setAutoRaise(true);
    refreshButton->setCursor(Qt::PointingHandCursor);
    connect(refreshButton, &QToolButton::clicked, this, &MainWindow::refreshSources);
    layout->addWidget(refreshButton);

    QToolButton* settingsButton = new QToolButton(filterBar);
    settingsButton->setText(tr("Settings"));
    settingsButton->setToolTip(tr("Configure API keys, data sources, and display (Ctrl+,)"));
    settingsButton->setAutoRaise(true);
    settingsButton->setCursor(Qt::PointingHandCursor);
    connect(settingsButton, &QToolButton::clicked, this, &MainWindow::showSettings);
    layout->addWidget(settingsButton);

    connect(searchInput, &QLineEdit::textChanged, this, &MainWindow::applyFilters);
    connect(regionFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::applyFilters);
    connect(statusFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::applyFilters);
    connect(flaggedOnlyFilter, &QCheckBox::toggled, this, &MainWindow::applyFilters);

    ui->verticalLayout->insertWidget(0, filterBar);
}

void MainWindow::applyFilters()
{
    const QString query = searchInput != nullptr ? searchInput->text().trimmed().toLower() : QString();
    const int selectedRegion = regionFilter != nullptr ? regionFilter->currentData().toInt() : -1;
    const int selectedStatus = statusFilter != nullptr ? statusFilter->currentData().toInt() : -1;
    const bool flaggedOnly = flaggedOnlyFilter != nullptr && flaggedOnlyFilter->isChecked();

    const int total = ui->treeWidget->topLevelItemCount();
    for (int i = 0; i < total; i++) {
        QTreeWidgetItem* item = ui->treeWidget->topLevelItem(i);
        bool visible = true;

        if (flaggedOnly && !item->data(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_IMPORTANT).toBool()) {
            visible = false;
        }
        if (visible && selectedRegion >= 0 &&
            item->data(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_REGION).toInt() != selectedRegion) {
            visible = false;
        }
        if (visible && selectedStatus >= 0 &&
            item->data(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_STATUS).toInt() != selectedStatus) {
            visible = false;
        }
        if (visible && !query.isEmpty() &&
            !item->data(UI_TABLE_COLUMN_INDEX_ID, UI_ROLE_SEARCH_TEXT).toString().contains(query)) {
            visible = false;
        }

        item->setHidden(!visible);
    }

    updateStatusBar();
}

void MainWindow::applySourceSettings()
{
    for (DataSource* dataSource : scraper->dataSources) {
        const QString key = QString("Sources/%1").arg(*dataSource->getName());
        dataSource->setEnabled(settings->getBool(key, true));
    }
}

void MainWindow::showSettings()
{
    showAndRaise();

    QDialog dialog(this);
    dialog.setWindowTitle(tr("Settings"));
    dialog.setMinimumWidth(460);

    QVBoxLayout* mainLayout = new QVBoxLayout(&dialog);

    // API keys
    QGroupBox* apiGroup = new QGroupBox(tr("API Keys"), &dialog);
    QFormLayout* apiForm = new QFormLayout(apiGroup);
    QHBoxLayout* finnhubRow = new QHBoxLayout();
    QLineEdit* finnhubKeyEdit = new QLineEdit(apiGroup);
    finnhubKeyEdit->setEchoMode(QLineEdit::Password);
    finnhubKeyEdit->setPlaceholderText(tr("Optional free API key from finnhub.io"));
    const QString oldFinnhubKey = settings->get("Secrets/finnhubApiKey").trimmed();
    finnhubKeyEdit->setText(oldFinnhubKey);
    QCheckBox* showKeyCheck = new QCheckBox(tr("Show"), apiGroup);
    connect(showKeyCheck, &QCheckBox::toggled, finnhubKeyEdit, [finnhubKeyEdit](bool checked) {
        finnhubKeyEdit->setEchoMode(checked ? QLineEdit::Normal : QLineEdit::Password);
    });
    finnhubRow->addWidget(finnhubKeyEdit, 1);
    finnhubRow->addWidget(showKeyCheck);
    apiForm->addRow(tr("Finnhub API Key:"), finnhubRow);
    mainLayout->addWidget(apiGroup);

    // Data sources
    QGroupBox* sourcesGroup = new QGroupBox(tr("Enabled Data Sources"), &dialog);
    QVBoxLayout* sourcesLayout = new QVBoxLayout(sourcesGroup);
    QList<QPair<QString, QCheckBox*>> sourceChecks;
    for (DataSource* dataSource : scraper->dataSources) {
        const QString name = *dataSource->getName();
        QCheckBox* cb = new QCheckBox(name, sourcesGroup);
        cb->setChecked(dataSource->isEnabled());
        sourcesLayout->addWidget(cb);
        sourceChecks.append(qMakePair(name, cb));
    }
    mainLayout->addWidget(sourcesGroup);

    // Display & notifications
    QGroupBox* generalGroup = new QGroupBox(tr("Display & Notifications"), &dialog);
    QFormLayout* generalForm = new QFormLayout(generalGroup);
    QSpinBox* historySpin = new QSpinBox(generalGroup);
    historySpin->setRange(7, 365);
    historySpin->setSuffix(" " + tr("days"));
    historySpin->setValue(visibleHistoryDays());
    generalForm->addRow(tr("Show history:"), historySpin);

    QCheckBox* notifyCheck = new QCheckBox(tr("Enable desktop notifications for flagged IPOs"), generalGroup);
    notifyCheck->setChecked(settings->getBool("Notifications/enabled", true));
    generalForm->addRow(QString(), notifyCheck);
    mainLayout->addWidget(generalGroup);

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    mainLayout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const QString newFinnhubKey = finnhubKeyEdit->text().trimmed();
    settings->set("Secrets/finnhubApiKey", newFinnhubKey);
    settings->set("UI/visibleHistoryDays", QString::number(historySpin->value()));
    settings->set("Notifications/enabled", notifyCheck->isChecked() ? "true" : "false");

    for (const QPair<QString, QCheckBox*>& entry : sourceChecks) {
        const QString& name = entry.first;
        const bool enabled = entry.second->isChecked();
        settings->set(QString("Sources/%1").arg(name), enabled ? "true" : "false");

        for (DataSource* ds : scraper->dataSources) {
            if (*ds->getName() == name) {
                const bool wasEnabled = ds->isEnabled();
                ds->setEnabled(enabled);
                const bool finnhubKeyAdded = (name == "finnhub.io" && !newFinnhubKey.isEmpty() && newFinnhubKey != oldFinnhubKey);
                if (enabled && (!wasEnabled || finnhubKeyAdded)) {
                    ds->refreshNow();
                }
                break;
            }
        }
    }

    redrawTable();
    updateSourcesStatusButton();
    checkNotifications();
}

void MainWindow::refreshSources()
{
    scraper->refreshAll();
}

void MainWindow::showSourcesStatus()
{
    showAndRaise();

    QDialog* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Data Sources"));
    dialog->resize(720, 320);

    QVBoxLayout* layout = new QVBoxLayout(dialog);

    QTableWidget* table = new QTableWidget(dialog);
    table->setColumnCount(5);
    table->setHorizontalHeaderLabels({
        tr("Source"),
        tr("Status"),
        tr("Last Updated"),
        tr("Records"),
        tr("Details"),
    });
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(table);

    auto populateTable = [this, table]() {
        const QList<DataSource::HealthStatus> statuses = scraper->sourcesStatus();
        table->setRowCount(static_cast<int>(statuses.size()));

        for (int row = 0; row < statuses.size(); row++) {
            const DataSource::HealthStatus& st = statuses[row];
            QString stateStr;
            if (!st.enabled) {
                stateStr = tr("Disabled");
            } else if (st.inProgress) {
                stateStr = tr("Updating…");
            } else if (!st.lastError.isEmpty()) {
                stateStr = tr("Issue");
            } else if (st.lastSuccess.isValid()) {
                stateStr = tr("OK");
            } else {
                stateStr = tr("Pending");
            }

            const QString updatedStr = st.lastSuccess.isValid()
                ? QLocale().toString(st.lastSuccess, QLocale::ShortFormat)
                : tr("Never");

            const QString countStr = st.lastSuccess.isValid()
                ? QString::number(st.lastRecordCount)
                : QString("—");

            table->setItem(row, 0, new QTableWidgetItem(st.name));
            table->setItem(row, 1, new QTableWidgetItem(stateStr));
            table->setItem(row, 2, new QTableWidgetItem(updatedStr));
            table->setItem(row, 3, new QTableWidgetItem(countStr));
            table->setItem(row, 4, new QTableWidgetItem(st.lastError));
        }
    };

    populateTable();
    connect(scraper, &Scraper::sourceStatusChangedSignal, dialog, populateTable);

    QHBoxLayout* buttonRow = new QHBoxLayout();
    QPushButton* refreshButton = new QPushButton(tr("Refresh Now"), dialog);
    connect(refreshButton, &QPushButton::clicked, this, &MainWindow::refreshSources);
    buttonRow->addWidget(refreshButton);
    buttonRow->addStretch();

    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    buttonRow->addWidget(buttons);
    layout->addLayout(buttonRow);

    dialog->show();
}

void MainWindow::updateSourcesStatusButton()
{
    if (sourcesStatusButton == nullptr) {
        return;
    }

    const QList<DataSource::HealthStatus> statuses = scraper->sourcesStatus();
    int enabledCount = 0;
    int okCount = 0;
    int issueCount = 0;
    int updatingCount = 0;
    QStringList tooltipLines;

    for (const DataSource::HealthStatus& st : statuses) {
        if (!st.enabled) {
            tooltipLines << tr("%1: disabled").arg(st.name);
            continue;
        }
        enabledCount++;
        if (st.inProgress) {
            updatingCount++;
            tooltipLines << tr("%1: updating…").arg(st.name);
        } else if (!st.lastError.isEmpty()) {
            issueCount++;
            tooltipLines << tr("%1: %2").arg(st.name, st.lastError);
        } else if (st.lastSuccess.isValid()) {
            okCount++;
            tooltipLines << tr("%1: OK (%2)").arg(st.name).arg(st.lastRecordCount);
        } else {
            tooltipLines << tr("%1: pending").arg(st.name);
        }
    }

    if (updatingCount > 0) {
        sourcesStatusButton->setText(tr("Updating sources…"));
    } else if (issueCount > 0) {
        sourcesStatusButton->setText(
            issueCount == 1
                ? tr("Sources: %1/%2 OK (1 issue)").arg(okCount).arg(enabledCount)
                : tr("Sources: %1/%2 OK (%3 issues)").arg(okCount).arg(enabledCount).arg(issueCount)
        );
    } else {
        sourcesStatusButton->setText(tr("Sources: %1/%2 OK").arg(okCount).arg(enabledCount));
    }
    sourcesStatusButton->setToolTip(tooltipLines.join("\n"));
}

void MainWindow::showAndRaise()
{
    if (isVisible()) {
        if (isMinimized()) {
            setWindowState(
                (windowState() & ~Qt::WindowMinimized) | Qt::WindowActive
            );
        }

        raise();
        activateWindow();
    } else {
        QTimer::singleShot(0, this, [this]() {
            ensurePolished();
            setWindowState(windowState() & ~Qt::WindowMinimized);
            show();
            raise();
            activateWindow();
        });
    }
}

void MainWindow::toggleHidden()
{
    if (isVisible() && isActiveWindow()) {
        QTimer::singleShot(0, this, [this]() {
            hide();
        });
    } else {
        showAndRaise();
    }
}

void MainWindow::updateStatusBar()
{
    const int total = ui->treeWidget->topLevelItemCount();
    int visible = 0;
    for (int i = 0; i < total; i++) {
        if (!ui->treeWidget->topLevelItem(i)->isHidden()) {
            visible++;
        }
    }

    QString message;
    if (visible != total) {
        message = tr("%1 of %2 IPOs shown").arg(visible).arg(total);
    } else {
        message = (total == 1) ? tr("1 IPO shown") : tr("%1 IPOs shown").arg(total);
    }

    if (lastUpdate.isValid()) {
        message += " · " + tr("last update at %1").arg(QLocale().toString(lastUpdate.time(), QLocale::ShortFormat));
    }

    statusBar()->showMessage(message);
}
