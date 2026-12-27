#include <QAction>

#include "traymenu.hpp"

TrayMenu::TrayMenu(QWidget *parent) :
    QMenu(parent)
{
    toggleAction = new QAction(tr("Toggle"), this);
    aboutAction = new QAction(tr("About IPO Stalker %1").arg(PROG_VERSION), this);
    quitAction = new QAction(tr("Quit"), this);

    connect(toggleAction, &QAction::triggered, this, &TrayMenu::toggleRequested);
    connect(aboutAction, &QAction::triggered, this, &TrayMenu::aboutRequested);
    connect(quitAction, &QAction::triggered, this, &TrayMenu::quitRequested);

    addAction(toggleAction);
    addSeparator();
    addAction(aboutAction);
    addAction(quitAction);
}

TrayMenu::~TrayMenu()
{
}
