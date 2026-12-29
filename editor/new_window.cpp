#include "new_window.hpp"
#include "open_window.hpp"
#include "main_window.hpp"
#include <QFormLayout>
#include <QLineEdit>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QApplication>

NewWindow::NewWindow(MainWindow *window) : QDialog(window) {
    setWindowTitle(tr("New map"));
    setMinimumWidth(610);
    auto form = new QFormLayout(this);
    auto name = new QLineEdit(tr("Untitled Level"));
    name->setMaxLength(128);
    form->addRow(tr("Level name"), name);
    auto width = new QSpinBox;
    auto height = new QSpinBox;
    width->setRange(1, 99);
    height->setRange(1, 99);
    width->setValue(2);
    form->addRow(tr("Screens wide (80 tiles each)"), width);
    form->addRow(tr("Screens tall (45 tiles each)"), height);
    auto root = QApplication::applicationDirPath() + "/assets/img/";
    gfx_box = fileChoice(form, tr("Graphics"), {root+"level.gfx"}, tr("Graphics (*.gfx)"));
    auto bg = fileChoice(form, tr("Background"), {root+"backgrounds/bg1.bmp",
        root+"backgrounds/bg2.bmp",root+"backgrounds/bg3.bmp"}, tr("Bitmap (*.bmp)"));
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, this, [=,this] {
        int w = 80 * width->value(), h = 45 * height->value();
        if (!game::Level::validSize(w,h)) {
            QMessageBox::warning(this, tr("Map too large"), tr("Use at most 4,194,304 tiles."));
            return;
        }
        game::Level map;
        map.create(w,h,{});
        map.setLevelName(name->text().toStdString());
        if (window->replaceMap(std::move(map), gfx_box->currentText(), bg->currentText())) accept();
    });
}
