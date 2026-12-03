#include <QApplication>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QMouseEvent>
#include <QMessageBox>
#include <QTimer>
#include <QVector>
#include <iostream>
#include <functional>
#include "../../hnApplication/hnSdkDiseaseGraphicsLayer.h"

struct hnRoadDiseaseInfo { int nID; int nDrawType; };
struct DeleteService
{
    int calls = 0;
    int lastId = -1;
    bool writable = true;
    std::function<void()> onDelete;
    bool deleteOneDisease(hnRoadDiseaseInfo& disease)
    {
        ++calls;
        lastId = disease.nID;
        if (writable && onDelete) onDelete();
        return writable;
    }
};
namespace hnApp
{
struct hnDataManager
{
    DeleteService service;
    static hnDataManager* getDataManager() { static hnDataManager manager; return &manager; }
    DeleteService* getDiseaseService() { return &service; }
};
}
struct hnBrowsePixWidget : QWidget
{
    int selectedId = 9;
    void setSelectedDiseaseId(int id) { selectedId = id; }
};
struct hn2d3dPixBaseWidget : hnBrowsePixWidget
{
    enum class WorkMode { NO_MODE, DELETE_MODE, ADD_MODE };
    enum class FrameMode { BIG_FRAME, LITTLE_FRAME, DESIGN_FACETS, DESIGN_LINE };
    WorkMode m_workMode = WorkMode::DELETE_MODE;
    FrameMode m_frameMode = FrameMode::BIG_FRAME;
    QGraphicsView* m_sdkImageView = nullptr;
    hnSdkDiseaseGraphicsLayer m_sdkDiseaseGraphicsLayer;
    QVector<hnRoadDiseaseInfo> m_currentWidgetDiseases, m_seclectedDiseases;
    QString m_selectedSdkDiseaseKey;
    bool m_isAllowDrawPix = false;
    int refreshes = 0, hints = 0;
    bool isSameSdkDisease(const hnRoadDiseaseInfo& disease, const QString& key) const
    { return key == QString::number(disease.nID); }
    void refreshSdkDiseaseLayer() { ++refreshes; }
    void showSdkNoDiseaseModeHint(const QPoint&) { ++hints; }
    bool handleSdkDeleteMousePress(QMouseEvent* mouseEvent);
};
struct DeleteMessageBox
{
    static int warnings;
    static void warning(QWidget*, const QString&, const QString&) { ++warnings; }
};
int DeleteMessageBox::warnings = 0;
// Qt 5.8 offscreen modal dialogs crash in the platform plugin; record the warning instead.
#define QMessageBox DeleteMessageBox
#include "production-delete.inc"
#undef QMessageBox

#define CHECK(condition) do { if (!(condition)) { std::cerr << "Failed at " << __LINE__ << ": " #condition << std::endl; return 1; } } while (false)
int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QGraphicsScene scene;
    scene.setSceneRect(-2000, -2000, 4000, 6000);
    QGraphicsView view(&scene);
    view.resize(900, 600);
    view.show();
    app.processEvents();
    hn2d3dPixBaseWidget widget;
    widget.m_sdkImageView = &view;
    widget.m_sdkDiseaseGraphicsLayer.setScene(&scene);
    auto& service = hnApp::hnDataManager::getDataManager()->service;
    for (int drawType : {0, 2, 3})
    {
        for (double scale : {0.2, 0.7, 1.4})
        {
            for (bool mirror : {false, true})
            {
                widget.m_frameMode = static_cast<hn2d3dPixBaseWidget::FrameMode>(drawType);
                widget.m_sdkDiseaseGraphicsLayer.clearDiseases();
                QPainterPath path;
                path.addRect(QRectF(100, 1000, 400, 800));
                widget.m_sdkDiseaseGraphicsLayer.addDiseasePath(QStringLiteral("42"), path, QString(), Qt::green, 2, Qt::SolidLine);
                view.setTransform(QTransform::fromScale(mirror ? -scale : scale, scale));
                view.centerOn(300, 1400);
                app.processEvents();
                widget.m_currentWidgetDiseases = {{42, drawType}};
                widget.m_seclectedDiseases = {{42, drawType}};
                widget.m_selectedSdkDiseaseKey = QStringLiteral("42");
                service.onDelete = [&widget]() { widget.m_currentWidgetDiseases.clear(); };
                const int before = service.calls;
                QMouseEvent click(QEvent::MouseButtonPress, view.mapFromScene(QPointF(300, 1400)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                CHECK(widget.handleSdkDeleteMousePress(&click));
                CHECK(service.calls == before + 1 && service.lastId == 42);
                CHECK(widget.m_seclectedDiseases.isEmpty() && widget.m_selectedSdkDiseaseKey.isEmpty());
                CHECK(widget.selectedId == -1 && widget.m_isAllowDrawPix);
            }
        }
    }
    const int before = service.calls;
    QMouseEvent click(QEvent::MouseButtonPress, view.mapFromScene(QPointF(300, 1400)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    widget.m_frameMode = hn2d3dPixBaseWidget::FrameMode::LITTLE_FRAME;
    CHECK(!widget.handleSdkDeleteMousePress(&click));
    widget.m_frameMode = hn2d3dPixBaseWidget::FrameMode::BIG_FRAME;
    widget.m_workMode = hn2d3dPixBaseWidget::WorkMode::ADD_MODE;
    CHECK(!widget.handleSdkDeleteMousePress(&click));
    widget.m_workMode = hn2d3dPixBaseWidget::WorkMode::DELETE_MODE;
    QMouseEvent rightClick(QEvent::MouseButtonPress, click.pos(), Qt::RightButton, Qt::RightButton, Qt::NoModifier);
    CHECK(!widget.handleSdkDeleteMousePress(&rightClick));
    widget.m_currentWidgetDiseases = {{42, 1}};
    CHECK(widget.handleSdkDeleteMousePress(&click));
    CHECK(service.calls == before);
    widget.m_currentWidgetDiseases = {{42, 0}};
    service.writable = false;
    const int refreshes = widget.refreshes;
    CHECK(widget.handleSdkDeleteMousePress(&click));
    CHECK(widget.refreshes == refreshes && widget.m_currentWidgetDiseases.size() == 1);
    CHECK(DeleteMessageBox::warnings == 1);
    service.writable = true;
    QMouseEvent miss(QEvent::MouseButtonPress, view.mapFromScene(QPointF(-1000, -1000)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    const int calls = service.calls;
    CHECK(widget.handleSdkDeleteMousePress(&miss));
    CHECK(service.calls == calls);
    std::cout << "PASS: 18 SDK hit/delete cases (frame, zoom, mirror), routing, mismatch, DB failure, empty click, synchronous refresh" << std::endl;
    widget.m_sdkDiseaseGraphicsLayer.setScene(nullptr);
    return 0;
}
