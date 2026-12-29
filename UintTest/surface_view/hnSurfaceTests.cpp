#include "hnSurfacePanel.h"
#include "hnSurfaceCanvas.h"
#include <QtWidgets>
#include <QtTest>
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
    hnSurfaceReader reader;
    auto mesh = reader.read(req);
    if (!mesh.error.isEmpty() || mesh.vertices.size() != 76800) return 3;
    int nValid = 0;
    for (const hnSurfaceVertex& v : mesh.vertices)
    {
        if (v.valid && qIsFinite(v.height) && qAbs(v.height) < 50) nValid++;
    }
    if (nValid < 70000) return 4;

    // 真实 Qt 窗口，以主程序相同的 GLES 后端验证绘制和交互。
    QFile css(QStringLiteral("../../../bin/Release-x64/config/blue.css"));
    if (!css.open(QIODevice::ReadOnly)) return 10;
    app.setStyleSheet(QString::fromUtf8(css.readAll()));
    QMainWindow window;
    auto* pManager = new hn::CDockManager(&window);
    auto* pDock = new hn::CDockWidget(QStringLiteral("三维路面分析"), &window);
    auto& panel = *new hnSurfacePanel([&req]() { return req; }, pDock);
    pDock->setWidget(&panel);
    pManager->addDockWidget(hn::RightDockWidgetArea, pDock);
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
    if (!waitFor(QStringLiteral("812.00"))) return 5;
    QTest::qWait(240);
    panel.grab().save(QStringLiteral("surface.png"));
    auto pCanvas = panel.findChild<QOpenGLWidget*>();
    if (!pCanvas || !pCanvas->isValid()) return 6;
    // 旋转后截图应改变，复位恢复原视角。
    QImage before = pCanvas->grabFramebuffer();
    QTest::mousePress(pCanvas, Qt::LeftButton, Qt::NoModifier, QPoint(100, 100));
    QMouseEvent drag(QEvent::MouseMove, QPointF(200, 120), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(pCanvas, &drag);
    QTest::mouseRelease(pCanvas, Qt::LeftButton, Qt::NoModifier, QPoint(200, 120));
    if (pCanvas->grabFramebuffer() == before) return 12;
    panel.findChild<QPushButton*>()->click();
    if (pCanvas->grabFramebuffer() != before) return 13;
    auto pMode = panel.findChild<QComboBox*>();
    auto pFollow = panel.findChild<QCheckBox*>();
    pFollow->click();
    req.center = 796;
    pMode->setCurrentIndex(1);
    if (!waitFor(QStringLiteral("812.00"))) return 7;
    QTest::qWait(350);
    panel.grab().save(QStringLiteral("photo.png"));
    pFollow->click();
    if (!waitFor(QStringLiteral("792.00"))) return 8;
    pMode->setCurrentIndex(2);
    QTest::qWait(500);
    panel.findChild<QSlider*>()->setValue(10);
    QTest::mouseClick(panel.findChild<QPushButton*>(), Qt::LeftButton);
    pMode->setCurrentIndex(3);
    QTest::qWait(500);
    panel.grab().save(QStringLiteral("points.png"));
    pDock->toggleView(false);
    req.center = 4;
    pDock->toggleView(true);
    if (!waitFor(QStringLiteral("0.00 "))) return 14;
    req.root.clear();
    if (!waitFor(QStringLiteral("请打开"))) return 9;
    return 0;
}
