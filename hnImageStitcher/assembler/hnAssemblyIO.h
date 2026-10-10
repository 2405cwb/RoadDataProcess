#ifndef HNASSEMBLYIO_H
#define HNASSEMBLYIO_H

#include "hnImageAssembler.h"
#include <QImage>
#include <QMap>
#include <QFile>
#include <QStringList>

// 分段目录中的帧号会从零重新开始，内部配对必须同时使用分段号和帧号。
struct hnAssemblyFrameKey
{
    hnAssemblyFrameKey(qint64 nSegmentValue = -1, qint64 nNumberValue = -1)
        : nSegment(nSegmentValue), nNumber(nNumberValue) {}
    bool operator<(const hnAssemblyFrameKey &other) const
    {
        return nSegment < other.nSegment ||
            (nSegment == other.nSegment && nNumber < other.nNumber);
    }
    bool operator==(const hnAssemblyFrameKey &other) const
    {
        return nSegment == other.nSegment && nNumber == other.nNumber;
    }
    qint64 nSegment;
    qint64 nNumber;
};

// 内部结构不跨 DLL 边界；同一分段内重复帧号保留错误状态。
struct hnAssemblyFrame
{
    hnAssemblyFrame();
    QString qstrNumber;
    QString qstrTime;
    QString qstrPath;
    QString qstrRelativeDirectory;
    bool bDuplicate;
};

struct hnAssemblyProject
{
    hnAssemblyProject();
    QString qstrPath;
    QString qstrOutput;
    QString qstrError;
    QStringList warnings;
    QMap<hnAssemblyFrameKey, hnAssemblyFrame> leftFrames;
    QMap<hnAssemblyFrameKey, hnAssemblyFrame> rightFrames;
    QList<hnAssemblyFrameKey> frameNumbers;
    QMap<qint64, qint64> lastNumberBySegment;
    QMap<QString, QString> inputSnapshot;
    // 本次编码与原子写入成功后的文件元数据，不重新读取图像内容。
    QMap<QString, QString> completedOutputs;
    hnAssemblyPerformance performance;
    int nRecovery;
    QString qstrResidual;
    int nDiff;
    int nRightStart;
    bool bFromBackup;
};

struct hnAssemblyWriteResult
{
    hnAssemblyWriteResult();
    bool bSuccess;
    QString qstrOutputPath;
    QString qstrOutputMetadata;
    QString qstrError;
    hnAssemblyPerformance performance;
};

class hnAssemblyIO
{
public:
    bool nextRightFrameKey(const hnAssemblyProject &project, const hnAssemblyFrameKey &key,
        hnAssemblyFrameKey *next) const;
    bool reuseImage(const hnAssemblyProject &project, const hnAssemblyFrameKey &key,
        hnAssemblyWriteResult *output, bool *blackFilled) const;
    QStringList findProjects(const QString &qstrDirectory) const;
    hnAssemblyProject inspectProject(const QString &qstrDirectory, bool captureSnapshot = false, bool fromBackup = false) const;
    bool readGray(const QString &qstrPath, QImage *pImage, QString *pError, hnAssemblyPerformance *performance = 0) const;
    hnAssemblyWriteResult writeImage(QImage image, QString qstrPath, int nQuality, bool collectPerformance = true) const;

private:
    bool readSettings(const QString &qstrPath, int *pDiff, int *pRightStart,
                      QString *pError) const;
    QMap<hnAssemblyFrameKey, hnAssemblyFrame> findFrames(const QString &qstrCamera,
                                                        QStringList *pWarnings) const;
};

#endif
