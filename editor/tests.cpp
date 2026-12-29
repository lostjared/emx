#include "main_window.hpp"
#include "object.hpp"
#include <QtTest>
#include <QDockWidget>
#include <QScrollBar>
#include <QMessageBox>

class EditorTests : public QObject {
    Q_OBJECT
private slots:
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

    void movement() {
        game::Level map;
        map.create(50, 30, {});
        for (int x = 0; x < 50; ++x) map.at(x,20)->solid = 1;
        game::Enemy glider(20, 8, game::Glider), sentry(20,8,game::Sentry), hopper(20,16,game::Hopper);
        for (int tick = 0; tick < 12; ++tick) {
            glider.logic(&map);
            sentry.logic(&map);
            hopper.logic(&map);
        }
        QCOMPARE(glider.y, 8);
        QVERIFY(glider.x < 20 && glider.x >= 10);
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
        QCOMPARE(tools->tiles->count(),16);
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
        tools->tiles->setCurrentRow(15);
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
