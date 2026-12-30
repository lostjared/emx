#include "main_window.hpp"
#include "new_window.hpp"
#include "open_window.hpp"
#include "run_window.hpp"
#include "gfx_window.hpp"
#include "pref_window.hpp"
#include "export_window.hpp"
#include "about_window.hpp"
#include <QApplication>
#include <QActionGroup>
#include <QCloseEvent>
#include <QDockWidget>
#include <QDataStream>
#include <QDir>
#include <QDesktopServices>
#include <QUrl>
#include <QFileDialog>
#include <QMenuBar>
#include <QMessageBox>
#include <QSaveFile>
#include <QStyle>
#include <QScrollBar>
#include <QStatusBar>
#include <QToolBar>
#include <iterator>
#include <sstream>

MainWindow::MainWindow() {
    resize(1290, 800);
    setWindowIcon(QIcon(":/images/col1.bmp"));
    tools = new ToolWindow;
    auto dock = new QDockWidget(tr("Drawing tools"), this);
    dock->setWidget(tools);
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    addDockWidget(Qt::LeftDockWidgetArea, dock);
    canvas = new MapCanvas(tools);
    scroll = new QScrollArea;
    scroll->setWidget(canvas);
    scroll->setAlignment(Qt::AlignCenter);
    scroll->setBackgroundRole(QPalette::Dark);
    setCentralWidget(scroll);
    canvas->attachOverview(scroll);
    auto coordinates = new QLabel;
    statusBar()->addPermanentWidget(coordinates);
    connect(canvas, &MapCanvas::positionChanged, coordinates, &QLabel::setText);
    connect(tools->zoom, qOverload<int>(&QComboBox::currentIndexChanged), this, &MainWindow::zoom);
    connect(&canvas->history, &QUndoStack::cleanChanged, this, &MainWindow::updateTitle);

    debug_window = new DebugWindow(this);
    createDialog = new NewWindow(this);
    openDialog = new OpenWindow(this);
    runDialog = new RunWindow(this);
    graphicsDialog = new GfxWindow(this);
    graphicsDialog->setMainWindow(this);
    preferences = new PrefWindow(this);
    preferences->setMainWindow(this);
    exportDialog = new ExportWindow(this);
    exportDialog->setMainWindow(this);
    auto about = new AboutWindow(this);
    auto bar = addToolBar(tr("Map"));
    bar->setMovable(false);
    bar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto action = [this](QMenu *menu, QString text, QKeySequence key, auto fn) {
        auto a = menu->addAction(text);
        a->setShortcut(key);
        connect(a, &QAction::triggered, this, fn);
        return a;
    };
    auto file = menuBar()->addMenu(tr("&File"));
    bar->addAction(action(file, tr("New"), QKeySequence::New, [this] { createDialog->open(); }));
    bar->addAction(action(file, tr("Open"), QKeySequence::Open, [this] { openDialog->open(); }));
    bar->addAction(action(file, tr("Save"), QKeySequence::Save, [this] { saveFile(); }));
    action(file, tr("Save As..."), QKeySequence("Ctrl+Shift+S"), [this] { saveFileAs(); });
    action(file, tr("Export..."), QKeySequence("Ctrl+E"), [this] { exportDialog->open(); });
    file->addSeparator();
    action(file, tr("Exit"), QKeySequence::Quit, [this] { close(); });

    auto edit = menuBar()->addMenu(tr("&Edit"));
    auto undo = canvas->history.createUndoAction(this);
    auto redo = canvas->history.createRedoAction(this);
    undo->setShortcuts(QKeySequence::Undo);
    redo->setShortcuts({QKeySequence("Ctrl+Y"), QKeySequence("Ctrl+Shift+Z")});
    edit->addActions({undo,redo});
    bar->addSeparator();
    bar->addActions({undo,redo});
    action(edit, tr("Cancel stroke"), QKeySequence(Qt::Key_Escape), [this] { canvas->cancel(); });
    edit->addSeparator();
    auto drawing = addToolBar(tr("Drawing"));
    drawing->setMovable(false);
    auto modes = new QActionGroup(this);
    QString shortcuts = "BEFLRXION";
    for (int i = 0; i < tools->tool->count(); ++i) {
        auto select = action(edit, tools->tool->itemText(i).section("    ",0,0), QKeySequence(shortcuts.mid(i,1)),
               [this,i] { tools->tool->setCurrentIndex(i); });
        select->setCheckable(true);
        select->setChecked(i == 0);
        modes->addAction(select);
        drawing->addAction(select);
        connect(tools->tool, qOverload<int>(&QComboBox::currentIndexChanged), this,
                [i,select](int current) { select->setChecked(current == i); });
    }
    bar->addSeparator();
    bar->addAction(action(edit, tr("Brush size..."), QKeySequence("Ctrl+B"), [this] { preferences->open(); }));
    action(edit, tr("Graphics packages..."), QKeySequence("Ctrl+G"), [this] { showGfx(); });
    auto view = menuBar()->addMenu(tr("&View"));
    auto toggle = dock->toggleViewAction();
    toggle->setShortcut(QKeySequence("Ctrl+T"));
    view->addAction(toggle);
    action(view, tr("Toggle grid"), QKeySequence("G"), [this] { tools->grid->toggle(); });
    action(view, tr("Zoom in"), QKeySequence::ZoomIn, [this] {
        tools->zoom->setCurrentIndex(qMin(5, tools->zoom->currentIndex()+1));
    });
    action(view, tr("Zoom out"), QKeySequence::ZoomOut, [this] {
        tools->zoom->setCurrentIndex(qMax(0, tools->zoom->currentIndex()-1));
    });
    action(view, tr("Console"), QKeySequence("Ctrl+D"), [this] { debug_window->show(); });
    auto pan = [&](QString label, QString key, QScrollBar *axis, int step) {
        action(view, label, QKeySequence("Ctrl+"+key), [this,axis,step] {
            axis->setValue(axis->value() + step * canvas->cell);
        });
    };
    pan(tr("Left"), "Left", scroll->horizontalScrollBar(), -1);
    pan(tr("Right"), "Right", scroll->horizontalScrollBar(), 1);
    pan(tr("Up"), "Up", scroll->verticalScrollBar(), -1);
    pan(tr("Down"), "Down", scroll->verticalScrollBar(), 1);
    auto run = menuBar()->addMenu(tr("&Run"));
    play = action(run, tr("Play"), QKeySequence("Ctrl+R"), [this] { runExec(); });
    play->setShortcuts({QKeySequence("Ctrl+R"), QKeySequence("F5")});
    play->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    bar->addSeparator();
    bar->addAction(play);
    const QString browserPlayer = QApplication::applicationDirPath() + "/EMX-Player.html";
    if (QFileInfo(browserPlayer).isFile()) {
        action(run, tr("Open browser player"), {}, [this, browserPlayer] {
            if (!QDesktopServices::openUrl(QUrl::fromLocalFile(browserPlayer)))
                QMessageBox::warning(this, tr("Cannot open player"), browserPlayer);
        });
    }
    action(run, tr("Run settings..."), QKeySequence("Ctrl+Shift+R"), [this] { runDialog->open(); });
    auto help = menuBar()->addMenu(tr("&Help"));
    action(help, tr("About"), {}, [about] { about->show(); });
    viewer.setProcessChannelMode(QProcess::MergedChannels);
    connect(&viewer, &QProcess::readyReadStandardOutput, this, [this] {
        debug_window->Log(QString::fromUtf8(viewer.readAllStandardOutput()));
    });
    connect(&viewer, qOverload<int,QProcess::ExitStatus>(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus) {
        play->setText(tr("Play"));
        play->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
        if (code && QFileInfo(viewer.program()).baseName() == "scroller-gl") {
            statusBar()->showMessage(tr("OpenGL viewer stopped. Check View > Console or choose SDL2 in Run Settings."));
        } else {
            statusBar()->showMessage(code ? tr("Viewer stopped. See View > Console for details.") :
                                            tr("Playtest finished"), 6000);
        }
    });

    // Open the demo as an untitled copy so Save never overwrites the example.
    QString root = QApplication::applicationDirPath() + "/assets";
    game::Level starter;
    if (!starter.loadLevel((root + "/levels/training.lvl").toStdString()))
        starter.create(160, 45, {});
    replaceMap(starter, root + "/img/level.gfx", root + "/img/backgrounds/bg1.bmp");
}

void MainWindow::zoom(int index) {
    static const int sizes[] = {8,12,16,24,32,48};
    if (index < 0 || index >= std::ssize(sizes) || canvas->cell <= 0) return;
    auto x = scroll->horizontalScrollBar(), y = scroll->verticalScrollBar();
    QPoint mid = scroll->viewport()->rect().center();
    QPoint focus = canvas->mapFrom(scroll->viewport(), mid);
    double factor = double(sizes[index])/canvas->cell;
    canvas->setScale(sizes[index]);
    x->setValue(qRound(focus.x()*factor)-mid.x());
    y->setValue(qRound(focus.y()*factor)-mid.y());
}

bool MainWindow::askSave() {
    if (canvas->history.isClean()) return true;
    auto choice = QMessageBox::question(this, tr("Unsaved edits"), tr("Save your changes before continuing?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    return choice == QMessageBox::Discard || (choice == QMessageBox::Save && saveFile());
}

void MainWindow::closeEvent(QCloseEvent *e) {
    if (!askSave()) { e->ignore(); return; }
    stopViewer();
    e->accept();
}

void MainWindow::updateTitle() {
    auto &level = canvas->level;
    setWindowTitle(tr("%1[*]  /  %2  (%3 x %4)  -  EMX Editor")
        .arg(fileName.isEmpty() ? tr("Untitled") : QFileInfo(fileName).fileName())
        .arg(QString::fromStdString(level.getLevelName())).arg(level.width).arg(level.height));
    setWindowModified(!canvas->history.isClean());
}

bool MainWindow::replaceMap(const game::Level &map, const QString &graphics, const QString &background,
                            const QString &filename) {
    if (!askSave()) return false;
    if (!canvas->loadGraphics(graphics, background)) {
        QMessageBox::warning(this, tr("Graphics unavailable"), tr("Check the graphics package and background bitmap."));
        return false;
    }
    stopViewer();
    fileName = filename;
    graphicsFile = graphics;
    runDialog->exec_bg->setText(background);
    canvas->setMap(map);
    preferences->setMaxSize(canvas->level.width, canvas->level.height);
    canvas->brush = canvas->brush.boundedTo({canvas->level.width, canvas->level.height});
    scroll->horizontalScrollBar()->setValue(0);
    scroll->verticalScrollBar()->setValue(0);
    updateTitle();
    statusBar()->showMessage(tr("Draw with the left mouse button. F5 plays a temporary copy."));
    return true;
}

bool MainWindow::loadLevelFile(const QString &path, const QString &graphics, const QString &background) {
    game::Level map;
    if (!map.loadLevelByName(path.toStdString())) {
        QMessageBox::warning(this, tr("Cannot open map"), tr("Check the level file and its format."));
        return false;
    }
    return replaceMap(map, graphics, background, path);
}

bool MainWindow::writeMap(const QString &path, bool text) {
    std::ostringstream stream(std::ios::binary);
    QSaveFile file(path);
    if (canvas->level.write(stream, text) && file.open(QIODevice::WriteOnly)) {
        const auto data = stream.str();
        if (file.write(data.data(), data.size()) == qint64(data.size()) && file.commit()) return true;
    }
    QMessageBox::warning(this, tr("Save failed"), path + "\n" + file.errorString());
    return false;
}

bool MainWindow::writePackage(const QString &path, QString &error) {
    // EMXP v1. Fixed slots keep local file names and paths out of the package.
    constexpr int maxBytes = 96 * 1024 * 1024;
    QByteArray payload;
    QDataStream out(&payload, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::BigEndian);
    out << quint8(1);
    std::ostringstream map(std::ios::binary);
    if (!canvas->level.write(map, false)) {
        error = tr("Could not serialize this map.");
        return false;
    }
    const auto bytes = map.view();
    out.writeBytes(bytes.data(), quint32(bytes.size()));

    QDir images(QDir(runDialog->exec_path->text()).absoluteFilePath("assets/img"));
    const QString background = runDialog->exec_bg->text();
    const bool stars = QFileInfo(background) == QFileInfo(images.filePath("backgrounds/bg1.bmp"));
    QStringList resources{graphicsFile, images.filePath("hero.gfx"), images.filePath("enemy1.gfx"),
        images.filePath("shot.bmp"), images.filePath("DejaVuSans-Bold.ttf"), background};
    if (stars) resources.append(images.filePath("bg1.gfx"));
    for (const auto &resource : resources) {
        QFile file(resource);
        if (!file.open(QIODevice::ReadOnly) || file.size() <= 0) {
            error = tr("Missing or unreadable resource\n%1").arg(file.fileName());
            return false;
        }
        if (file.size() + 4 + (stars ? 0 : 4) > maxBytes - payload.size()) {
            error = tr("The map and resources exceed the 96 MiB package limit.");
            return false;
        }
        const auto data = file.read(file.size());
        if (file.error() != QFile::NoError || data.size() != file.size()) {
            error = tr("Could not read %1").arg(file.fileName());
            return false;
        }
        out.writeBytes(data.constData(), quint32(data.size()));
    }

    if (!stars) out << quint32(0);
    // qCompress prefixes its zlib stream with the expanded size in big endian.
    const auto compressed = qCompress(payload, 6);
    QSaveFile file(path);
    if (out.status() != QDataStream::Ok || compressed.isEmpty()) {
        error = tr("Could not compress this package.");
        return false;
    }
    if (!file.open(QIODevice::WriteOnly) || file.write("EMXP", 4) != 4 ||
        file.write(compressed) != compressed.size() || !file.commit()) {
        error = tr("Could not write %1\n%2").arg(path, file.errorString());
        return false;
    }
    statusBar()->showMessage(tr("Exported level package to %1").arg(path), 6000);
    return true;
}

bool MainWindow::saveFile() {
    if (fileName.isEmpty()) return saveFileAs();
    if (!writeMap(fileName, fileName.endsWith(".txt", Qt::CaseInsensitive))) return false;
    canvas->history.setClean();
    updateTitle();
    statusBar()->showMessage(tr("Saved %1").arg(fileName), 5000);
    return true;
}

bool MainWindow::saveFileAs() {
    QString path = QFileDialog::getSaveFileName(this, tr("Save map"), fileName, tr("Binary level (*.lvl);;Text level (*.txt)"));
    if (path.isEmpty()) return false;
    if (!path.endsWith(".txt", Qt::CaseInsensitive) && !path.endsWith(".lvl", Qt::CaseInsensitive)) path += ".lvl";
    const QString previous = fileName;
    fileName = path;
    if (saveFile()) return true;
    fileName = previous;
    return false;
}

void MainWindow::stopViewer() {
    if (viewer.state() == QProcess::NotRunning) return;
    viewer.terminate();
    if (!viewer.waitForFinished(1200)) {
        viewer.kill();
        viewer.waitForFinished(1200);
    }
}

void MainWindow::runExec() {
    if (viewer.state() != QProcess::NotRunning) { stopViewer(); return; }
    if (!preview.isValid()) {
        QMessageBox::warning(this, tr("Cannot play"), tr("Could not create a temporary directory."));
        return;
    }
    QString path = preview.filePath("preview.lvl");
    if (!writeMap(path, false)) return;
    QDir dir(runDialog->exec_path->text());
    const QString program = runDialog->viewerProgram();
    viewer.setWorkingDirectory(dir.absolutePath());
    debug_window->clear();
    viewer.start(program, {"-p",dir.absoluteFilePath("assets"),"-l",path,"-g",graphicsFile,
                           "-b",runDialog->exec_bg->text(),"-r",runDialog->exec_res->currentText()});
    if (!viewer.waitForStarted(3000)) {
        QMessageBox::warning(this, tr("Cannot start viewer"), program + "\n" + viewer.errorString());
        return;
    }
    play->setText(tr("Stop"));
    play->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    statusBar()->showMessage(tr("%1   |   Arrows to move, A to jump, S to shoot, Tab for map view, Esc to exit.")
                             .arg(runDialog->backend->currentText()));
}

void MainWindow::showGfx() { graphicsDialog->open(); }

void MainWindow::setNewGfx(const QString &path) {
    createDialog->gfx_box->addItem(path);
    createDialog->gfx_box->setCurrentIndex(createDialog->gfx_box->count()-1);
}

void MainWindow::setPenSize(int width, int height) {
    canvas->brush = {width,height};
    statusBar()->showMessage(tr("Brush size %1 x %2").arg(width).arg(height), 4000);
}
