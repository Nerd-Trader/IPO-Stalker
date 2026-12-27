#pragma once

#include <QMenu>

class QAction;

class TrayMenu : public QMenu
{
    Q_OBJECT

public:
    explicit TrayMenu(QWidget *parent = nullptr);
    ~TrayMenu();

signals:
    void toggleRequested();
    void aboutRequested();
    void quitRequested();

private:
    QAction *toggleAction;
    QAction *aboutAction;
    QAction *quitAction;
};
