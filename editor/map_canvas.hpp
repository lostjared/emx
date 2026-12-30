#pragma once

#include "level.hpp"
#include "tool_window.hpp"
#include <QUndoStack>
#include <QSet>
#include <QScrollArea>

class MapCanvas : public QWidget {
    Q_OBJECT
public:
    explicit MapCanvas(ToolWindow *tools);
    bool loadGraphics(const QString &path, const QString &background);
    void setMap(const game::Level &map);
    void setScale(int pixels);
    void attachOverview(QScrollArea *scroll);
    void cancel();
    game::Level level;
    QUndoStack history;
    QSize brush{1, 1};
    int cell = 16;
signals:
    void positionChanged(QString text);
    void mapChanged();
protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
private:
    ToolWindow *tools;
    QVector<QImage> terrain, objects, enemies;
    QVector<game::Tile> palette;
    QImage backdrop;
    QPoint cursorTile{-1, -1}, origin, last;
    ToolWindow::Mode mode = ToolWindow::Pencil;
    bool dragging = false;
    QSet<int> pending;
    bool hasGrid() const { return cell > 0 && level.width > 0 && level.height > 0; }
    int index(QPoint p) const { return p.y() * level.width + p.x(); }
    QPoint tileAt(QPoint pixel) const;
    void preview(QPoint end);
    void commit();
    void flood(QPoint start);
    void sprite(QPoint point, bool erase, bool enemy);
};
