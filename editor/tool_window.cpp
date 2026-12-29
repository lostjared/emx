#include "tool_window.hpp"
#include <QVBoxLayout>
#include <QFormLayout>

ToolWindow::ToolWindow(QWidget *parent) : QWidget(parent) {
    setMinimumWidth(224);
    auto layout = new QVBoxLayout(this);
    layout->setSpacing(9);
    tool = new QComboBox;
    tool->addItems({"Pencil    B", "Eraser    E", "Flood fill    F", "Line    L",
                    "Rectangle    R", "Filled box    X", "Pick tile    I", "Object    O", "Enemy    N"});
    layout->addWidget(tool);
    hint = new QLabel;
    hint->setWordWrap(true);
    hint->setMinimumHeight(fontMetrics().height() * 3);
    layout->addWidget(hint);
    layout->addWidget(new QLabel(tr("Terrain")));
    tiles = new QListWidget;
    tiles->setViewMode(QListView::IconMode);
    tiles->setMovement(QListView::Static);
    tiles->setResizeMode(QListView::Adjust);
    tiles->setIconSize({32, 32});
    tiles->setGridSize({46, 46});
    tiles->setMinimumHeight(100);
    tiles->setStyleSheet("QListWidget::item:selected { background:#277bb5; border:2px solid #69d4fb; }");
    layout->addWidget(tiles, 1);
    tileName = new QLabel;
    tileName->setWordWrap(true);
    layout->addWidget(tileName);
    overview = new QWidget;
    overview->setMinimumHeight(64);
    overview->setMaximumHeight(115);
    auto overviewLayout = new QVBoxLayout(overview);
    overviewLayout->setContentsMargins(0,0,0,0);
    layout->addWidget(overview,1);
    objects = new QComboBox;
    enemies = new QComboBox;
    objects->setIconSize({26, 26});
    enemies->setIconSize({20, 40});
    zoom = new QComboBox;
    zoom->addItems({"50%", "75%", "100%", "150%", "200%", "300%"});
    zoom->setCurrentIndex(2);
    auto rows = new QFormLayout;
    rows->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    rows->addRow(tr("Object"), objects);
    rows->addRow(tr("Enemy"), enemies);
    rows->addRow(tr("Zoom"), zoom);
    layout->addLayout(rows);
    grid = new QCheckBox(tr("Tile grid    G"));
    layout->addWidget(grid);
    connect(tiles, &QListWidget::currentRowChanged, this, [this](int index) {
        tileName->setText(index < 0 ? QString() : tiles->item(index)->toolTip());
    });
    connect(tiles, &QListWidget::itemClicked, this, [this] {
        if (mode() == Enemy || mode() == Object || mode() == Picker || mode() == Eraser)
            tool->setCurrentIndex(Pencil);
    });
    connect(objects, qOverload<int>(&QComboBox::activated), this, [this] { tool->setCurrentIndex(Object); });
    connect(enemies, qOverload<int>(&QComboBox::activated), this, [this] { tool->setCurrentIndex(Enemy); });
    auto describe = [this] {
        static const char *tips[] = {
            "Drag to draw. Right-click places an object. Middle-click samples a tile.",
            "Drag to erase terrain. Right-click a sprite to remove it.",
            "Click to fill connected terrain. Objects and enemies stay put.",
            "Drag between endpoints. Press Esc to cancel.",
            "Drag to outline a rectangle. Press Esc to cancel.",
            "Drag to fill a rectangle. Press Esc to cancel.",
            "Click a tile to sample it and switch to the pencil.",
            "Click to place an object. Right-click to remove a sprite.",
            "Click to place an enemy. Right-click to remove a sprite."
        };
        hint->setText(tr(tips[mode()]));
    };
    connect(tool, qOverload<int>(&QComboBox::currentIndexChanged), this, describe);
    describe();
}
