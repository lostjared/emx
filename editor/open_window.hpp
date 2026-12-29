#pragma once
#include <QDialog>

class MainWindow;
class QFormLayout;
class QComboBox;

QComboBox *fileChoice(QFormLayout *form, QString title, QStringList choices, QString filter);

class OpenWindow : public QDialog {
public:
    explicit OpenWindow(MainWindow *window);
};
