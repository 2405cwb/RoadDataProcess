#include "hnSurfacePanel.h"
#include "hnIrmReview.h"
#include "hnSurfaceProfile.h"
#include "hnSurfaceCanvas.h"
#include <QtWidgets>
#include <QtTest>
#include "../../QtAdvancedDocking/DockAreaWidget.h"
#include "../../QtAdvancedDocking/DockManager.h"
#include "../../QtAdvancedDocking/DockWidget.h"

// 仅使用只读样本，实际加载正式面板并核对跨块、锁定、复位与无数据处理。
int main(int argc, char** argv)
{
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QCoreApplication::setAttribute(Qt::AA_UseOpenGLES);
    QApplication app(argc, argv);
    if (app.arguments().size() != 2) return 1;
    QDir base(app.arguments().at(1));
    QStringList scan = base.entryList(QStringList(QStringLiteral("Mms*")), QDir::Dirs);
    QStringList road = base.entryList(QStringList(QStringLiteral("__*")), QDir::Dirs);
    if (scan.isEmpty() || road.isEmpty()) return 2;
    hnSurfaceRequest req;
    req.root = base.filePath(scan.first() + QStringLiteral("/PointCloud/1"));
    req.center = 816;
    req.width3d = 3.85;
    req.width2d = 3.75;
    req.frameLength = 2;
    req.diff = 14.673476757587398;
    req.frames = 287;
    req.forward = req.flipX = true;
    QDir photos(base.filePath(road.first() + QStringLiteral("/RoadImg/Camera0")));
    for (const QString& qstrDir : photos.entryList(QStringList(QStringLiteral("Image_*")), QDir::Dirs))
    {
        QDir folder(photos.filePath(qstrDir));
        for (const QString& qstrFile : folder.entryList(QStringList(QStringLiteral("*.jpg")), QDir::Files))
        {
            req.photos << folder.filePath(qstrFile);
        }
    }
    // 工程车辙每十厘米一条，IRI 第 126 段落在 1250–1260 米。
    hnIrmReview review(nullptr);
    QString root = base.filePath(road.first());
    review.load(root,root + QStringLiteral("/IRIMTD"),req.diff);
    review.resize(720,310);
    review.show();
    if (!review.summary(0.1).contains(QStringLiteral("4.25")) && !review.summary(0.1).contains(QStringLiteral("4.26"))) return 49;
    if (!review.summary(2296).contains(QStringLiteral("5.85"))) return 50;
    review.track(1255,1250,10);
    auto* tabs = review.findChild<QTabBar*>();
    tabs->setCurrentIndex(1);
    if (!review.summary(1255).contains(QStringLiteral("9.61"))) return 51;
    double jump = -1;
    review.jump = [&jump](double pos, int, int) { jump = pos; };
    for (auto* button : review.findChildren<QToolButton*>())
    {
        if (button->text() == QStringLiteral("窗内峰值")) button->click();
    }
    if (jump != 1255) return 52;
    review.grab().save(QStringLiteral("irm.png"));
    // 曲线单击与前后巡检应往返同一区间，缺测不能跨段跳位。
    auto* chart = review.findChild<QWidget*>(QStringLiteral("irmPlot"));
    if (!chart) return 60;
    jump = -1;
    QTest::mouseClick(chart,Qt::LeftButton,Qt::NoModifier,QPoint(chart->width()/2+17,60));
    if (jump != 1255) return 61;
    for (auto* b : review.findChildren<QToolButton*>()) if (b->text() == QStringLiteral("下一处")) b->click();
    if (jump <= 1255) return 62;
    for (auto* b : review.findChildren<QToolButton*>()) if (b->text() == QStringLiteral("上一处")) b->click();
    if (jump != 1255) return 63;
    for (int i = 2; i < 7; i++)
    {
        tabs->setCurrentIndex(i);
        if (review.summary(25).contains(QStringLiteral("无数据"))) return 53;
    }
    review.hide();
    hnSurfaceReader reader;
    auto mesh = reader.read(req);
    if (!mesh.error.isEmpty() || mesh.vertices.size() != 76800) return 3;
    int nValid = 0;
    for (const hnSurfaceVertex& v : mesh.vertices)
    {
        if (v.valid && qIsFinite(v.height) && qAbs(v.height) < 50) nValid++;
    }
    if (nValid < 70000) return 4;
    // 对照独立 DAT 解码的 101 号块第 3776 行、752 列，并核查跨文件位置。
    const auto ref = mesh.scan.sample(1776, 752);
    if (!ref.valid || qAbs(ref.x + 863.9) > 0.06 || qAbs(ref.z + 2070.8) > 0.06 || ref.intensity != 16) return 20;
    if (mesh.scan.sample(-1, 0).valid || mesh.scan.sample(4000, 1).valid || mesh.scan.sample(5, 2560).valid) return 21;
    hnSurfaceProfile profile(nullptr);
    profile.showSection(mesh.scan, 1776, 752, false, true);
    if (!profile.saveCsv(QStringLiteral("cross.csv"))) return 22;
    profile.showSection(mesh.scan, 1776, 752, true, true);
    if (!profile.saveCsv(QStringLiteral("along.csv"))) return 23;
    QFile along(QStringLiteral("along.csv"));
    QFile cross(QStringLiteral("cross.csv"));
    if (!along.open(QIODevice::ReadOnly) || !cross.open(QIODevice::ReadOnly)) return 24;
    const auto rows = along.readAll().trimmed().split('\n');
    const auto columns = cross.readAll().trimmed().split('\n');
    if (rows.size() != 4001 || columns.size() != 2561 || rows.at(1777) != columns.at(753)) return 25;
    if (!rows.at(2000).startsWith("815.999,101,3999,752,") || !rows.at(2001).startsWith("816.001,102,0,752,")) return 26;

    // 真实 Qt 窗口，以主程序相同的 GLES 后端验证绘制和交互。
    QFile css(QStringLiteral("../../../bin/Release-x64/config/blue.css"));
    if (!css.open(QIODevice::ReadOnly)) return 10;
    app.setStyleSheet(QString::fromUtf8(css.readAll()));
    QMainWindow window;
    auto* pManager = new hn::CDockManager(&window);
    auto* pDock = new hn::CDockWidget(QStringLiteral("三维路面分析"), &window);
    auto& panel = *new hnSurfacePanel([&req]() { return req; }, pDock);
    // 以两个真实视口驱动拾取和标记回传，转换回调固定到已知原始点。
    // 下行工程的桩号随采集距离减小，不能直接显示编码器里程。
    panel.stationAt = [](double dMeters) { return 1115000.0 - dMeters; };
    QWidget owner;
    QGraphicsView roadView(&owner), cloudView(&owner);
    roadView.setObjectName(QStringLiteral("sdkImageView"));
    cloudView.setObjectName(QStringLiteral("sdkImageView"));
    owner.resize(500, 200);
    roadView.resize(240, 200);
    cloudView.resize(240, 200);
    cloudView.move(250, 0);
    owner.show();
    int nPicked = 0;
    for (auto* pView : { &roadView, &cloudView })
    {
        hnSurfaceLink link;
        link.owner = pView;
        link.sample = [&nPicked](const QPoint&, double& dMeters, int& nColumn)
        {
            nPicked++;
            dMeters = 815.553;
            nColumn = 752;
            return true;
        };
        // 二维范围较窄，点云左右镜像，纵向仅显示扫描窗口中间一段。
        const bool bRoad = pView == &roadView;
        link.locate = [pView, bRoad](double dMeters, int nColumn, QPoint& pos)
        {
            if (bRoad && (nColumn < 200 || nColumn > 2299)) return false;
            int x = nColumn / 10;
            if (!bRoad) x = 255 - x;
            pos = QPoint(x, qRound((dMeters - 814) * 50));
            return pView->viewport()->rect().contains(pos);
        };
        panel.bindImage(link);
    }
    pDock->setWidget(&panel);
    // 用醒目的独立色块模拟相邻影像及覆盖分析窗口的标签页，检验重绘隔离。
    auto* pImage = new hn::CDockWidget(QStringLiteral("点云影像视图"), &window);
    auto* pMarker = new QLabel(QStringLiteral("邻窗"), pImage);
    pMarker->setStyleSheet(QStringLiteral("background:#ff00ff"));
    pImage->setWidget(pMarker);
    pManager->addDockWidget(hn::LeftDockWidgetArea, pImage);
    auto* pArea = pManager->addDockWidget(hn::RightDockWidgetArea, pDock);
    auto* pOther = new hn::CDockWidget(QStringLiteral("景观影像视图"), &window);
    auto* pCover = new QLabel(QStringLiteral("覆盖"), pOther);
    pCover->setStyleSheet(QStringLiteral("background:#ff00ff"));
    pOther->setWidget(pCover);
    pManager->addDockWidgetTabToArea(pOther, pArea);
    pDock->toggleView(false);
    window.resize(820, 610);
    window.show();
    QTest::qWait(100);
    if (panel.isVisible() || panel.findChild<QOpenGLWidget*>()) return 11;
    pDock->toggleViewAction()->trigger();
    auto waitFor = [&panel](const QString& qstrText) -> bool
    {
        for (int i = 0; i < 120; i++)
        {
            QTest::qWait(80);
            for (QLabel* pLabel : panel.findChildren<QLabel*>())
            {
                if (pLabel->text().contains(qstrText) && !pLabel->text().contains(QStringLiteral("预览"))) return true;
            }
        }
        return false;
    };
    if (!waitFor(QStringLiteral("811.00"))) return 46;
    auto* pRange = panel.findChild<QTabBar*>(QStringLiteral("surfaceRange"));
    if (!pRange || pRange->count() != 6) return 47;
    for (int i : { 0, 1, 4, 5, 2 })
    {
        pRange->setCurrentIndex(i);
        int length = pRange->tabData(i).toInt();
        if (!waitFor(QString::number(816 - length * 0.5, 'f', 2))) return 48;
    }
    // 切换范围不应替用户关闭跟随。让下一次影像滚动真正驱动网格切换。
    if (!panel.findChild<QCheckBox*>()->isChecked()) return 65;
    req.center = 804;
    if (!waitFor(QStringLiteral("800.00"))) return 66;
    req.center = 816;
    if (!waitFor(QStringLiteral("812.00"))) return 5;
    QTest::qWait(240);
    panel.grab().save(QStringLiteral("surface.png"));
    if (panel.findChild<QOpenGLWidget*>()) return 15;
    QWidget* pCanvas = panel.layout()->itemAt(1)->widget();
    if (!pCanvas || !pCanvas->testAttribute(Qt::WA_OpaquePaintEvent)) return 6;
    pArea->setCurrentDockWidget(pOther);
    window.resize(1040, 640);
    QTest::qWait(120);
    if (panel.isVisible()) return 16;
    pArea->setCurrentDockWidget(pDock);
    if (!waitFor(QStringLiteral("812.00"))) return 17;
    QTest::qWait(200);
    window.grab().save(QStringLiteral("docks.png"));
    // 实际渲染金色游标，检查镜像组合及跨块前后位置，不只比较内部行号。
    hnSurfaceCanvas projected(nullptr);
    projected.resize(500, 400);
    projected.show();
    auto marker = [&projected](int nRow, int nCol)
    {
        projected.setSection(nRow, nCol, false);
        QImage image = projected.grab().toImage();
        for (int y = 0; y < image.height(); y++)
        {
            for (int x = 0; x < image.width(); x++)
            {
                if (image.pixel(x,y) == qRgb(255, 189, 47)) return QPoint(x,y);
            }
        }
        return QPoint(-1,-1);
    };
    for (int i = 0; i < 4; i++)
    {
        projected.setMesh(mesh, i & 1, i & 2);
        QPoint a = marker(1000, 752);
        QPoint b = marker(3000, 752);
        QPoint c = marker(1000, 1800);
        if (a.x() < 0 || b.x() < 0 || c.x() < 0) return 43;
        if ((b.y() > a.y()) != bool(i & 2) || (c.x() < a.x()) != bool(i & 1)) return 44;
        if (qAbs(a.x() - b.x()) > 8 || qAbs(a.y() - c.y()) > 20) return 45;
    }
    projected.hide();
    // 旋转后截图应改变，复位恢复原视角。
    QImage before = pCanvas->grab().toImage();
    int nRoad = 0;
    for (int y = 0; y < before.height(); y++)
    {
        for (int x = 0; x < before.width(); x++)
        {
            QRgb color = before.pixel(x, y);
            if (qAlpha(color) != 255 || color == qRgb(255, 0, 255)) return 18;
            if (qGreen(color) > 130) nRoad++;
        }
    }
    if (nRoad < 1000) return 19;
    QTest::mousePress(pCanvas, Qt::LeftButton, Qt::NoModifier, QPoint(100, 100));
    QMouseEvent drag(QEvent::MouseMove, QPointF(200, 120), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(pCanvas, &drag);
    QTest::mouseRelease(pCanvas, Qt::LeftButton, Qt::NoModifier, QPoint(200, 120));
    if (pCanvas->grab().toImage() == before) return 12;
    panel.findChild<QPushButton*>()->click();
    if (pCanvas->grab().toImage() != before) return 13;
    // 默认点击不被捕获；开启拾取后追踪两侧游标和断面、扫描、反向点击。
    auto* pPick = panel.findChild<QToolButton*>(QStringLiteral("surfacePick"));
    auto* pPlay = panel.findChild<QToolButton*>(QStringLiteral("surfacePlay"));
    auto* pDirection = panel.findChild<QTabBar*>(QStringLiteral("surfaceDirection"));
    auto* pPosition = panel.findChild<QLabel*>(QStringLiteral("surfacePosition"));
    QTest::mouseClick(roadView.viewport(), Qt::LeftButton);
    if (nPicked != 0) return 27;
    // 未开启拾取时扫描也应联动，两侧按有效影像范围裁剪，暂停后退出。
    pPlay->click();
    auto* pRoadLine = roadView.viewport()->findChild<QWidget*>(QStringLiteral("surfaceLine"));
    auto* pCloudLine = cloudView.viewport()->findChild<QWidget*>(QStringLiteral("surfaceLine"));
    if (!pRoadLine || !pCloudLine || !pRoadLine->isVisible() || !pCloudLine->isVisible()) return 33;
    if (pRoadLine->x() != 20 || pRoadLine->width() != 210 || pCloudLine->width() != cloudView.viewport()->width()) return 34;
    int y = pRoadLine->y();
    QTest::qWait(200);
    if (pRoadLine->y() == y || pCloudLine->y() != pRoadLine->y() || nPicked) return 35;
    pPlay->click();
    if (pRoadLine->isVisible() || pCloudLine->isVisible()) return 36;
    pPick->click();
    QTest::mouseClick(roadView.viewport(), Qt::LeftButton);
    QTest::mouseClick(cloudView.viewport(), Qt::LeftButton);
    if (!pPosition->text().contains(QStringLiteral("K1114+184.447")) || !pPosition->text().contains(QStringLiteral("X -863.9"))) return 40;
    if (nPicked != 2 || !pPosition->text().contains(QStringLiteral("-2070.8"))) return 28;
    for (auto* pView : { &roadView, &cloudView })
    {
        auto* pMarker = pView->viewport()->findChild<QLabel*>();
        if (!pMarker || !pMarker->isVisible()) return 29;
    }
    QTest::mouseClick(pDirection, Qt::LeftButton, Qt::NoModifier, pDirection->tabRect(1).center());
    if (pDirection->currentIndex() != 1) return 42;
    QTest::qWait(100);
    if (pRoadLine->geometry().center().x() != 75 || pCloudLine->geometry().center().x() != 180) return 37;
    if (pRoadLine->height() != roadView.viewport()->height() || !pRoadLine->testAttribute(Qt::WA_TransparentForMouseEvents)) return 38;
    owner.grab().save(QStringLiteral("linked.png"));
    panel.grab().save(QStringLiteral("long.png"));
    const QString qstrOld = pPosition->text();
    pPlay->click();
    QTest::qWait(220);
    pPlay->click();
    if (qstrOld == pPosition->text()) return 30;
    if (pRoadLine->geometry().center().x() == 75 || pCloudLine->geometry().center().x() == 180) return 39;
    QTest::mouseClick(panel.findChild<QWidget*>(QStringLiteral("surfaceProfile")), Qt::LeftButton);
    if (pPosition->text().startsWith(QStringLiteral("815.553"))) return 31;
    QTest::mouseClick(pDirection, Qt::LeftButton, Qt::NoModifier, pDirection->tabRect(0).center());
    if (pDirection->currentIndex() != 0) return 42;
    QTest::mouseClick(pCanvas, Qt::LeftButton, Qt::NoModifier, pCanvas->rect().center());
    if (!pPosition->text().startsWith(QStringLiteral("816")) && !pPosition->text().startsWith(QStringLiteral("815"))) return 32;
    pPick->click();
    auto pMode = panel.findChild<QTabBar*>(QStringLiteral("surfaceMode"));
    if (!pMode || pMode->count() != 4 || panel.findChild<QComboBox*>()) return 41;
    auto pFollow = panel.findChild<QCheckBox*>();
    pFollow->click();
    req.center = 796;
    QTest::mouseClick(pMode, Qt::LeftButton, Qt::NoModifier, pMode->tabRect(1).center());
    if (pMode->currentIndex() != 1) return 42;
    if (!waitFor(QStringLiteral("812.00"))) return 7;
    QTest::qWait(350);
    panel.grab().save(QStringLiteral("photo.png"));
    pFollow->click();
    if (!waitFor(QStringLiteral("792.00"))) return 8;
    QTest::mouseClick(pMode, Qt::LeftButton, Qt::NoModifier, pMode->tabRect(2).center());
    if (pMode->currentIndex() != 2) return 42;
    QTest::qWait(500);
    panel.findChild<QSlider*>()->setValue(10);
    QTest::mouseClick(panel.findChild<QPushButton*>(), Qt::LeftButton);
    QTest::mouseClick(pMode, Qt::LeftButton, Qt::NoModifier, pMode->tabRect(3).center());
    if (pMode->currentIndex() != 3) return 42;
    QTest::qWait(500);
    panel.grab().save(QStringLiteral("points.png"));
    // 实测曲线往返：项目里程扣除偏移后锁定扫描行，复核后反查原记录。
    pMode->setCurrentIndex(0);
    pRange->setCurrentIndex(3);
    tabs->setCurrentIndex(1);
    panel.report = [&review](double dmi, double begin, double length)
    {
        review.track(dmi,begin,length);
        return review.summary(dmi);
    };
    panel.seekMetric(1255,1,0);
    // 原始采样中心距为 2 mm，窗口起点按厘米四舍五入。
    if (!waitFor(QStringLiteral("1235.33"))) return 54;
    if (!waitFor(QStringLiteral("9.61"))) return 59;
    QTest::qWait(500);
    panel.grab().save(QStringLiteral("dual.png"));
    if (!pFollow->isChecked()) return 69;
    req.center = 850;
    if (!waitFor(QStringLiteral("845.00"))) return 70;
    tabs->setCurrentIndex(0);
    review.track(830,825,10);
    review.jump = [&panel,&jump](double dmi,int mode,int channel)
    {
        jump = dmi;
        panel.seekMetric(dmi,mode,channel);
    };
    for (auto* b : review.findChildren<QToolButton*>()) if (b->text() == QStringLiteral("窗内峰值")) b->click();
    if (jump < 825 || jump >= 835 || pDirection->currentIndex() != 0) return 55;
    if (!waitFor(QStringLiteral("811.23"))) return 64;
    QTest::qWait(250);
    panel.grab().save(QStringLiteral("rut.png"));
    // 选区采用测试轮廓，底层为原始采样数据；越过窗口边界时禁止整块估量。
    QPolygon poly(QRect(950,407800,520,460),true);
    if (!mesh.scan.measure({ poly },req.width3d).contains(QStringLiteral("凹量"))) return 56;
    if (!mesh.scan.measure({ poly.translated(0,5000) },req.width3d).contains(QStringLiteral("不完整"))) return 57;
    panel.selectOutline({ poly },false);
    if (!waitFor(QStringLiteral("凹量"))) return 58;
    panel.grab().save(QStringLiteral("defect.png"));
    pRange->setCurrentIndex(2);
    if (!pFollow->isChecked()) return 67;
    req.center = 836;
    if (!waitFor(QStringLiteral("832.00"))) return 68;
    pDock->toggleView(false);
    req.center = 4;
    pDock->toggleView(true);
    if (!waitFor(QStringLiteral("0.00 "))) return 14;
    req.root.clear();
    if (!waitFor(QStringLiteral("请打开"))) return 9;
    return 0;
}
