#pragma once
#include <QtCore>
#include <QImage>

// 主线程拍下当前工程参数；工作线程不持有工程或视图对象。
struct hnSurfaceRequest
{
    QString root;
    QStringList photos;
    double center = 0;
    double diff = 0;
    double frameLength = 0;
    double width2d = 0;
    double width3d = 0;
    int frames = 0;
    bool forward = false;
    bool flipX = false;
    bool flipY = false;
    bool fine = false;
    bool texture = false;

    // 比较同一显示窗口，预览和精细网格可共享目标，不比较采样级别。
    bool sameWindow(const hnSurfaceRequest& other) const
    {
        return root == other.root && center == other.center && diff == other.diff &&
            frameLength == other.frameLength && width2d == other.width2d && width3d == other.width3d &&
            flipX == other.flipX && flipY == other.flipY && forward == other.forward &&
            texture == other.texture && frames == other.frames && photos == other.photos;
    }
};

struct hnSurfaceVertex
{
    float x, y, height, intensity;
    float red, green, blue, valid;
};

// 原始行列直接查标定表，不经过预览抽样、平滑或高程放大。
struct hnSurfaceSample
{
    double x = 0;
    double z = 0;
    int intensity = 0;
    bool valid = false;
};

struct hnSurfaceScan
{
    int start = 0;
    QMap<int, QByteArray> blocks;
    QByteArray xTable;
    QByteArray zTable;
    // 输入窗口内行号与原始列号，返回传感器局部坐标（毫米）。
    hnSurfaceSample sample(int nRow, int nColumn) const;
};

struct hnSurfaceMesh
{
    hnSurfaceScan scan;
    QVector<hnSurfaceVertex> vertices;
    int columns = 0;
    int rows = 0;
    QString error;
    bool missingTexture = false;
};

// 每个面板仅允许一个读取任务，保留相邻扫描块及缩略图。
class hnSurfaceReader
{
public:
    hnSurfaceReader();
    // 读取以三维编码器距离（米）为中心的 8 米网格，失败时返回 error。
    hnSurfaceMesh read(const hnSurfaceRequest& request);

private:
    bool loadCalibration(const QString& qstrRoot);
    const QByteArray* block(int nIndex);
    const QImage* photo(const QString& qstrPath);
    QString m_qstrRoot;
    QByteArray m_x;
    QByteArray m_z;
    QCache<int, QByteArray> m_blocks;
    QCache<QString, QImage> m_photos;
};
