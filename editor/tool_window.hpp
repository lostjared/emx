#pragma once

#include <QComboBox>
#include <QListWidget>
#include <QCheckBox>
#include <QLabel>
#include <QSpinBox>

class ToolWindow : public QWidget {
public:
    enum Mode { Pencil, Eraser, Fill, Line, Outline, Box, Picker, Object, Enemy };
    explicit ToolWindow(QWidget *parent = nullptr);
    Mode mode() const { return Mode(tool->currentIndex()); }
    QComboBox *tool, *objects, *enemies, *zoom;
    QListWidget *tiles;
    QLabel *tileName, *hint;
    QWidget *overview;
    QCheckBox *grid;
};
