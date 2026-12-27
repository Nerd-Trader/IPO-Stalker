#include <QAction>

#include "traymenu.hpp"

TrayMenu::TrayMenu(QWidget *parent) :
    QMenu(parent)
{
    toggleAction = new QAction(tr("Toggle"), this);
    refreshAction = new QAction(tr("Refresh now"), this);
    sourcesAction = new QAction(tr("Data sources…"), this);
    settingsAction = new QAction(tr("Settings…"), this);
    aboutAction = new QAction(tr("About IPO Stalker %1").arg(PROG_VERSION), this);
    quitAction = new QAction(tr("Quit"), this);

    connect(toggleAction, &QAction::triggered, this, &TrayMenu::toggleRequested);
    connect(refreshAction, &QAction::triggered, this, &TrayMenu::refreshRequested);
    connect(sourcesAction, &QAction::triggered, this, &TrayMenu::sourcesStatusRequested);
    connect(settingsAction, &QAction::triggered, this, &TrayMenu::settingsRequested);
    connect(aboutAction, &QAction::triggered, this, &TrayMenu::aboutRequested);
    connect(quitAction, &QAction::triggered, this, &TrayMenu::quitRequested);

    addAction(toggleAction);
    addAction(refreshAction);
    addAction(sourcesAction);
    addAction(settingsAction);
    addSeparator();
    addAction(aboutAction);
    addAction(quitAction);
}

TrayMenu::~TrayMenu()
{
}
