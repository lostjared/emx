#include "export_window.hpp"
#include "main_window.hpp"
#include <QFileDialog>
#include <QDialogButtonBox>
#include <QVBoxLayout>
#include <QLabel>
#include <QMessageBox>

ExportWindow::ExportWindow(QWidget *parent) : QDialog(parent) {
    setWindowTitle(tr("Export a copy"));
    auto layout = new QVBoxLayout(this);
    export_type = new QComboBox;
    export_type->addItems({tr("Browser level package (.emxp)"), tr("Text level (.txt)"), tr("Binary level (.lvl)")});
    layout->addWidget(export_type);
    setMinimumWidth(390);
    auto hint = new QLabel(tr("Includes current edits, graphics, background and player resources. "
                              "Open the compressed file in the EMX browser player."));
    hint->setWordWrap(true);
    layout->addWidget(hint);
    connect(export_type, qOverload<int>(&QComboBox::currentIndexChanged), hint,
            [hint](int index) { hint->setVisible(index == 0); });
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &ExportWindow::exportFile);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void ExportWindow::setMainWindow(MainWindow *window) { main_window = window; }

void ExportWindow::exportFile() {
    if (export_type->currentIndex() == 0) {
        QFileDialog dialog(this, tr("Export browser level package"), {}, tr("EMX level package (*.emxp)"));
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setDefaultSuffix("emxp");
        if (!dialog.exec()) return;
        QString error;
        if (main_window->writePackage(dialog.selectedFiles().first(), error)) accept();
        else QMessageBox::warning(this, tr("Export failed"), error);
        return;
    }
    bool text = export_type->currentIndex() == 1;
    QString path = QFileDialog::getSaveFileName(this, tr("Export a copy"), {},
        text ? tr("Text (*.txt)") : tr("Binary (*.lvl)"));
    if (!path.isEmpty() && main_window->writeMap(path, text)) accept();
}
