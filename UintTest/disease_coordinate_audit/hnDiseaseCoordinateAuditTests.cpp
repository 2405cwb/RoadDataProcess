#include <QCoreApplication>
#include <QMap>
#include <QVector>
#include <QPoint>
#include <QSize>
#include <QImage>
#include <QDebug>
#include <QtMath>
#include <iostream>

// 隔离图像与工程提供者，坐标换算和线状里程函数均从正式源码原样提取。
class hnBrowsePixWidget
{
public:
    int m_pixHeight = 2000;
    qreal m_buttomFrameIdx = 1;
    QImage m_tmpPixImageWithoutDisease;
    QMap<int, QString> m_pixNameMap;
    QMap<QString, int> m_reversePixNameMap;
    QSize m_size = QSize(6365, 5000);
    QSize currentPaintImageSize() const { return m_size; }
    int height() const { return 700; }
    int getFrameIdxFromImagePoint(const QPoint& point);
    qreal getMod(qreal a, qreal b);
    QPoint singleImagePointToBigImagePoint(const QPoint& point, const QString& name);
    QPoint bigImagePointToSingleImagePoint(const QPoint& point, QString* name);
};
#include "production-browse.inc"
struct pixImagePoint { QString pixName; QPoint pixPoint; };
enum WidgetType { WIDGET_2D, WIDGET_3D };
struct hnAuditSetting { double dRadioX = 0.001; };
struct hnAuditProject
{
    hnAuditSetting getCurProSetInfo() { return hnAuditSetting(); }
    hnAuditProject* get3DProject() { return this; }
    double getImageWidthScale() { return 0.001; }
};
namespace hnApp
{
class hnDataManager
{
public:
    static hnDataManager* getDataManager() { static hnDataManager manager; return &manager; }
    hnAuditProject project;
    hnAuditProject* getCurrentProject() { return &project; }
};
}
using hnApp::hnDataManager;
class hn2d3dPixBaseWidget
{
public:
    int m_pixHeight = 2000;
    bool m_isVMirrored = false;
    WidgetType m_widgetType = WIDGET_2D;
    bool m_bRoadYForward = false;
    double sdkPixPointToEncoderMile(const pixImagePoint& point) const
    { return point.pixName.toDouble() + (m_pixHeight - point.pixPoint.y()) * 0.001; }
    double caculateLineDiseaseLenth(QVector<pixImagePoint> points, WidgetType type);
    double sdkDiseasePointToEncoderMile(const pixImagePoint& point) const;
    QMap<int, double> createLineDiseaseMileMap(const QVector<pixImagePoint>& points);
    double calculateLineDiseaseCenterMile(QVector<pixImagePoint> points);
    double calculateLineDiseaseBeginMile(QVector<pixImagePoint> points);
    double calculateLineDiseaseEndMile(QVector<pixImagePoint> points);
};
#include "production-line.inc"
int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    int failures = 0;
    hnBrowsePixWidget view;
    for (int i = 1; i <= 100; i++)
    {
        QString name = QString::number(i);
        view.m_pixNameMap.insert(i, name);
        view.m_reversePixNameMap.insert(name, i);
    }
    // 缓存图像不存在或尺寸滞后时，仍应按当前逻辑图像尺寸精确往返。
    for (int cacheHeight : {0, 3000, 5000})
    {
        view.m_tmpPixImageWithoutDisease = QImage(1, cacheHeight, QImage::Format_RGB32);
        for (double bottom : {1.0, 1.2, 1.5, 1.8, 25.0, 25.2, 25.5, 25.8, 25.1231, 25.123456, 99.8})
        {
            view.m_buttomFrameIdx = bottom;
            for (int frame : {1, 2, 25, 26, 99, 100})
            {
                QString sourceName = QString::number(frame);
                for (int y : {0, 1, 99, 999, 1999})
                {
                    QPoint original(120, y);
                    QPoint big = view.singleImagePointToBigImagePoint(original, sourceName);
                    QString resultName;
                    QPoint result = view.bigImagePointToSingleImagePoint(big, &resultName);
                    if (result != original || resultName != sourceName)
                    {
                        failures++;
                        if (failures < 5) std::cout << "FAIL roundtrip: cache=" << cacheHeight << " bottom=" << bottom
                            << " frame=" << frame << " y=" << y << " got=" << resultName.toStdString()
                            << "," << result.y() << "\n";
                    }
                }
            }
        }
    }
    // 首图最底边允许 y=图高；超出工程与不存在的图名必须保持失败状态。
    view.m_buttomFrameIdx = 1.0;
    QString boundaryName;
    QPoint bottomBig = view.singleImagePointToBigImagePoint(QPoint(120, 2000), QStringLiteral("1"));
    if (view.bigImagePointToSingleImagePoint(bottomBig, &boundaryName) != QPoint(120, 2000)
        || boundaryName != QStringLiteral("1")) failures++;
    if (view.singleImagePointToBigImagePoint(QPoint(120, 100), QStringLiteral("missing")) != QPoint(-1, -1)) failures++;
    view.bigImagePointToSingleImagePoint(bottomBig + QPoint(0, 1), &boundaryName);
    if (!boundaryName.isEmpty()) failures++;
    std::cout << "roundtrip failures=" << failures << " / 990\n";
    hn2d3dPixBaseWidget line;
    QVector<pixImagePoint> points;
    points << pixImagePoint{QStringLiteral("10"), QPoint(100, 1000)}
           << pixImagePoint{QStringLiteral("100"), QPoint(100, 1000)}
           << pixImagePoint{QStringLiteral("10"), QPoint(300, 1000)};
    if (qAbs(line.calculateLineDiseaseBeginMile(points) - 11.0) > 1e-9
        || qAbs(line.calculateLineDiseaseEndMile(points) - 101.0) > 1e-9
        || qAbs(line.calculateLineDiseaseCenterMile(points) - 56.0) > 1e-9)
    { failures++; std::cout << "FAIL line: returning polyline excludes intermediate mileage\n"; }
    points.clear();
    points << pixImagePoint{QStringLiteral("10"), QPoint(100, 120)}
           << pixImagePoint{QStringLiteral("12"), QPoint(100, 1880)};
    double length = line.caculateLineDiseaseLenth(points, WIDGET_2D);
    if (qAbs(length - 0.24) > 1e-9) failures++;
    double begin = line.calculateLineDiseaseBeginMile(points);
    double end = line.calculateLineDiseaseEndMile(points);
    // 反向采集的帧在校准方向拼接时，跨缝仍取连续里程。
    line.m_bRoadYForward = true;
    line.m_isVMirrored = true;
    // 绘制端传入的是显示坐标；图块内容翻转不能改变显示接缝的里程。
    if (qAbs(line.caculateLineDiseaseLenth(points, WIDGET_2D) - length) > 1e-9)
    { failures++; std::cout << "FAIL line: vertical mirror changes cross-frame line length\n"; }
    if (qAbs(line.calculateLineDiseaseBeginMile(points) - begin) > 1e-9
        || qAbs(line.calculateLineDiseaseEndMile(points) - end) > 1e-9)
    { failures++; std::cout << "FAIL line: vertical mirror changes saved mileage\n"; }
    for (int adjacent = 0; adjacent <= line.m_pixHeight; adjacent += 20)
    {
        points[0].pixPoint.setY(adjacent);
        points[1].pixPoint.setY(line.m_pixHeight - adjacent);
        if (qAbs(line.caculateLineDiseaseLenth(points, WIDGET_2D) - 2.0 * adjacent * 0.001) > 1e-9) failures++;
    }
    // 反向绘制、横向线和空输入均保留正确的范围语义。
    line.m_bRoadYForward = false;
    line.m_isVMirrored = false;
    points.clear();
    points << pixImagePoint{QStringLiteral("100"), QPoint(100, 1000)}
           << pixImagePoint{QStringLiteral("10"), QPoint(100, 1000)};
    if (qAbs(line.calculateLineDiseaseBeginMile(points) - 11.0) > 1e-9
        || qAbs(line.calculateLineDiseaseEndMile(points) - 101.0) > 1e-9) failures++;
    points.last().pixName = points.first().pixName;
    points.last().pixPoint.setX(500);
    if (line.calculateLineDiseaseBeginMile(points) != line.calculateLineDiseaseEndMile(points)
        || line.caculateLineDiseaseLenth(points, WIDGET_2D) <= 0.0) failures++;
    points.clear();
    if (line.calculateLineDiseaseBeginMile(points) != 0.0 || line.calculateLineDiseaseEndMile(points) != 0.0) failures++;
    if (failures != 0) return 1;
    std::cout << "PASS: 990 coordinate roundtrips, arbitrary scroll fraction, image boundaries, returning polyline, vertical mirror and cross-frame line length\n";
    return 0;
}
