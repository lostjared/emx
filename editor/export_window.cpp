#include "export_window.hpp"
#include "main_window.hpp"
#include <QFileDialog>
#include <QDialogButtonBox>
#include <QVBoxLayout>

ExportWindow::ExportWindow(QWidget *parent) : QDialog(parent) {
    setWindowTitle(tr("Export a copy"));
    auto layout = new QVBoxLayout(this);
    export_type = new QComboBox;
    export_type->addItems({tr("Text level (.txt)"), tr("Binary level (.lvl)")});
    layout->addWidget(export_type);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &ExportWindow::exportFile);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void ExportWindow::setMainWindow(MainWindow *window) { main_window = window; }

void ExportWindow::exportFile() {
    bool text = export_type->currentIndex() == 0;
    QString path = QFileDialog::getSaveFileName(this, tr("Export a copy"), {},
        text ? tr("Text (*.txt)") : tr("Binary (*.lvl)"));
    if (!path.isEmpty() && main_window->writeMap(path, text)) accept();
}
