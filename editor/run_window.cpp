#include "run_window.hpp"
#include <QApplication>
#include <QDialogButtonBox>
#include <QFormLayout>

RunWindow::RunWindow(QWidget *parent) : QDialog(parent) {
    setWindowTitle(tr("Run settings"));
    setMinimumWidth(530);
    auto form = new QFormLayout(this);
    exec_path = new QLineEdit(QApplication::applicationDirPath());
    form->addRow(tr("Viewer folder"), exec_path);
    exec_res = new QComboBox;
    exec_res->addItems({"640x360", "1280x720", "1920x1080", "3840x2160"});
    exec_res->setCurrentIndex(1);
    form->addRow(tr("Resolution"), exec_res);
    exec_bg = new QLineEdit;
    form->addRow(tr("Background"), exec_bg);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
}
