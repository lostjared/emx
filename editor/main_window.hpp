#pragma once

#include "map_canvas.hpp"
#include "debug_window.hpp"
#include <QMainWindow>
#include <QProcess>
#include <QScrollArea>
#include <QTemporaryDir>
#include <QTextStream>

class NewWindow;
class OpenWindow;
class GfxWindow;
class RunWindow;
class PrefWindow;
class ExportWindow;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();
    DebugWindow *debug_window;
    void showGfx();
    void setNewGfx(const QString &path);
    void setPenSize(int width, int height);
    bool loadLevelFile(const QString &file, const QString &graphics, const QString &background);
    bool replaceMap(const game::Level &map, const QString &graphics, const QString &background,
                    const QString &filename = {});
    bool writeMap(const QString &filename, bool text);
    bool writePackage(const QString &filename, QString &error);
    bool saveFile();
    bool saveFileAs();
    void runExec();
protected:
    void closeEvent(QCloseEvent *) override;
private:
    ToolWindow *tools;
    MapCanvas *canvas;
    QScrollArea *scroll;
    NewWindow *createDialog;
    OpenWindow *openDialog;
    RunWindow *runDialog;
    GfxWindow *graphicsDialog;
    PrefWindow *preferences;
    ExportWindow *exportDialog;
    QAction *play;
    QProcess viewer;
    QTemporaryDir preview;
    QString fileName, graphicsFile;
    bool askSave();
    void stopViewer();
    void updateTitle();
    void zoom(int index);
};
