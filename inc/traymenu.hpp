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
    void refreshRequested();
    void sourcesStatusRequested();
    void settingsRequested();
    void aboutRequested();
    void quitRequested();

private:
    QAction *toggleAction;
    QAction *refreshAction;
    QAction *sourcesAction;
    QAction *settingsAction;
    QAction *aboutAction;
    QAction *quitAction;
};
