#pragma once
#include <QDialog>
#include <QComboBox>

class MainWindow;

class NewWindow : public QDialog {
public:
    explicit NewWindow(MainWindow *window);
    QComboBox *gfx_box;
};
