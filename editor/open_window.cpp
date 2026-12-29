#include "open_window.hpp"
#include "main_window.hpp"
#include <QFormLayout>
#include <QFileDialog>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QApplication>

QComboBox *fileChoice(QFormLayout *form, QString title, QStringList choices, QString filter) {
    auto row = new QHBoxLayout;
    auto combo = new QComboBox;
    auto browse = new QPushButton(QObject::tr("Browse..."));
    combo->addItems(choices);
    combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo->setMinimumContentsLength(30);
    row->addWidget(combo, 1);
    row->addWidget(browse);
    form->addRow(title, row);
    QObject::connect(browse, &QPushButton::clicked, combo, [=] {
        QString path = QFileDialog::getOpenFileName(combo, title, combo->currentText(), filter);
        if (!path.isEmpty()) {
            combo->addItem(path);
            combo->setCurrentIndex(combo->count()-1);
        }
    });
    return combo;
}

OpenWindow::OpenWindow(MainWindow *window) : QDialog(window) {
    setWindowTitle(tr("Open map"));
    setMinimumWidth(610);
    auto form = new QFormLayout(this);
    auto root = QApplication::applicationDirPath() + "/assets";
    QStringList maps;
    QDir levels(root + "/levels");
    for (auto &file : levels.entryList({"*.lvl", "*.txt"}, QDir::Files))
        maps << levels.absoluteFilePath(file);
    auto map = fileChoice(form, tr("Level"), maps, tr("Levels (*.lvl *.txt)"));
    auto gfx = fileChoice(form, tr("Graphics"), {root+"/img/level.gfx"}, tr("Graphics (*.gfx)"));
    auto bg = fileChoice(form, tr("Background"), {root+"/img/backgrounds/bg1.bmp",
        root+"/img/backgrounds/bg2.bmp",root+"/img/backgrounds/bg3.bmp"}, tr("Bitmap (*.bmp)"));
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Open | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, this, [=,this] {
        if (window->loadLevelFile(map->currentText(), gfx->currentText(), bg->currentText())) accept();
    });
}
