#pragma once

#include <QDateTime>
#include <QMainWindow>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QTreeWidget>

#include "db.hpp"
#include "scraper.hpp"
#include "settings.hpp"
#include "traymenu.hpp"

class QCheckBox;
class QComboBox;
class QLineEdit;
class QToolButton;

namespace Ui {
    class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow();
    ~MainWindow();

    static QString ipoStatusToString(const IpoStatus status);
    static const char* prettyPrintRegion(const IpoRegion ipoRegion);

public slots:
    void refreshSources();
    void showAbout();
    void showAndRaise();
    void showSettings();
    void showSourcesStatus();
    void toggleHidden();
    void quitApplication();

protected:
    void closeEvent(QCloseEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

    bool ready = false;

private:
    void applyFilters();
    void applySourceSettings();
    void applyStyle();
    void bindShortcuts();
    void checkNotifications();
    void editIpoNotes(int ipoId);
    QTreeWidgetItem* buildTreeWidgetItem(const Ipo* ipo) const;
    bool checkIfThisIpoShouldBeDisplayed(const Ipo* ipo) const;
    const Ipo* findIpo(int ipoId) const;
    void prepareFilterBar();
    void prepareTable();
    void redrawTable();
    void saveWindowGeometry();
    void showContextMenu(const QPoint& pos);
    void showIpoHistory(const Ipo* ipo);
    void updateSourcesStatusButton();
    void updateStatusBar();
    int visibleHistoryDays() const;

    Db* db;
    Scraper* scraper;
    Settings* settings;
    QSystemTrayIcon* trayIcon = nullptr;
    TrayMenu* trayMenu = nullptr;
    QLineEdit* searchInput = nullptr;
    QComboBox* regionFilter = nullptr;
    QComboBox* statusFilter = nullptr;
    QCheckBox* flaggedOnlyFilter = nullptr;
    QToolButton* sourcesStatusButton = nullptr;
    Ui::MainWindow* ui;
    QTimer* notificationTimer;
    QTimer* refreshTimer;
    QDateTime lastUpdate;
    QByteArray windowGeometry;

private slots:
    void processIpoRecordsRetrievedSlot(const QList<Ipo>& ipos);
};
