#include "run_window.hpp"
#include <QApplication>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QSettings>
#include <QSignalBlocker>
#include <QStandardItemModel>

namespace {
QSettings preferences() {
    return QSettings(QSettings::IniFormat, QSettings::UserScope, "LostSideDead", "EMX Editor");
}
}

RunWindow::RunWindow(QWidget *parent) : QDialog(parent) {
    setWindowTitle(tr("Run settings"));
    setMinimumWidth(530);
    auto form = new QFormLayout(this);
    exec_path = new QLineEdit(QApplication::applicationDirPath());
    form->addRow(tr("Viewer folder"), exec_path);
    backend = new QComboBox;
    backend->addItem(tr("SDL2"), "scroller");
    backend->addItem(tr("SDL3 / OpenGL"), "scroller-gl");
    form->addRow(tr("Graphics backend"), backend);
    auto hint = new QLabel;
    hint->setWordWrap(true);
    form->addRow(QString(), hint);
    auto updateHint = [this, hint] {
        hint->setText(QFileInfo(programPath(1)).isExecutable()
            ? tr("Changes apply on the next playtest. SDL3 requires OpenGL 3.3.")
            : tr("SDL3 / OpenGL is unavailable. Choose a viewer folder containing scroller-gl."));
    };
    refreshBackends();
    updateHint();
    connect(exec_path, &QLineEdit::textChanged, this, [this, updateHint] {
        refreshBackends();
        updateHint();
    });
    connect(backend, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
        preferences().setValue("viewer/backend", backend->currentData());
    });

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

QString RunWindow::programPath(int index) const {
    QString name = backend->itemData(index).toString();
#ifdef Q_OS_WIN
    name += ".exe";
#endif
    return QDir(exec_path->text()).absoluteFilePath(name);
}

QString RunWindow::viewerProgram() const {
    return programPath(backend->currentIndex());
}

void RunWindow::refreshBackends() {
    // Changing folders must not overwrite a saved OpenGL preference.
    QSignalBlocker block(backend);
    bool available = QFileInfo(programPath(1)).isExecutable();
    auto *model = static_cast<QStandardItemModel*>(backend->model());
    model->item(1)->setEnabled(available);
    auto saved = preferences().value("viewer/backend", "scroller").toString();
    backend->setCurrentIndex(available && saved == "scroller-gl" ? 1 : 0);
}
