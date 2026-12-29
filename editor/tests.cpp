#include "main_window.hpp"
#include "object.hpp"
#include "game_level.hpp"
#include "run_window.hpp"
#include <QSettings>
#include <QtTest>
#include <QDockWidget>
#include <QScrollBar>
#include <QMessageBox>

// Exercise the shared simulation with a deterministic clock and no renderer.
class ShootingLevel : public game::GameLevel {
public:
    ShootingLevel() {
        init(nullptr);
        level.create(100, 50, {});
        cam.init(1280, 720, 320, 80);
        for (int x = 0; x < level.width; ++x) level.at(x,22)->solid = 1;
    }
    using GameLevel::cam;
    using GameLevel::complete;
    using GameLevel::updateHero;
    using GameLevel::emiter;
    using GameLevel::level;
    using GameLevel::hero;
    using GameLevel::objects;
};

class EditorTests : public QObject {
    Q_OBJECT
    QTemporaryDir settingsDir;
private slots:
    void initTestCase() {
        QVERIFY(settingsDir.isValid());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDir.path());
    }

    void backendSelection() {
        RunWindow settings;
        QCOMPARE(settings.backend->currentText(), QString("SDL2"));
        QCOMPARE(QFileInfo(settings.viewerProgram()).baseName(), QString("scroller"));
        auto *model = settings.backend->model();
        auto gl = model->index(1,0);
        const bool installed = model->flags(gl).testFlag(Qt::ItemIsEnabled);
        if (installed) {
            settings.backend->setCurrentIndex(1);
            RunWindow reopened;
            QCOMPARE(reopened.backend->currentText(), QString("SDL3 / OpenGL"));
            QCOMPARE(QFileInfo(reopened.viewerProgram()).baseName(), QString("scroller-gl"));
        }
        settings.exec_path->setText(settingsDir.path());
        QCOMPARE(settings.backend->currentIndex(), 0);
        QVERIFY(!model->flags(gl).testFlag(Qt::ItemIsEnabled));
        settings.exec_path->setText(QApplication::applicationDirPath());
        QCOMPARE(settings.backend->currentIndex(), installed ? 1 : 0);
        settings.backend->setCurrentIndex(0);
    }

    void graphicsPlaytest() {
        if (!qEnvironmentVariableIsSet("EMX_TEST_GL")) QSKIP("Requires a desktop OpenGL display");
        MainWindow window;
        window.show();
        auto *settings = window.findChild<RunWindow*>();
        auto *console = window.debug_window->findChild<QTextEdit*>();
        QVERIFY(settings && console);
        settings->exec_res->setCurrentIndex(0);
        for (int index : {1,0}) {
            settings->open();
            QTest::qWait(30);
            settings->backend->setCurrentIndex(index);
            QCOMPARE(settings->backend->currentIndex(), index);
            if (index && qEnvironmentVariableIsSet("EMX_CAPTURE")) settings->grab().save("backends.png");
            settings->close();
            window.runExec();
            QTRY_VERIFY_WITH_TIMEOUT(console->toPlainText().contains("preview.lvl loaded"), 7000);
            QVERIFY(console->toPlainText().contains("Graphics backend: " + settings->backend->currentText()));
            QTest::qWait(200);
            window.runExec();
        }
        QVERIFY(window.close());
    }

    void packageExport() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString assets = QApplication::applicationDirPath() + "/assets/";
        MainWindow window;
        auto *canvas = window.findChild<MapCanvas*>();
        auto *settings = window.findChild<RunWindow*>();
        QVERIFY(canvas && settings);
        QString error;
        for (const auto &name : QStringList{"starfall", "clockwork", "training"}) {
            const bool stars = name != "training";
            const QString background = assets + (stars ? "img/backgrounds/bg1.bmp" : "img/backgrounds/bg2.bmp");
            const QString gfx = assets + "img/level.gfx";
            QVERIFY(window.loadLevelFile(assets + "levels/" + name + ".lvl", gfx, background));
            const QString file = dir.filePath(name + ".emxp");
            if (!stars) canvas->level.setLevelName("Unsaved edits");
            QVERIFY2(window.writePackage(file, error), qPrintable(error));
            QFile package(file);
            QVERIFY(package.open(QIODevice::ReadOnly));
            QCOMPARE(package.read(4), QByteArray("EMXP"));
            QDataStream input(qUncompress(package.readAll()));
            quint8 version;
            input >> version;
            QCOMPARE(version, 1);
            QByteArray data;
            input >> data;
            std::ostringstream expected(std::ios::binary);
            QVERIFY(canvas->level.write(expected, false));
            QCOMPARE(data, QByteArray::fromStdString(expected.str()));
            for (const auto &path : {gfx, assets + "img/hero.gfx", assets + "img/enemy1.gfx",
                    assets + "img/shot.bmp", assets + "img/arial.ttf", background, assets + "img/bg1.gfx"}) {
                input >> data;
                QFile resource(path);
                QVERIFY(resource.open(QIODevice::ReadOnly));
                if (!stars && path.endsWith("bg1.gfx")) QVERIFY(data.isEmpty());
                else QCOMPARE(data, resource.readAll());
            }
            QCOMPARE(input.status(), QDataStream::Ok);
            QVERIFY(input.atEnd());
            if (qEnvironmentVariableIsSet("EMX_CAPTURE")) {
                QFile sample(name + ".emxp");
                QVERIFY(sample.open(QIODevice::WriteOnly));
                QVERIFY(package.seek(0));
                QCOMPARE(sample.write(package.readAll()), package.size());
            }
            package.close();
            settings->exec_bg->setText(dir.filePath("missing.bmp"));
            QVERIFY(!window.writePackage(file, error));
            QVERIFY(error.contains("missing.bmp"));
            QVERIFY(package.open(QIODevice::ReadOnly));
            QCOMPARE(package.read(4), QByteArray("EMXP"));
        }
    }

    void levels() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        game::Level map;
        map.create(4, 8, game::Tile(1, 2, 321));
        map.setLevelName("Test \"room\"");
        map.at(3,7)->layers[0] = 2;
        map.at(3,7)->layers[1] = 17;
        map.at(3,7)->layers[2] = 4;
        for (const char *suffix : {"map.lvl", "map.TXT"}) {
            auto path = dir.filePath(suffix);
            QVERIFY(map.saveLevelByName(path.toStdString()));
            game::Level copy;
            QVERIFY(copy.loadLevelByName(path.toStdString()));
            QCOMPARE(copy.getLevelName(), map.getLevelName());
            QCOMPARE(copy.at(3,7)->img, 321u);
            QCOMPARE(copy.at(3,7)->layers[1], 17);
            QCOMPARE(copy.at(3,7)->layers[2], 4);
            QFile file(path);
            QVERIFY(file.resize(file.size()/2));
            QVERIFY(!copy.loadLevelByName(path.toStdString()));
            QCOMPARE(copy.at(3,7)->layers[2], 4);
        }
        QVERIFY(!game::Level::validSize(-1, 1));
        QVERIFY(!game::Level::validSize(INT_MAX, INT_MAX));
    }

    void rapidFire() {
        ShootingLevel game;
        auto &bullets = game.emiter.particles;
        game.updateHero(0, false, 0, false, true);
        QCOMPARE(bullets.size(), size_t(1));
        game.updateHero(124, false, 0, false, true);
        QCOMPARE(bullets.size(), size_t(1));
        for (unsigned tick = 125; tick < 1000; tick += 25) {
            game.procParticles();
            game.updateHero(tick, true, 0, false, true);
        }
        QCOMPARE(bullets.size(), size_t(8));
        QVERIFY(bullets.front().x > bullets.back().x);
        game.updateHero(1000, true, 0, false, false);
        QCOMPARE(bullets.size(), size_t(8));
        game.updateHero(1025, true, -1, false, true);
        QCOMPARE(bullets.back().dir, 0);
        game.updateHero(1050, true, -1, false, true);
        QCOMPARE(game.hX(), 4);
        game.resetLevel();
        QVERIFY(bullets.empty());
        game.updateHero(1075, true, 0, false, true);
        QCOMPARE(bullets.size(), size_t(1));
    }

    void noAirborneShots() {
        ShootingLevel game;
        auto &bullets = game.emiter.particles;
        game.updateHero(0, true, 0, true, true);
        QVERIFY(game.hero.jumping);
        QVERIFY(bullets.empty());
        for (unsigned tick = 25; tick < 475; tick += 25) {
            game.updateHero(tick, true, 0, false, true);
            QVERIFY(game.hY() < 18);
            QVERIFY(bullets.empty());
        }
        game.updateHero(475, true, 0, false, true);
        QCOMPARE(game.hY(), 18);
        QCOMPARE(bullets.size(), size_t(1));

        // Jump during the firing pose. The existing round continues on its own.
        game.updateHero(500, true, 0, true, true);
        QVERIFY(game.hero.jumping);
        game.procParticles();
        QCOMPARE(bullets.front().x, 8);
        game.updateHero(625, true, 0, false, true);
        QCOMPARE(bullets.size(), size_t(1));
    }

    void ledgeAndSpawn() {
        ShootingLevel game;
        auto &bullets = game.emiter.particles;
        game.level.at(6,22)->solid = game.level.at(7,22)->solid = 0;
        game.updateHero(0, true, 1, false, false);
        game.updateHero(25, true, 1, false, true);
        QCOMPARE(game.hX(), 6);
        QVERIFY(game.hero.falling);
        QVERIFY(bullets.empty());
        game.level.at(5,22)->solid = 0;
        game.resetLevel();
        game.updateHero(200, false, 0, false, true);
        QVERIFY(bullets.empty());
        game.updateHero(225, true, 0, false, true);
        QVERIFY(game.hero.falling);
        QVERIFY(bullets.empty());
    }

    void simultaneousBullets() {
        ShootingLevel game;
        game::Enemy enemy(13,18,game::Walker);
        game.objects.push_back(&enemy);
        game.level.at(9,20)->solid = 1;
        game.emiter.addParticle(8,20,0,1);  // wall
        game.emiter.addParticle(0,20,0,0);  // left edge
        game.emiter.addParticle(12,20,0,1); // enemy
        game.emiter.addParticle(20,20,0,1); // clear path
        game.procParticles();
        QVERIFY(!enemy.dangerous());
        QCOMPARE(game.emiter.particles.size(), size_t(1));
        QCOMPARE(game.emiter.particles.front().x, 21);
    }

    void walkingEnemiesLand() {
        game::Level map;
        map.create(50, 30, {});
        for (int x = 17; x <= 24; ++x) map.at(x,20)->solid = 1;
        for (auto type : {game::Walker, game::Patroller}) {
            game::Enemy grandma(20, 8, type);
            for (int y = 9; y <= 16; ++y) {
                grandma.logic(&map);
                QCOMPARE(grandma.x, 20);
                QCOMPARE(grandma.y, y);
            }
            // Her two feet must stay on the platform as she turns at both ends.
            int left = grandma.x, right = grandma.x;
            for (int i = 0; i < 40; ++i) {
                grandma.logic(&map);
                QCOMPARE(grandma.y, 16);
                left = qMin(left, grandma.x);
                right = qMax(right, grandma.x);
            }
            QCOMPARE(left, 17);
            QCOMPARE(right, 23);
            grandma.reset();
            grandma.logic(&map);
            QCOMPARE(grandma.y, 9);
        }
    }

    void starfallCrossing() {
        ShootingLevel game;
        auto &map = game.level;
        const auto file = QApplication::applicationDirPath() + "/assets/levels/starfall.lvl";
        QVERIFY(map.loadLevel(file.toStdString()));
        QCOMPARE(map.width, 6 * 80);
        QCOMPARE(map.height, 45);
        QSet<unsigned> terrain;
        for (int x = 0; x < map.width; ++x) {
            for (int y = 0; y < map.height; ++y) {
                const auto &tile = *map.at(x, y);
                terrain.insert(tile.img);
                if (tile.img >= 15) QCOMPARE(int(tile.solid), tile.img == 19 ? 2 : 1);
            }
        }
        QCOMPARE(terrain.size(), 23);
        for (unsigned id = 0; id < 23; ++id) QVERIFY(terrain.contains(id));

        // Walk the lower route using the real jump and scroll physics, without enemies.
        game.cam.init(1280, 720, (map.width - 80) * 16, 0);
        QSet<int> jumps{24, 56, 87, 100, 179, 212, 224, 255, 292, 331, 348, 363, 409, 423, 455};
        for (unsigned tick = 0; tick < 1100 && !game.complete; ++tick) {
            bool jump = jumps.remove(game.hX());
            game.updateHero(tick * 25, true, 1, jump, false);
        }
        QVERIFY(game.complete);
        QVERIFY(game.hX() >= 5 * 80);
    }

    void clockworkDepths() {
        ShootingLevel game;
        auto &map = game.level;
        const auto file = QApplication::applicationDirPath() + "/assets/levels/clockwork.lvl";
        QVERIFY(map.loadLevel(file.toStdString()));
        QCOMPARE(map.width, 8 * 80);
        QCOMPARE(map.height, 4 * 45);
        QSet<unsigned> terrain;
        for (int x = 0; x < map.width; ++x) {
            for (int y = 0; y < map.height; ++y) {
                const auto &tile = *map.at(x, y);
                terrain.insert(tile.img);
                if (tile.img >= 23)
                    QCOMPARE(int(tile.solid), tile.img == 26 || tile.img == 30 ? 0 : 1);
            }
        }
        QCOMPARE(terrain.size(), 31);
        for (unsigned id = 0; id < 31; ++id) QVERIFY(terrain.contains(id));

        // Jump positions are distances from each row's starting edge.
        QSet<int> jumps[] = {
            {33, 76, 89, 109, 172, 185, 212, 250, 276, 292, 316, 369, 410, 427, 451, 493, 512, 527, 548, 569},
            {50, 65, 111, 138, 166, 189, 251, 268, 294, 341, 360, 385, 405, 418, 473, 494, 555, 572},
            {39, 63, 124, 140, 172, 216, 229, 271, 289, 320, 394, 410, 432, 483, 505, 521, 550, 562, 595},
            {45, 85, 98, 159, 173, 198, 236, 249, 283, 298, 323, 389, 403, 450, 466, 490, 537, 556, 569, 592}
        };
        game.cam.init(1280, 720, (map.width - 80) * 16, (map.height - 45) * 16);
        int row = 0;
        QSet<int> screens;
        for (unsigned tick = 0; tick < 6000 && !game.complete; ++tick) {
            screens.insert(game.hY() / 45 * 8 + game.hX() / 80);
            if (row < 3 && game.hY() >= (row + 1) * 45 + 25) ++row;
            const bool left = row % 2;
            const int distance = left ? map.width - 2 - game.hX() : game.hX();
            game.updateHero(tick * 25, true, left ? -1 : 1, jumps[row].remove(distance), false);
        }
        QVERIFY(game.complete);
        QCOMPARE(screens.size(), 32);
    }

    void trainingPatrollers() {
        game::Level map;
        auto file = QApplication::applicationDirPath() + "/assets/levels/training.lvl";
        QVERIFY(map.loadLevel(file.toStdString()));
        for (auto spawn : {QPoint(37, 12), QPoint(130, 16)}) {
            auto id = map.at(spawn.x(), spawn.y())->layers[2];
            QCOMPARE(int(id), int(game::Patroller));
            game::Enemy grandma(spawn.x(), spawn.y(), id);
            const int ground = spawn.x() == 37 ? 19 : 24;
            for (int i = 0; i < 60; ++i) {
                grandma.logic(&map);
                if (i < 4) continue;
                QCOMPARE(grandma.y + 4, ground);
                QVERIFY(map.checkType({grandma.x, ground}, 1));
                QVERIFY(map.checkType({grandma.x + 1, ground}, 1));
            }
        }
    }

    void movement() {
        game::Level map;
        map.create(50, 30, {});
        for (int x = 0; x < 50; ++x) map.at(x,20)->solid = 1;
        game::Enemy patroller(20, 8, game::Patroller), sentry(20,8,game::Sentry), hopper(20,16,game::Hopper);
        for (int tick = 0; tick < 12; ++tick) {
            patroller.logic(&map);
            sentry.logic(&map);
            hopper.logic(&map);
        }
        QCOMPARE(patroller.y, 16);
        QCOMPARE(patroller.x, 16);
        for (int tick = 0; tick < 50; ++tick) {
            patroller.logic(&map);
            QVERIFY(std::abs(patroller.x - 20) <= 10);
            QCOMPARE(patroller.y, 16);
        }
        QCOMPARE(sentry.x, 20);
        QVERIFY(sentry.y != 8 && std::abs(sentry.y-8) <= 5);
        QVERIFY(hopper.y < 16);
        hopper.death();
        QVERIFY(!hopper.dangerous());
        for (int i=0; i<8; ++i) hopper.logic(&map);
        QVERIFY(!hopper.active);
        hopper.reset();
        QVERIFY(hopper.dangerous());
        QCOMPARE(hopper.y,16);
    }

    void workflow() {
        MainWindow window;
        window.show();
        QTest::qWait(80);
        auto *canvas = window.findChild<MapCanvas*>();
        auto *tools = static_cast<ToolWindow*>(window.findChild<QDockWidget*>()->widget());
        QVERIFY(canvas && tools);
        QCOMPARE(canvas->level.width,160);
        QCOMPARE(tools->tiles->count(),32);
        QCOMPARE(tools->enemies->count(),4);
        if (qEnvironmentVariableIsSet("EMX_CAPTURE")) window.grab().save("editor.png");
        auto overview = window.findChild<QWidget*>("overview");
        QVERIFY(overview);
        QTest::mouseClick(overview, Qt::LeftButton, {}, QPoint(overview->width()-1,overview->height()/2));
        auto bar = window.findChild<QScrollArea*>()->horizontalScrollBar();
        QVERIFY(bar->value() > 0);
        const QString assets = QApplication::applicationDirPath()+"/assets/img/";
        game::Level map;
        map.create(80,45,{});
        QVERIFY(window.replaceMap(std::move(map), assets+"level.gfx", assets+"backgrounds/bg1.bmp"));
        auto pixel = [](int x,int y) { return QPoint(x*16+5,y*16+5); };
        auto drag = [&](int x,int y,int a,int b) {
            QTest::mousePress(canvas, Qt::LeftButton, {}, pixel(x,y));
            QTest::mouseRelease(canvas, Qt::LeftButton, {}, pixel(a,b));
        };
        auto click = [&](int x,int y,Qt::MouseButton button = Qt::LeftButton) {
            QTest::mouseClick(canvas, button, {}, pixel(x,y));
        };
        QTest::keyClick(canvas, Qt::Key_L);
        QCOMPARE(tools->mode(), ToolWindow::Line);
        QTest::mousePress(canvas, Qt::LeftButton, {}, pixel(1,1));
        QTest::keyClick(canvas, Qt::Key_Escape);
        QTest::mouseRelease(canvas, Qt::LeftButton, {}, pixel(6,1));
        QCOMPARE(canvas->history.count(),0);
        QTest::keyClick(canvas, Qt::Key_B);
        drag(1,1,11,1);
        QCOMPARE(canvas->level.at(6,1)->img,1u);
        QCOMPARE(canvas->history.count(),1);
        canvas->history.undo();
        QVERIFY(canvas->history.isClean());
        canvas->history.redo();
        tools->tool->setCurrentIndex(ToolWindow::Outline);
        drag(10,10,3,3);
        QCOMPARE(canvas->level.at(4,4)->img,0u);
        tools->enemies->setCurrentIndex(3);
        tools->tool->setCurrentIndex(ToolWindow::Enemy);
        click(4,4);
        tools->tiles->setCurrentRow(5);
        tools->tool->setCurrentIndex(ToolWindow::Fill);
        click(4,4);
        QCOMPARE(canvas->level.at(9,9)->img,5u);
        QCOMPARE(canvas->level.at(4,4)->layers[2],4);
        QCOMPARE(canvas->level.at(11,11)->img,0u);
        tools->tool->setCurrentIndex(ToolWindow::Eraser);
        click(5,7,Qt::RightButton);
        QCOMPARE(canvas->level.at(4,4)->layers[2],0);
        canvas->history.undo();
        tools->tool->setCurrentIndex(ToolWindow::Box);
        drag(12,12,15,15);
        QCOMPARE(canvas->level.at(14,14)->img,5u);
        tools->tool->setCurrentIndex(ToolWindow::Line);
        drag(1,11,4,14);
        QCOMPARE(canvas->level.at(2,12)->img,5u);
        click(1,1,Qt::MiddleButton);
        QCOMPARE(tools->tiles->currentRow(),1);
        click(20,20,Qt::RightButton);
        QCOMPARE(canvas->level.at(20,20)->layers[0],1);
        tools->tiles->setCurrentRow(tools->tiles->count() - 1);
        click(24,24);
        QCOMPARE(canvas->level.at(24,24)->solid,3);
        QCOMPARE(canvas->level.at(24,24)->img,0u);
        QTemporaryDir dir;
        auto file = dir.filePath("example.txt");
        QVERIFY(window.writeMap(file,true));
        QVERIFY(!canvas->history.isClean());
        window.runExec();
        QTRY_VERIFY_WITH_TIMEOUT(window.debug_window->findChild<QTextEdit*>()->toPlainText().contains("preview.lvl loaded"),5000);
        window.runExec();
        QVERIFY(!canvas->history.isClean());
        QTimer::singleShot(0, [] {
            if (auto box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))
                box->button(QMessageBox::Cancel)->click();
        });
        QVERIFY(!window.close());
        canvas->history.setClean();
        QVERIFY(window.loadLevelFile(file, assets+"level.gfx",assets+"backgrounds/bg1.bmp"));
        QCOMPARE(canvas->level.at(4,4)->layers[2],4);
        tools->zoom->setCurrentIndex(4);
        QCOMPARE(canvas->cell,32);
        QTest::mouseClick(canvas,Qt::LeftButton,{},QPoint(21*32+3,21*32+3));
        QCOMPARE(canvas->level.at(21,21)->img,1u);
        QVERIFY(window.saveFile());
        game::Level saved;
        QVERIFY(saved.loadLevelText(file.toStdString()));
        QCOMPARE(saved.at(21,21)->img,1u);
        QVERIFY(window.close());
    }
};

QTEST_MAIN(EditorTests)
#include "tests.moc"
