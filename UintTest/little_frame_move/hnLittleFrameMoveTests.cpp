#include <QCoreApplication>
#include <QFileInfo>
#include <QMap>
#include <QVector>
#include <QPoint>
#include <QRect>
#include <QRectF>
#include <QPainterPath>
#include <QImage>
#include <QDebug>
#include <QtMath>
#include "tools/GridSelectionTool.h"
#include <vector>
#include <iostream>
#include <fstream>
#include "../../hnCommon/hnDiseaseFrameMile.h"
#include "../../hnCommon/hnLittleFrameMileRange.h"
#include "../../hnApplication/LittleFrameRenderPathBuilder.h"
using namespace hnApp;
using std::vector;
struct LittleFrameSingleRectSelection { QString pixName; QRect singleRect; };
struct hn2dPointWithMileI { int x = 0, y = 0, m_dmi = 0; double m_time = 0; };
struct hn3dPointWithMileI { int x = 0, y = 0, z = 0, bottomEncoderMile = 0; };
struct hn2dRectI { hn2dPointWithMileI p0, p1, p2, p3; };
struct hn3dRectI { hn3dPointWithMileI p0, p1, p2, p3; };
struct hnRoadDiseaseInfo
{
    int nDrawType = 1;
    double dMileage = 0, dDmi = 4, dDmiStart = 0, dDmiEnd = 0;
    double dLength = 0.3, dWidth = 2.4, dArea = 0.26;
    vector<hn2dRectI> vec2dRect;
    vector<hn3dRectI> vec3dRect;
};
struct hnMile { double dEnclMile = 0; };
struct hnMoveProject { bool with3d = false; void* get3DProject() { return with3d ? this : nullptr; } };
struct hnMoveService
{
    bool allow = true;
    int writes = 0;
    hnRoadDiseaseInfo saved;
    bool updateDisease(const hnRoadDiseaseInfo& disease)
    { if (!allow) return false; writes++; saved = disease; return true; }
};
struct hnDataManager
{
    hnMoveProject project;
    hnMoveService service;
    static hnDataManager* getDataManager() { static hnDataManager value; return &value; }
    hnMoveProject* getCurrentProject() { return &project; }
    hnMoveService* getDiseaseService() { return &service; }
};
struct pixImagePoint { QString pixName; QPoint pixPoint; };
enum SdkLittleFrameRenderMode { SdkLittleFrameRenderDenseRect, SdkLittleFrameRenderSparseCells };
struct hn2d3dPixBaseWidget { QPainterPath sdkDiseaseScenePath(const hnRoadDiseaseInfo&) { return QPainterPath(); } };
struct hnBrowsePixWidget
{
    int m_pixHeight = 2000;
    qreal m_buttomFrameIdx = 3.2;
    QSize m_size = QSize(6365, 5000);
    QMap<int, QString> m_pixNameMap;
    QMap<QString, int> m_reversePixNameMap;
    QSize currentPaintImageSize() const { return m_size; }
    QPoint singleImagePointToBigImagePoint(const QPoint&, const QString&);
    QPoint bigImagePointToSingleImagePoint(const QPoint&, QString*);
    int getFrameIdxFromImagePoint(const QPoint&);
};
struct hn2dPixWidget : hn2d3dPixBaseWidget, hnBrowsePixWidget
{
    int m_pixWidth = 6365;
    double m_heightScale = 0.001;
    bool m_isHMirrored = false, m_isVMirrored = false, m_bRoadYForward = false;
    QMap<double, QString> m_milePixNameMap;
    double m_imageDistanceMeters = 2.0;
    QMap<QString, hnMile> m_pixNameHnMileMap;
    hn2dPixWidget()
    {
        for (int frame = 1; frame <= 20; frame++)
        {
            QString name = QString::number((frame - 1) * 2);
            m_pixNameMap.insert(frame, name);
            m_reversePixNameMap.insert(name, frame);
            hnMile mile; mile.dEnclMile = (frame - 1) * 2;
            m_pixNameHnMileMap.insert(name, mile);
            m_milePixNameMap.insert(mile.dEnclMile, name);
        }
    }
    bool resolve2dDiseaseImageNameByMile(double mile, QString& name) const;
    QPointF sdkPixPointToScenePoint(const pixImagePoint& point) const
    { return QPointF(point.pixPoint.x(), point.pixPoint.y() - (m_reversePixNameMap.value(point.pixName) - 1) * m_pixHeight); }
    bool mapSdkPointTo3d(const QString& name, const QPoint& point, hn3dPointWithMileI& result)
    { result.x = point.x(); result.y = point.y(); result.bottomEncoderMile = name.toInt(); return true; }
    bool cachedSdkLittleFrameScenePath(const hnRoadDiseaseInfo&, QPainterPath&) { return false; }
    void cacheSdkLittleFrameScenePath(const hnRoadDiseaseInfo&, const QPainterPath&, SdkLittleFrameRenderMode) {}
    bool validateDiseaseGeometryWithinValidArea(const hnRoadDiseaseInfo&) const { return true; }
    QVector<LittleFrameSingleRectSelection> m_currentLittleFrameSingleSelections;
    bool resolveSdkImageName(const QString& source, QString& target) { target = source; return true; }
    bool makeLittleFrameHn2dRect(const QRect&, hn2dRectI&);
    vector<hn2dRectI> generateLittleFrameHn2dRectVector(const QVector<QRect>&);
    bool translateLittleFramePoint(const hn2dPointWithMileI&, const QPoint&, hn2dPointWithMileI&, hn3dPointWithMileI*);
    bool moveSdkLittleFrameDisease(hnRoadDiseaseInfo&, const QPoint&);
    bool sdkLittleFrameCellSceneRect(const hnRoadDiseaseInfo&, int, QRectF&);
    int sdkLittleFrameHitIndex(const hnRoadDiseaseInfo&, const pixImagePoint&);
    QPainterPath sdkDiseaseScenePath(const hnRoadDiseaseInfo&);
};
bool validateLineCameraDiseaseGeometry(const hnRoadDiseaseInfo&, const hn2dPixWidget*) { return true; }
#include "production-move.inc"

hnRoadDiseaseInfo createDisease(hn2dPixWidget& view)
{
    hnRoadDiseaseInfo disease;
    for (int cell = 0; cell < 26; cell++)
    {
        int row = cell / 10;
        int column = cell % 10;
        int xs[] = {100 + column * 170, 270 + column * 170, 270 + column * 170, 100 + column * 170};
        int ys[] = {50 + row * 100, 50 + row * 100, 150 + row * 100, 150 + row * 100};
        hn2dRectI rect;
        hn2dPointWithMileI* points[] = { &rect.p0, &rect.p1, &rect.p2, &rect.p3 };
        for (int i = 0; i < 4; i++)
        {
            points[i]->x = view.m_isHMirrored ? 6365 - xs[i] : xs[i];
            points[i]->y = view.m_isVMirrored ? 1999 - ys[i] : ys[i];
            points[i]->m_dmi = 4;
        }
        disease.vec2dRect.push_back(rect);
    }
    return disease;
}
bool sameGeometry(const hnRoadDiseaseInfo& a, const hnRoadDiseaseInfo& b)
{
    if (a.vec2dRect.size() != b.vec2dRect.size()) return false;
    for (size_t i = 0; i < a.vec2dRect.size(); i++)
    {
        const hn2dPointWithMileI* ap[] = { &a.vec2dRect[i].p0, &a.vec2dRect[i].p1, &a.vec2dRect[i].p2, &a.vec2dRect[i].p3 };
        const hn2dPointWithMileI* bp[] = { &b.vec2dRect[i].p0, &b.vec2dRect[i].p1, &b.vec2dRect[i].p2, &b.vec2dRect[i].p3 };
        for (int j = 0; j < 4; j++) if (ap[j]->x != bp[j]->x || ap[j]->y != bp[j]->y || ap[j]->m_dmi != bp[j]->m_dmi) return false;
    }
    return true;
}
// 客户有效区域和整图边界分别验证全部镜像组合，直接调用生产函数。
int verifyHorizontalGridBoundaries()
{
    for (int flags = 0; flags < 4; flags++)
    for (int fullImage = 0; fullImage < 2; fullImage++)
    {
        hn2dPixWidget view;
        view.m_isHMirrored = (flags & 1) != 0;
        view.m_isVMirrored = (flags & 2) != 0;
        int left = fullImage ? 0 : 462;
        int right = fullImage ? 6365 : 5903;
        PhysicalGridSpec spec;
        spec.imageName = QStringLiteral("4");
        spec.imagePixelSize = QSize(6365, 2000);
        spec.physicalSizeMeters = QSizeF(3.2, 2.0);
        spec.gridAreaPixels = QRectF(view.m_isHMirrored ? 6365 - right : left, 0, right - left, 2000);
        if (spec.columnCount() != 32) return 20;
        QVector<QRectF> expected;
        for (const GridCell& cell : GridSelectionTool::cellsForImage(spec))
        {
            if (cell.row != 5) continue;
            LittleFrameSingleRectSelection selection;
            selection.pixName = spec.imageName;
            selection.singleRect = QRect(QPoint(qRound(cell.imageRect.left()), qRound(cell.imageRect.top())),
                QPoint(qRound(cell.imageRect.right()), qRound(cell.imageRect.bottom())));
            view.m_currentLittleFrameSingleSelections.append(selection);
            expected.append(QRectF(QPointF(selection.singleRect.topLeft()), QPointF(selection.singleRect.bottomRight())));
        }
        hnRoadDiseaseInfo disease;
        disease.vec2dRect = view.generateLittleFrameHn2dRectVector(QVector<QRect>());
        if (disease.vec2dRect.size() != 32) return 21;
        for (int i = 0; i < 32; i++)
        {
            const hn2dRectI& rect = disease.vec2dRect[i];
            for (const hn2dPointWithMileI* point : { &rect.p0, &rect.p1, &rect.p2, &rect.p3 })
                if (point->x < left || point->x > right) return 22;
            QRectF actual;
            if (!view.sdkLittleFrameCellSceneRect(disease, i, actual)) return 23;
            if (actual != expected[i].translated(0, -4000)) return 24;
            pixImagePoint hit;
            hit.pixName = spec.imageName;
            hit.pixPoint = expected[i].center().toPoint();
            if (view.sdkLittleFrameHitIndex(disease, hit) != i) return 25;
            hn2dPointWithMileI same;
            if (!view.translateLittleFramePoint(rect.p0, QPoint(), same, nullptr)
                || same.x != rect.p0.x || same.y != rect.p0.y || same.m_dmi != rect.p0.m_dmi) return 26;
        }
        // 重载整行后的实际绘制路径必须与预览网格重合。
        QRectF expectedBounds;
        for (const QRectF& cell : expected) expectedBounds = expectedBounds.united(cell);
        if (view.sdkDiseaseScenePath(disease).boundingRect() != expectedBounds.translated(0, -4000)) return 28;
        // 旧入口的末列保存位置也必须与 SDK 入口一致。
        const LittleFrameSingleRectSelection selection = view.m_currentLittleFrameSingleSelections.last();
        const QRect bigRect = selection.singleRect.translated(view.singleImagePointToBigImagePoint(QPoint(0, 0), selection.pixName));
        hn2dRectI legacy;
        if (!view.makeLittleFrameHn2dRect(bigRect, legacy)
            || legacy.p0.x != disease.vec2dRect.back().p0.x || legacy.p1.x != disease.vec2dRect.back().p1.x) return 27;
    }
    std::cout << "PASS: 32 cells at valid-area and full-image boundaries; 4 mirror combinations; production save, legacy save, render, hit and coordinate round trips\n";
    return 0;
}
int verifyFrameAnchors()
{
    // 对照整数帧长和小数帧长，穷举整条路线的顶点回查。
    int nFailures = 0;
    for (double dStep : { 2.0, 2.4, 1.5, 3.0 })
    {
        hn2dPixWidget view;
        view.m_imageDistanceMeters = dStep;
        view.m_milePixNameMap.clear();
        for (int i = 0; i < 1500; i++)
        {
            view.m_milePixNameMap.insert(i * dStep, QString::number(i));
        }
        for (int i = 0; i < 1500; i++)
        {
            QString qstrName;
            if (!view.resolve2dDiseaseImageNameByMile(int(i * dStep), qstrName) || qstrName != QString::number(i)) nFailures++;
        }
    }
    // 可选回放：每行给出纵向镜像、连续矩形数、末帧下标和逐顶点的 x、y、整数帧里程。
    const QByteArray path = qgetenv("HN_FRAME_REPLAY");
    if (path.isEmpty()) return nFailures;
    std::ifstream input(path.constData());
    hn2dPixWidget view;
    view.m_imageDistanceMeters = 2.4;
    view.m_pixHeight = 4000;
    view.m_milePixNameMap.clear();
    for (int i = 0; i < 100; i++)
    {
        view.m_milePixNameMap.insert(i * 2.4, QString::number(i));
        view.m_reversePixNameMap.insert(QString::number(i), i + 1);
    }
    int nCount = 0, nRect = 0, nLast = 0;
    while (input >> view.m_isVMirrored >> nRect >> nLast)
    {
        hnRoadDiseaseInfo disease;
        disease.nDrawType = 0;
        disease.dDmi = nLast * 2.4;
        QRectF expected;
        for (int i = 0; i < nRect; i++)
        {
            hn2dRectI rect;
            for (auto p : { &rect.p0, &rect.p1, &rect.p2, &rect.p3 })
            {
                if (!(input >> p->x >> p->y >> p->m_dmi)) return -1;
            }
            const int nTop = view.m_isVMirrored ? 3999 - rect.p0.y : rect.p0.y;
            const int nBottom = view.m_isVMirrored ? 3999 - rect.p2.y : rect.p2.y;
            expected = expected.united(QRectF(QPointF(rect.p0.x, nTop), QPointF(rect.p2.x, nBottom))
                .normalized().translated(0, -(nLast + 1 - nRect + i) * 4000));
            disease.vec2dRect.push_back(rect);
        }
        const QRectF actual = view.sdkDiseaseScenePath(disease).boundingRect();
        if (actual != expected) nFailures++;
        nCount++;
        std::cout << "case " << nCount << " offsetY=" << actual.top() - expected.top() << " deltaHeight=" << actual.height() - expected.height() << std::endl;
    }
    return nCount == 8 ? nFailures : -1;
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    // 回放旧库，避免只测新建内存对象。
    if (verifyFrameAnchors() != 0) return 45;
    int boundaryResult = verifyHorizontalGridBoundaries();
    if (boundaryResult) { std::cerr << "boundary failure " << boundaryResult << "\n"; return boundaryResult; }
    int cases = 0;
    for (int flags = 0; flags < 4; flags++)
    for (double bottom : {1.0, 3.2, 3.1231})
    for (int height : {4000, 5500})
    for (int dy : {-2100, -100, 100, 2100})
    {
        hn2dPixWidget view;
        view.m_isHMirrored = (flags & 1) != 0;
        view.m_isVMirrored = (flags & 2) != 0;
        // 纯二维切换方向后，跨帧移动的中心必须跟随画面位移。
        view.m_bRoadYForward = view.m_isVMirrored;
        view.m_buttomFrameIdx = bottom;
        view.m_size.setHeight(height);
        hnRoadDiseaseInfo disease = createDisease(view);
        hnRoadDiseaseInfo original = disease;
        QVector<QRectF> before;
        for (int i = 0; i < 26; i++) { QRectF rect; if (!view.sdkLittleFrameCellSceneRect(disease, i, rect)) return 1; before.append(rect); }
        QPoint offset(13, dy);
        if (!view.moveSdkLittleFrameDisease(disease, offset)) return 2;
        if (qAbs(disease.dMileage - (5.8 - dy * 0.001)) > 1e-8) return 32;
        if (disease.vec2dRect.size() != 26 || disease.dLength != 0.3 || disease.dWidth != 2.4 || disease.dArea != 0.26) return 3;
        for (int i = 0; i < 26; i++)
        {
            QRectF after;
            if (!view.sdkLittleFrameCellSceneRect(disease, i, after)) return 4;
            QRectF expected = before[i].translated(offset);
            if (after != expected) { std::cout << "FAIL shape flags=" << flags << " dy=" << dy << " cell=" << i << "\n"; return 5; }
        }
        const QPainterPath path = view.sdkDiseaseScenePath(disease);
        QRectF bounds = before.first();
        for (const QRectF& rect : before) bounds = bounds.united(rect);
        if (path.boundingRect() != bounds.translated(offset)) return 6;
        // 在每格内部取上下两个点，要求准确命中同一格，避免邻格共享边界造成假通过。
        for (int i = 0; i < 26; i++)
        {
            QRectF scene;
            view.sdkLittleFrameCellSceneRect(disease, i, scene);
            for (qreal y : {scene.top() + 25.0, scene.bottom() - 25.0})
            {
                const int dmi = 2 * qCeil(-y / 2000.0);
                pixImagePoint hit;
                hit.pixName = QString::number(dmi);
                hit.pixPoint = QPoint(qRound(scene.center().x()), qRound(y + dmi * 1000.0));
                if (view.sdkLittleFrameHitIndex(disease, hit) != i) return 7;
            }
        }
        if (!view.moveSdkLittleFrameDisease(disease, -offset) || !sameGeometry(disease, original)) return 8;
        cases++;
    }
    hn2dPixWidget view;
    hnRoadDiseaseInfo disease = createDisease(view), original = disease;
    int writes = hnDataManager::getDataManager()->service.writes;
    if (view.moveSdkLittleFrameDisease(disease, QPoint(10000, 0)) || !sameGeometry(disease, original)
        || hnDataManager::getDataManager()->service.writes != writes) return 9;
    if (view.moveSdkLittleFrameDisease(disease, QPoint(0, -100000)) || !sameGeometry(disease, original)
        || hnDataManager::getDataManager()->service.writes != writes) return 11;
    hnDataManager::getDataManager()->project.with3d = true;
    if (!view.moveSdkLittleFrameDisease(disease, QPoint(10, -100)) || disease.vec3dRect.size() != 26) return 12;
    hnDataManager::getDataManager()->project.with3d = false;
    disease = original;
    hnDataManager::getDataManager()->service.allow = false;
    if (view.moveSdkLittleFrameDisease(disease, QPoint(10, -100)) || !sameGeometry(disease, original)) return 10;
    std::cout << "PASS: " << cases << " complete 26-cell moves and inverse moves; 4 mirror combinations; cross-image rendering/hits; metrics preserved; failures do not change geometry\n";
    return 0;
}
