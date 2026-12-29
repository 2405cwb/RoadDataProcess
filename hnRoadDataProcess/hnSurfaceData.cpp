#include "hnSurfaceData.h"
#include "../3rd/snappy/include/snappy-c.h"
#include <QImageReader>
#include <QRegion>
#include <algorithm>
#include <cmath>

namespace
{
    const int nWidth = 2560;
    const int nLines = 4000;
    const int nCodes = 960;
    const int nBytes = nWidth * nLines * sizeof(quint16);
}

hnSurfaceReader::hnSurfaceReader() : m_blocks(8), m_photos(10)
{
}

bool hnSurfaceReader::loadCalibration(const QString& qstrRoot)
{
    // 只接受与现有 2560 列压缩采集格式一致的数据，避免按错误步长解释其它设备。
    if (m_qstrRoot == qstrRoot && !m_z.isEmpty()) return true;
    m_blocks.clear();
    m_photos.clear();
    m_qstrRoot.clear();
    QDir dir(qstrRoot);
    QSettings config(dir.filePath(QStringLiteral("Config.ini")), QSettings::IniFormat);
    const int nStep = config.value(QStringLiteral("Syn/TrigDMI")).toInt();
    if (config.value(QStringLiteral("Camera/WidthX")).toInt() != nWidth ||
        config.value(QStringLiteral("Camera/IsCompress")).toInt() != 1 ||
        config.value(QStringLiteral("Camera/DataFormat")).toInt() != 1 ||
        nStep * config.value(QStringLiteral("Syn/TrigDMIUnit")).toInt() != 2) return false;

    QFile x(dir.filePath(QStringLiteral("Mat_X.cal")));
    QFile z(dir.filePath(QStringLiteral("Mat_Z.cal")));
    const int nSize = nWidth * nCodes * sizeof(double);
    if (!x.open(QIODevice::ReadOnly) || !z.open(QIODevice::ReadOnly) || x.size() != nSize || z.size() != nSize) return false;
    m_x = x.readAll();
    m_z = z.readAll();
    if (m_x.size() != nSize || m_z.size() != nSize) return false;
    m_qstrRoot = qstrRoot;
    return true;
}

const QByteArray* hnSurfaceReader::block(int nIndex)
{
    // 每组 1000 个文件，按编号查找而不是按文件列表下标，缺块不能错用下一块。
    if (m_blocks.contains(nIndex)) return m_blocks.object(nIndex);
    QDir dir(m_qstrRoot + QStringLiteral("/Image_%1").arg(nIndex / 1000, 4, 10, QLatin1Char('0')));
    QString qstrPattern = QStringLiteral("*_%1.dat").arg(nIndex % 1000, 3, 10, QLatin1Char('0'));
    QStringList names = dir.entryList(QStringList(qstrPattern), QDir::Files);
    if (names.size() != 1) return nullptr;
    QFile file(dir.filePath(names.first()));
    if (!file.open(QIODevice::ReadOnly) || file.size() > nBytes * 2) return nullptr;
    QByteArray compressed = file.readAll();
    size_t size = 0;
    // 采集包可能附带行时间戳，只按前 4000 行读取点数据。
    if (snappy_uncompressed_length(compressed.constData(), compressed.size(), &size) != SNAPPY_OK ||
        size < nBytes || size > nBytes + 1024 * 1024) return nullptr;
    QByteArray raw(int(size), Qt::Uninitialized);
    if (snappy_uncompress(compressed.constData(), compressed.size(), raw.data(), &size) != SNAPPY_OK) return nullptr;
    m_blocks.insert(nIndex, new QByteArray(raw));
    return m_blocks.object(nIndex);
}

const QImage* hnSurfaceReader::photo(const QString& qstrPath)
{
    // 只在纹理模式解码对应二维帧，限制解码缓存体积。
    if (qstrPath.isEmpty()) return nullptr;
    if (!m_photos.contains(qstrPath))
    {
        QImageReader reader(qstrPath);
        reader.setScaledSize(QSize(1024, 640));
        QImage image = reader.read().convertToFormat(QImage::Format_RGB32);
        if (image.isNull()) return nullptr;
        m_photos.insert(qstrPath, new QImage(image));
    }
    return m_photos.object(qstrPath);
}

hnSurfaceSample hnSurfaceScan::sample(int nRow, int nColumn) const
{
    // 按绝对行号跨越 DAT 接缝，缺测保持空值。
    hnSurfaceSample result;
    if (nRow < 0 || nRow >= lines || nColumn < 0 || nColumn >= nWidth) return result;
    const int nGlobal = start + nRow;
    auto it = blocks.constFind(nGlobal / nLines);
    if (it == blocks.constEnd() || it.value().size() < nBytes) return result;
    const quint16* pRaw = reinterpret_cast<const quint16*>(it.value().constData());
    const quint16 nValue = pRaw[(nGlobal % nLines) * nWidth + nColumn];
    const int nCode = nValue & 1023;
    if (!nCode || nCode >= nCodes) return result;
    const int nIndex = nCode * nWidth + nColumn;
    result.x = reinterpret_cast<const double*>(xTable.constData())[nIndex];
    result.z = -reinterpret_cast<const double*>(zTable.constData())[nIndex];
    result.intensity = (nValue >> 10) << 2;
    result.valid = qIsFinite(result.x) && qIsFinite(result.z) && result.z < 0;
    return result;
}

QString hnSurfaceScan::measure(const QVector<QPolygon>& outlines, double width) const
{
    // 合并相交框，按行取病害外两侧各 16 列的中位高程作为局部弦线端点。
    QRegion region;
    for (const auto& polygon : outlines) region |= QRegion(polygon);
    if (region.isEmpty()) return QString();
    if (!QRect(16,start,2528,lines).contains(region.boundingRect()))
        return QStringLiteral("病害范围或参考边界不完整");
    double area = 0, volume = 0, maximum = 0, rise = 0;
    int count = 0, valid = 0;
    double cell = width / nWidth * 0.002;
    for (const QRect& rect : region.rects())
    {
        count += rect.width() * rect.height();
        for (int y = rect.top(); y <= rect.bottom(); y++)
        {
            double z[2] = {};
            bool usable = true;
            for (int side = 0; side < 2; side++)
            {
                double samples[16];
                int size = 0;
                for (int j = 1; j <= 16; j++)
                {
                    int col = side ? rect.right()+j : rect.left()-j;
                    if (region.contains(QPoint(col,y))) continue;
                    auto s = sample(y-start,col);
                    if (s.valid) samples[size++] = s.z;
                }
                if (size < 8)
                {
                    usable = false;
                    break;
                }
                std::sort(samples,samples+size);
                z[side] = samples[size/2];
            }
            if (!usable) continue;
            for (int x = rect.left(); x <= rect.right(); x++)
            {
                auto s = sample(y-start,x);
                if (!s.valid) continue;
                double ref = z[0] + (z[1]-z[0])*(x-rect.left()+8.5)/(rect.width()+16.0);
                double depth = ref - s.z;
                maximum = qMax(maximum,depth);
                rise = qMax(rise,-depth);
                area += cell;
                volume += cell*qMax(0.0,depth);
                valid++;
            }
        }
    }
    // 不对缺测区域外推体积；低覆盖率拒绝输出估值。
    if (!valid || valid < count*0.9) return QStringLiteral("病害有效覆盖不足 90%");
    return QStringLiteral("弦线估算  有效 %1 m²  凹 %2 mm  凸 %3 mm  平均凹深 %4 mm  凹量 %5 L")
        .arg(area,0,'f',3).arg(maximum,0,'f',1).arg(rise,0,'f',1).arg(volume/area,0,'f',1).arg(volume,0,'f',2);
}

hnSurfaceMesh hnSurfaceReader::read(const hnSurfaceRequest& request)
{
    hnSurfaceMesh mesh;
    if (!loadCalibration(request.root))
    {
        mesh.error = QStringLiteral("缺少标定文件或扫描格式不支持");
        return mesh;
    }
    // 与 single2dXToSingle3dX 保持相同的居中取整边界；高程和强度仍展示完整扫描宽度。
    const int nSpan = int(nWidth * (request.width2d / request.width3d));
    const int nLeft = int(0.5 * (request.width3d - request.width2d) / (request.width3d / nWidth));
    // 首尾块可能只包含一行，先完整绑定原始块，避免显示抽稀漏掉断面数据。
    const int nStart = qRound((request.center - request.length * 0.5) * 500);
    mesh.scan.lines = request.length * 500;
    for (int i = nStart / nLines; i <= (nStart + mesh.scan.lines - 1) / nLines; i++)
    {
        const auto* pBlock = block(i);
        if (!pBlock)
        {
            mesh.error = QStringLiteral("扫描块 %1 缺失或损坏").arg(i);
            return mesh;
        }
        mesh.scan.blocks.insert(i, *pBlock);
    }
    // QByteArray 隐式共享只读块，切换窗口后旧断面不引用已淘汰的缓存指针。
    mesh.scan.start = nStart;
    mesh.scan.xTable = m_x;
    mesh.scan.zTable = m_z;
    mesh.outlines = request.outlines;
    if (request.fine && !request.linear && !request.outlines.isEmpty())
    {
        mesh.estimate = mesh.scan.measure(request.outlines, request.width3d);
    }
    mesh.columns = request.fine ? 768 : 192;
    mesh.rows = request.fine ? 1600 : 400;
    mesh.vertices.resize(mesh.columns * mesh.rows);
    const double* pX = reinterpret_cast<const double*>(m_x.constData());
    const double* pZ = reinterpret_cast<const double*>(m_z.constData());
    int nLastBlock = -1;
    int nLastPhoto = -1;
    const quint16* pRaw = nullptr;
    const QImage* pPhoto = nullptr;
    int nValidRows = 0;
    for (int r = 0; r < mesh.rows; r++)
    {
        // 同一窗口可跨越两个 DAT；按绝对扫描行定位，不在边界重复或跳行。
        const int nRow = nStart + (2 * r + 1) * mesh.scan.lines / (2 * mesh.rows);
        const int nBlock = nRow / nLines;
        if (nBlock != nLastBlock)
        {
            pRaw = reinterpret_cast<const quint16*>(mesh.scan.blocks.constFind(nBlock).value().constData());
            nLastBlock = nBlock;
        }
        const quint16* pLine = pRaw + (nRow % nLines) * nWidth;
        int nPhotoY = 0;
        if (request.texture && request.frameLength > 0 && nSpan > 0)
        {
            // 由三维采集距离回到二维原图；原始行方向与用户临时翻转浏览相互独立。
            const double dFrame = ((nRow + 0.5) / 500.0 + request.diff) / request.frameLength;
            const int nFrame = int(std::floor(dFrame));
            if (nFrame != nLastPhoto)
            {
                pPhoto = photo(request.photos.value(nFrame));
                nLastPhoto = nFrame;
            }
            if (pPhoto)
            {
                nPhotoY = int((dFrame - nFrame) * pPhoto->height());
                if (!request.forward) nPhotoY = pPhoto->height() - 1 - nPhotoY;
            }
        }
        if (request.texture && !pPhoto) mesh.missingTexture = true;

        hnSurfaceVertex* pRow = mesh.vertices.data() + r * mesh.columns;
        double dX = 0, dZ = 0, dXX = 0, dXZ = 0;
        int nCount = 0;
        for (int c = 0; c < mesh.columns; c++)
        {
            const int nCol = (2 * c + 1) * nWidth / (2 * mesh.columns);
            // 邻域中值过滤飞点，零标定、无回波和越界编码不参与拟合。
            float heights[9];
            int nSamples = 0;
            int nIntensity = 0;
            double dPosition = 0;
            const int nRadius = request.fine ? 1 : 4;
            for (int dy = -nRadius; dy <= nRadius; dy += nRadius)
            {
                if (nRow % nLines + dy < 0 || nRow % nLines + dy >= nLines) continue;
                for (int dx = -nRadius; dx <= nRadius; dx += nRadius)
                {
                    const int nCode = pLine[dy * nWidth + nCol + dx] & 1023;
                    if (!nCode || nCode >= nCodes) continue;
                    const int k = nCode * nWidth + nCol + dx;
                    if (!qIsFinite(pZ[k]) || !qIsFinite(pX[k]) || pZ[k] <= 0) continue;
                    heights[nSamples++] = float(-pZ[k]);
                    dPosition += pX[k];
                    nIntensity += pLine[dy * nWidth + nCol + dx] >> 10;
                }
            }
            hnSurfaceVertex& v = pRow[c];
            v = hnSurfaceVertex();
            if (nSamples < 3) continue;
            std::sort(heights, heights + nSamples);
            v.valid = 1;
            v.x = float(dPosition / nSamples * 0.001);
            v.y = float((nRow + 0.5 - nStart) * 0.002 - request.length * 0.5);
            v.height = heights[nSamples / 2];
            v.intensity = qMin(1.f, float(std::sqrt(double(nIntensity) / nSamples) * 0.14));
            v.red = v.green = v.blue = v.intensity;
            if (pPhoto && nCol >= nLeft && nCol < nLeft + nSpan)
            {
                const int nPhotoX = (nCol - nLeft) * pPhoto->width() / nSpan;
                const QRgb pixel = pPhoto->pixel(nPhotoX, nPhotoY);
                v.red = qRed(pixel) / 255.f;
                v.green = qGreen(pixel) / 255.f;
                v.blue = qBlue(pixel) / 255.f;
            }
            dX += v.x;
            dZ += v.height;
            dXX += v.x * v.x;
            dXZ += v.x * v.height;
            nCount++;
        }
        // 每行独立扣除横坡与车体升沉，仅改变可视化的相对高程。
        const double dDen = nCount * dXX - dX * dX;
        if (nCount < mesh.columns / 4 || dDen < 1e-6)
        {
            for (int c = 0; c < mesh.columns; c++) pRow[c].valid = 0;
            continue;
        }
        nValidRows++;
        const double dSlope = (nCount * dXZ - dX * dZ) / dDen;
        for (int c = 0; c < mesh.columns; c++)
        {
            hnSurfaceVertex& v = pRow[c];
            if (v.valid) v.height -= float(dSlope * v.x + (dZ - dSlope * dX) / nCount);
        }
    }
    if (!nValidRows)
    {
        mesh.error = QStringLiteral("当前路段无有效高程");
        return mesh;
    }
    // 去除孤立的激光飞点。只平滑预览网格，不修改采集值，不跨越缺测区域补点。
    const int nRadius = request.fine ? 3 : 1;
    QVector<float> filtered(mesh.vertices.size());
    for (int nPass = 0; nPass < 2; nPass++)
    {
        for (int r = 0; r < mesh.rows; r++)
        {
            for (int c = 0; c < mesh.columns; c++)
            {
                const int k = r * mesh.columns + c;
                hnSurfaceVertex& v = mesh.vertices[k];
                if (!v.valid) continue;
                float samples[7];
                int n = 0;
                for (int i = -nRadius; i <= nRadius; i++)
                {
                    int x = c, y = r;
                    if (nPass == 0) x += i;
                    else y += i;
                    if (x < 0 || y < 0 || x >= mesh.columns || y >= mesh.rows) continue;
                    const int j = y * mesh.columns + x;
                    if (!mesh.vertices.at(j).valid) continue;
                    samples[n++] = nPass == 0 ? mesh.vertices.at(j).height : filtered.at(j);
                }
                std::sort(samples, samples + n);
                if (!nPass) filtered[k] = samples[n / 2];
                else v.height = samples[n / 2];
            }
        }
    }
    return mesh;
}
