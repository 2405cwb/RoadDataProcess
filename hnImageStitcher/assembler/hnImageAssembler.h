#ifndef HNIMAGEASSEMBLER_H
#define HNIMAGEASSEMBLER_H

#include <QObject>
#include <QImage>
#include <QAtomicInt>
#include <QMetaType>
#include <QStringList>
#include <QList>
#include <QJsonObject>
#include "hnAssemblyBrightness.h"
class QElapsedTimer;

#if defined(IMAGEASSEMBLER_STATIC)
#define HN_ASSEMBLER_API
#elif defined(IMAGEASSEMBLER_LIBRARY)
#define HN_ASSEMBLER_API Q_DECL_EXPORT
#else
#define HN_ASSEMBLER_API Q_DECL_IMPORT
#endif

// 时间使用纳秒累计；并行写入任务的累计时间不能当作任务实际总耗时。
struct HN_ASSEMBLER_API hnAssemblyPerformance
{
    hnAssemblyPerformance();
    void add(const hnAssemblyPerformance &other);
    QJsonObject toJson() const;
    QString summary() const;
    QString qstrProject;
    bool bEnabled;
    bool bReplaceOriginal;
    bool bCpuAvailable;
    bool bMemoryAvailable;
    int nWriterThreads;
    int nJpegQuality;
    int nLogicalProcessors;
    int nCompleted;
    int nResumed;
    int nSkipped;
    int nPeakPending;
    qint64 nDecodedImages;
    qint64 nReadCalls;
    qint64 nRightCacheHits;
    qint64 nWriterJobs;
    qint64 nValidatedImages;
    qint64 nReadBytes;
    qint64 nWrittenBytes;
    qint64 nValidationReadBytes;
    qint64 nAssembledBytes;
    qint64 nWallNs;
    qint64 nScanNs;
    qint64 nRecoveryNs;
    qint64 nPipelineNs;
    qint64 nSourceReadNs;
    qint64 nSourceDecodeNs;
    qint64 nGrayConvertNs;
    qint64 nAssembleNs;
    qint64 nWriterTaskNs;
    qint64 nEncodeNs;
    qint64 nFileWriteNs;
    qint64 nCommitNs;
    qint64 nQueueWaitNs;
    qint64 nValidationNs;
    qint64 nValidationReadNs;
    qint64 nValidationDecodeNs;
    qint64 nReplaceNs;
    qint64 nCleanupNs;
    qint64 nProcessCpuNs;
    qint64 nProcessPeakWorkingSetBytes;
};

// 任务入口为项目目录或包含多个项目的父目录；默认八个并行 JPEG 写入任务。
struct HN_ASSEMBLER_API hnAssemblyOptions
{
    hnAssemblyOptions();
    QString qstrInputDirectory;
    int nJpegQuality;
    int nWriterThreads;
    // true：图片就绪后备份原始目录并安装拼接结果；false：仅输出 AssemblingImg。
    bool bReplaceOriginal;
    // 默认记录性能指标；关闭可用于测量统计本身的开销。
    bool bCollectPerformance;
    // 默认复用当前已存在、JPEG 文件头尺寸符合要求的拼接图片。
    bool bResume;
    bool bPreview;
    bool bRebuild;
    QMap<QString, hnAssemblyBrightness> projectBrightness;
};

struct HN_ASSEMBLER_API hnAssemblyProgress
{
    hnAssemblyProgress();
    QString qstrProject;
    QString qstrStage;
    QString qstrCurrentFile;
    // 当前阶段的条目进度；总数为 0 时显示正在处理的动态进度。
    int nStageDone;
    int nStageTotal;
    int nProjectIndex;
    int nProjectCount;
    int nProjectDone;
    int nProjectTotal;
    int nOverallDone;
    int nOverallTotal;
    int nCompleted;
    int nResumed;
    int nSkipped;
    int nBlackFilled;
    qint64 nElapsedMs;
};

struct HN_ASSEMBLER_API hnAssemblyResult
{
    hnAssemblyResult();
    int nTotal;
    int nCompleted;
    int nResumed;
    int nSkipped;
    int nBlackFilled;
    int nFailedProjects;
    int nReplacedProjects;
    int nReplaceFailedProjects;
    int nCleanupPendingProjects;
    bool bCanceled;
    qint64 nElapsedMs;
    QStringList outputDirectories;
    QStringList messages;
    QStringList residualDirectories;
    hnAssemblyPerformance performance;
    QList<hnAssemblyPerformance> projectPerformance;
};

Q_DECLARE_METATYPE(hnAssemblyProgress)
Q_DECLARE_METATYPE(hnAssemblyResult)

// Qt 5.8 / MSVC2015：调用方与 DLL 必须保持相同位数、编译器和 Debug/Release 配置。
class HN_ASSEMBLER_API hnImageAssembler : public QObject
{
    Q_OBJECT
public:
    explicit hnImageAssembler(QObject *pParent = 0);

    // 同步执行；界面应在工作线程调用。一个实例同一时刻只允许一个 run()。
    // 取消标志保持到 resetCancel()，避免刚启动任务时的取消请求丢失。
    hnAssemblyResult run(const hnAssemblyOptions &options);
    void requestCancel();
    void resetCancel();

    // 纯内存拼接，行号采用 QImage 的左上原点。无下一帧时右上区域填黑。
    // 此接口便于其他程序复用，也用于验证 JPEG 压缩前的像素完全一致性。
    // 只有成功时才赋值 pOutput，允许输出复用某个输入 QImage 变量。
    bool assemble(const QImage &left, const QImage &right, const QImage &nextRight,
                  int nDiff, int nRightStart, QImage *pOutput, bool *pBlackFilled,
                  QString *pError) const;

    // HHmmssSSS 平均值；按跨午夜的较短时间间隔计算，半毫秒向后取整。
    bool averageTime(const QString &qstrLeft, const QString &qstrRight,
                     QString *pAverage) const;

signals:
    void imageReady(const QImage &image, const QString &caption);
    void progressChanged(const hnAssemblyProgress &progress);
    void message(const QString &qstrMessage);

private:
    void publishPreview(const QString &path, const QString &caption, QElapsedTimer *timer, bool force);
    void recordMessage(hnAssemblyResult *pResult, const QString &qstrMessage);
    void finishProjectPerformance(hnAssemblyResult *result, hnAssemblyPerformance *performance, qint64 wallNs);
    void finishTaskPerformance(hnAssemblyResult *result, qint64 wallNs, qint64 cpuStartNs);
    QAtomicInt m_nCanceled;
};

#endif
