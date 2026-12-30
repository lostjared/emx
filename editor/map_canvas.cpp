#include "map_canvas.hpp"
#include "gfx_data.hpp"
#include "object.hpp"
#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QFileInfo>
#include <memory>
#include <QBitArray>
#include <QScrollBar>
#include <QLayout>

namespace {
using Mode = ToolWindow::Mode;

// Swap only the cells touched by one gesture. Undo and redo are symmetric.
class Stroke : public QUndoCommand {
    struct Change { game::Tile *cell; game::Tile value; };
    std::vector<Change> changes;
public:
    explicit Stroke(QString label) : QUndoCommand(label) {}
    void add(game::Tile *cell, const game::Tile &value) {
        if (cell->img != value.img || cell->solid != value.solid || cell->color != value.color ||
            !std::equal(cell->layers, cell->layers + 3, value.layers))
            changes.push_back({cell, value});
    }
    bool empty() const { return changes.empty(); }
    void redo() override {
        for (auto &c : changes) std::swap(*c.cell, c.value);
    }
    void undo() override { redo(); }
};

QImage keyed(QImage image, game::Color tint = {255, 255, 255}) {
    image = image.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < image.height(); ++y) {
        auto row = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            QRgb c = row[x];
            row[x] = (c & 0xffffff) == 0xffffff ? 0 :
                qRgb(qRed(c)*tint.r/255, qGreen(c)*tint.g/255, qBlue(c)*tint.b/255);
        }
    }
    return image;
}

template<class Visit>
void line(QPoint from, QPoint to, Visit visit) {
    int dx = to.x() - from.x(), dy = to.y() - from.y();
    int steps = qMax(qAbs(dx), qAbs(dy));
    visit(from);
    for (int i = 1; i <= steps; ++i)
        visit(from + QPoint(qRound(double(dx)*i/steps), qRound(double(dy)*i/steps)));
}
}

MapCanvas::MapCanvas(ToolWindow *panel) : tools(panel) {
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
    setFocusPolicy(Qt::StrongFocus);
    history.setUndoLimit(100);
    connect(&history, &QUndoStack::indexChanged, this, [this] { update(); });
    connect(tools->grid, &QCheckBox::toggled, this, [this] { update(); });
    connect(tools->tool, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] { cancel(); });
    game::GfxData sprites;
    QImage first;
    if (sprites.open((QApplication::applicationDirPath() + "/assets/img/enemy1.gfx").toStdString()))
        sprites.read([&](const game::GfxItem &item, char *data, int n) {
            if (item.obj == 6 && first.isNull()) first = QImage::fromData((uchar*)data, n, "BMP");
            return true;
        });
    if (first.isNull()) first = QImage(":/images/char.png");
    const QStringList names = {"Walker", "Patroller", "Sentry", "Hopper"};
    for (int i = 0; i < names.size(); ++i) {
        enemies.append(keyed(first, game::enemyTint(i+1)));
        tools->enemies->addItem(QPixmap::fromImage(enemies.last()), names[i]);
    }
}

bool MapCanvas::loadGraphics(const QString &path, const QString &background) {
    game::GfxData package;
    QImage bg(background, "BMP");
    if (bg.isNull() || !package.open(path.toStdString())) return false;
    QVector<QImage> tiles, items;
    QVector<game::Tile> values;
    QStringList names, itemNames;
    bool ok = package.read([&](const game::GfxItem &entry, char *data, int n) {
        if (entry.obj > 1) return true;
        QImage image = QImage::fromData(reinterpret_cast<uchar*>(data), n, "BMP");
        if (image.isNull()) return false;
        QString name = QFileInfo(QString::fromStdString(entry.filename)).completeBaseName();
        if (entry.obj == 0) {
            if (entry.solid > 255) return false;
            values.append(game::Tile(0, uint8_t(entry.solid), uint32_t(tiles.size())));
            tiles.append(keyed(image));
            names.append(name);
        } else {
            if (items.size() == 255) return false;
            items.append(keyed(image));
            itemNames.append(name);
        }
        return true;
    });
    if (!ok || tiles.isEmpty()) return false;
    // Exit is a map property, so it also works with packages that lack an exit image.
    QImage flag(16,16,QImage::Format_ARGB32);
    flag.fill(QColor("#152938"));
    {
        QPainter painter(&flag);
        painter.fillRect(1,0,3,16,Qt::white);
        painter.fillRect(4,0,12,9,QColor("#22efa6"));
    }
    tiles.append(flag);
    names.append(tr("Finish flag"));
    values.append(game::Tile(0,3,0));
    backdrop = bg;
    terrain = tiles;
    objects = items;
    palette = values;
    tools->tiles->clear();
    tools->objects->clear();
    const QStringList types = {"passable", "solid", "hazard", "exit"};
    for (int i = 0; i < tiles.size(); ++i) {
        auto icon = QPixmap::fromImage(tiles[i]).scaled(32, 32);
        if (values[i].solid == 2) {
            QPainter painter(&icon);
            painter.fillRect(0, 24, 32, 8, QColor("#ff4559"));
            painter.fillRect(10, 10, 12, 14, QColor("#ff7759"));
        }
        auto item = new QListWidgetItem(icon, "", tools->tiles);
        item->setToolTip(i == 0 ? tr("Empty terrain") :
            names[i] + " / " + types.value(values[i].solid, "custom"));
    }
    tools->tiles->setCurrentRow(tiles.size() > 1 ? 1 : 0);
    for (int i = 0; i < items.size(); ++i)
        tools->objects->addItem(QPixmap::fromImage(items[i]), itemNames[i]);
    tools->objects->setEnabled(!items.isEmpty());
    update();
    return true;
}

void MapCanvas::setMap(const game::Level &map) {
    cancel();
    history.clear();
    level.copyFrom(map);
    tools->tool->setCurrentIndex(Mode::Pencil);
    setScale(cell);
    emit mapChanged();
}

void MapCanvas::setScale(int pixels) {
    if (pixels <= 0) return;
    cell = pixels;
    setFixedSize(level.width * cell, level.height * cell);
    tools->overview->update();
    update();
}

QPoint MapCanvas::tileAt(QPoint p) const {
    return {qBound(0, p.x()/cell, level.width-1), qBound(0, p.y()/cell, level.height-1)};
}

void MapCanvas::paintEvent(QPaintEvent *event) {
    QPainter paint(this);
    paint.fillRect(event->rect(), QColor("#141922"));
    if (!hasGrid() || terrain.isEmpty()) return;
    QRect visible(tileAt(event->rect().topLeft()), tileAt(event->rect().bottomRight()));
    auto pixels = [this](QPoint p) { return p * cell; };
    auto draw = [&](QPoint p, const QImage &img) {
        paint.drawImage(QRect(pixels(p), img.size() * (cell/16.0)), img);
    };
    for (int x = visible.left()/80; x <= visible.right()/80; ++x)
        for (int y = visible.top()/45; y <= visible.bottom()/45; ++y)
            paint.drawImage(QRect(x*80*cell, y*45*cell, 80*cell, 45*cell), backdrop);
    for (int x = visible.left(); x <= visible.right(); ++x) {
        for (int y = visible.top(); y <= visible.bottom(); ++y) {
            auto &tile = *level.at(x, y);
            QRect r(pixels({x, y}), QSize(cell, cell));
            if (tile.img && tile.img < uint32_t(terrain.size()-1)) paint.drawImage(r, terrain[tile.img]);
            if (tile.solid == 2) paint.fillRect(r, QColor(255,56,78,170));
            if (tile.solid == 3) paint.drawImage(r, terrain.last());
            if (pending.contains(index({x, y}))) {
                int id = mode == Mode::Eraser ? 0 : tools->tiles->currentRow();
                if (id > 0) paint.drawImage(r, terrain[id]);
                paint.fillRect(r, id > 0 ? QColor(72,210,255,90) : QColor(255,90,80,130));
            }
        }
    }
    // Large sprites can be anchored outside the damaged region.
    int padX = 2, padY = 4;
    for (const auto &img : objects) {
        padX = qMax(padX, (img.width()+15)/16);
        padY = qMax(padY, (img.height()+15)/16);
    }
    for (int x = qMax(0, visible.left()-padX); x <= visible.right(); ++x)
        for (int y = qMax(0, visible.top()-padY); y <= visible.bottom(); ++y) {
            auto &tile = *level.at(x, y);
            int id = tile.layers[0], enemy = tile.layers[2];
            if (id && id <= objects.size()) draw({x,y}, objects[id-1]);
            if (enemy && enemy <= enemies.size()) draw({x,y}, enemies[enemy-1]);
        }
    if (tools->grid->isChecked()) {
        paint.setPen(QColor(210,230,255,58));
        for (int x = visible.left(); x <= visible.right(); ++x)
            paint.drawLine(x*cell, event->rect().top(), x*cell, event->rect().bottom());
        for (int y = visible.top(); y <= visible.bottom(); ++y)
            paint.drawLine(event->rect().left(), y*cell, event->rect().right(), y*cell);
    }
    paint.setPen(QPen(QColor("#61e3c6"), 1, Qt::DashLine));
    paint.drawRect(QRect(pixels({5,18}), QSize(2*cell,4*cell)).adjusted(0,0,-1,-1));
    paint.drawText(pixels({5,18}) - QPoint(0,4), tr("Start"));
    if (cursorTile.x() < 0 || dragging) return;
    QSize size(cell, cell);
    paint.setOpacity(0.65);
    auto tool = tools->mode();
    if (tool == Mode::Object || tool == Mode::Enemy) {
        QImage img = tool == Mode::Enemy ? enemies.value(tools->enemies->currentIndex()) :
                                          objects.value(tools->objects->currentIndex());
        if (!img.isNull()) {
            draw(cursorTile, img);
            size = img.size() * (cell / 16.0);
        }
    } else if (tool == Mode::Pencil || tool == Mode::Eraser) {
        size = brush * cell;
        QRect r(pixels(cursorTile), size);
        if (tool == Mode::Pencil && tools->tiles->currentRow() > 0)
            paint.fillRect(r, QBrush(QPixmap::fromImage(terrain[tools->tiles->currentRow()]).scaled(cell,cell)));
        else paint.fillRect(r, QColor("#ea665c"));
    }
    paint.setOpacity(1);
    paint.setPen(QPen(Qt::white, 2));
    paint.drawRect(QRect(pixels(cursorTile), size).adjusted(0,0,-1,-1));
}

void MapCanvas::preview(QPoint end) {
    if (mode != Mode::Pencil && mode != Mode::Eraser) pending.clear();
    auto mark = [&](QPoint p) { pending.insert(index(p)); };
    if (mode == Mode::Outline || mode == Mode::Box) {
        QRect r({qMin(origin.x(), end.x()), qMin(origin.y(), end.y())},
                QPoint(qMax(origin.x(), end.x()), qMax(origin.y(), end.y())));
        for (int x = r.left(); x <= r.right(); ++x)
            for (int y = r.top(); y <= r.bottom(); ++y)
                if (mode == Mode::Box || x == r.left() || x == r.right() || y == r.top() || y == r.bottom())
                    mark({x,y});
    } else if (mode == Mode::Line) {
        line(origin, end, mark);
    } else {
        line(last, end, [&](QPoint p) {
            for (int x = p.x(); x < qMin(level.width, p.x()+brush.width()); ++x)
                for (int y = p.y(); y < qMin(level.height, p.y()+brush.height()); ++y)
                    mark({x,y});
        });
    }
    last = end;
    update();
}

void MapCanvas::commit() {
    auto stroke = std::make_unique<Stroke>(tools->tool->currentText().section("    ", 0, 0));
    int id = mode == Mode::Eraser ? 0 : tools->tiles->currentRow();
    for (int key : pending) {
        auto *t = level.at(key % level.width, key / level.width);
        auto value = *t;
        value.setTile(id <= 0 ? game::Tile{} : palette[id]);
        stroke->add(t, value);
    }
    if (!stroke->empty()) history.push(stroke.release());
    cancel();
}

void MapCanvas::flood(QPoint start) {
    const auto target = *level.at(start.x(), start.y());
    int id = tools->tiles->currentRow();
    if (id < 0 || (target.img == palette[id].img && target.solid == palette[id].solid && !target.color)) return;
    QBitArray visited(level.width * level.height);
    QVector<QPoint> todo{start};
    auto stroke = std::make_unique<Stroke>(tr("Flood fill"));
    while (!todo.isEmpty()) {
        QPoint p = todo.takeLast();
        auto *t = level.at(p.x(), p.y());
        if (!t || visited.testBit(index(p))) continue;
        visited.setBit(index(p));
        if (t->img != target.img || t->solid != target.solid || t->color != target.color) continue;
        auto value = *t;
        value.setTile(id ? palette[id] : game::Tile{});
        stroke->add(t, value);
        todo << p + QPoint(1,0) << p - QPoint(1,0) << p + QPoint(0,1) << p - QPoint(0,1);
    }
    if (!stroke->empty()) history.push(stroke.release());
}

void MapCanvas::sprite(QPoint point, bool erase, bool enemy) {
    auto *tile = level.at(point.x(), point.y());
    if (erase) {
        int maxX = 2, maxY = 4;
        for (auto &image : objects) {
            maxX = qMax(maxX, (image.width()+15)/16);
            maxY = qMax(maxY, (image.height()+15)/16);
        }
        tile = nullptr;
        for (int x = point.x(); !tile && x >= qMax(0, point.x()-maxX+1); --x)
            for (int y = point.y(); y >= qMax(0, point.y()-maxY+1); --y) {
                auto *candidate = level.at(x,y);
                int id = candidate->layers[0];
                QSize size = candidate->layers[2] ? QSize(32,64) : objects.value(id-1).size();
                if ((point.x()-x)*16 < size.width() && (point.y()-y)*16 < size.height()) {
                    tile = candidate;
                    break;
                }
            }
        if (!tile) return;
    } else if (!enemy && tools->objects->currentIndex() < 0) return;
    auto value = *tile;
    value.layers[0] = !erase && !enemy ? tools->objects->currentIndex()+1 : 0;
    value.layers[2] = !erase && enemy ? tools->enemies->currentIndex()+1 : 0;
    auto stroke = std::make_unique<Stroke>(erase ? tr("Remove sprite") : enemy ? tr("Enemy") : tr("Object"));
    stroke->add(tile, value);
    if (!stroke->empty()) history.push(stroke.release());
}

void MapCanvas::mousePressEvent(QMouseEvent *event) {
    if (!hasGrid() || palette.isEmpty() || dragging) return;
    cursorTile = origin = last = tileAt(event->pos());
    mode = tools->mode();
    if (event->button() == Qt::RightButton) {
        if (mode == Mode::Pencil || mode == Mode::Eraser || mode == Mode::Object || mode == Mode::Enemy)
            sprite(origin, mode != Mode::Pencil, false);
    } else if (event->button() == Qt::MiddleButton || mode == Mode::Picker) {
        auto *sample = level.at(origin.x(), origin.y());
        auto id = sample->solid == 3 && !sample->img ? uint32_t(terrain.size()-1) : sample->img;
        if (id < uint32_t(terrain.size())) {
            tools->tiles->setCurrentRow(int(id));
            tools->tool->setCurrentIndex(Mode::Pencil);
        }
    } else if (event->button() == Qt::LeftButton) {
        if (mode == Mode::Object || mode == Mode::Enemy) sprite(origin, false, mode == Mode::Enemy);
        else if (mode == Mode::Fill) flood(origin);
        else {
            dragging = true;
            preview(origin);
        }
    }
    update();
}

void MapCanvas::mouseMoveEvent(QMouseEvent *event) {
    if (!hasGrid()) return;
    cursorTile = tileAt(event->pos());
    if (dragging && cursorTile != last) preview(cursorTile);
    QString text = tr("Tile %1, %2").arg(cursorTile.x()).arg(cursorTile.y());
    if (dragging) text += tr("    %1 x %2").arg(qAbs(cursorTile.x()-origin.x())+1)
                                            .arg(qAbs(cursorTile.y()-origin.y())+1);
    emit positionChanged(text);
    update();
}

void MapCanvas::mouseReleaseEvent(QMouseEvent *event) {
    if (dragging && event->button() == Qt::LeftButton) {
        if (!hasGrid()) {
            cancel();
            return;
        }
        preview(tileAt(event->pos()));
        commit();
    }
}

void MapCanvas::cancel() {
    dragging = false;
    pending.clear();
    cursorTile = {-1,-1};
    update();
}

void MapCanvas::leaveEvent(QEvent *) {
    cursorTile = {-1,-1};
    emit positionChanged({});
    update();
}

namespace {
class Overview : public QWidget {
    MapCanvas *canvas;
    QScrollArea *scroll;
    QImage map;
    QRect bounds() const {
        QSize size = map.size().scaled(this->size(), Qt::KeepAspectRatio);
        return QRect(QPoint((width()-size.width())/2, (height()-size.height())/2), size);
    }
    void rebuild() {
        auto &level = canvas->level;
        map = QImage(level.width, level.height, QImage::Format_RGB32);
        map.fill(QColor("#192436"));
        for (int x = 0; x < level.width; ++x)
            for (int y = 0; y < level.height; ++y) {
                auto &t = *level.at(x,y);
                if (t.solid == 1) map.setPixel(x,y,0xff8296af);
                if (t.solid == 2) map.setPixel(x,y,0xffff6554);
                if (t.solid == 3) map.setPixel(x,y,0xff49efaf);
            }
        QPainter p(&map);
        for (int x = 0; x < level.width; ++x)
            for (int y = 0; y < level.height; ++y) {
                auto &t = *level.at(x,y);
                if (t.layers[0]) p.fillRect(x,y,2,2,QColor("#ffcc54"));
                if (t.layers[2]) p.fillRect(x,y,2,4,QColor("#ff6378"));
            }
        update();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.fillRect(rect(), QColor("#101827"));
        if (map.isNull()) return;
        QRect target = bounds();
        painter.drawImage(target, map);
        if (canvas->size().isEmpty()) return;
        QPoint pos = canvas->mapFrom(scroll->viewport(), QPoint());
        QRect visible = QRect(pos,scroll->viewport()->size()).intersected(canvas->rect());
        double sx = double(target.width())/canvas->width(), sy = double(target.height())/canvas->height();
        QRectF box(target.x()+visible.x()*sx, target.y()+visible.y()*sy,
                   visible.width()*sx,visible.height()*sy);
        painter.setPen(QColor("#61e3c6"));
        painter.setBrush(QColor(97,227,198,32));
        painter.drawRect(box.adjusted(0,0,-1,-1));
    }
    void navigate(QPoint p) {
        if (map.isNull()) return;
        QRect target = bounds();
        auto *view = scroll->viewport();
        scroll->horizontalScrollBar()->setValue(qRound((p.x()-target.x())*double(canvas->width())/
                                                       qMax(1,target.width()))-view->width()/2);
        scroll->verticalScrollBar()->setValue(qRound((p.y()-target.y())*double(canvas->height())/
                                                     qMax(1,target.height()))-view->height()/2);
    }
    void mousePressEvent(QMouseEvent *event) override { navigate(event->pos()); }
    void mouseMoveEvent(QMouseEvent *event) override { navigate(event->pos()); }
public:
    Overview(MapCanvas *mapCanvas, QScrollArea *area) : canvas(mapCanvas), scroll(area) {
        setCursor(Qt::PointingHandCursor);
        setToolTip(tr("Click or drag to move around the map"));
        setObjectName("overview");
        connect(canvas, &MapCanvas::mapChanged, this, &Overview::rebuild);
        connect(&canvas->history, &QUndoStack::indexChanged, this, &Overview::rebuild);
        for (auto *bar : {scroll->horizontalScrollBar(), scroll->verticalScrollBar()}) {
            connect(bar, &QScrollBar::valueChanged, this, [this] { update(); });
            connect(bar, &QScrollBar::rangeChanged, this, [this] { update(); });
        }
    }
};
}

void MapCanvas::attachOverview(QScrollArea *scroll) {
    tools->overview->layout()->addWidget(new Overview(this, scroll));
}
