#include "hnImageAssembler.h"
#include "hnAssemblyTiming.h"
#include <QCoreApplication>
#include <QJsonObject>
#include <QThread>
#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#endif

hnAssemblyPerformance::hnAssemblyPerformance()
    : bEnabled(true), bReplaceOriginal(true), bCpuAvailable(false), bMemoryAvailable(false),
      nWriterThreads(8), nJpegQuality(95), nLogicalProcessors(qMax(1, QThread::idealThreadCount())),
      nCompleted(0), nResumed(0), nSkipped(0), nPeakPending(0), nDecodedImages(0), nReadCalls(0),
      nRightCacheHits(0), nWriterJobs(0), nValidatedImages(0), nReadBytes(0), nWrittenBytes(0),
      nValidationReadBytes(0), nAssembledBytes(0), nWallNs(0), nScanNs(0), nRecoveryNs(0),
      nPipelineNs(0), nSourceReadNs(0), nSourceDecodeNs(0), nGrayConvertNs(0), nAssembleNs(0),
      nWriterTaskNs(0), nEncodeNs(0), nFileWriteNs(0), nCommitNs(0), nQueueWaitNs(0),
      nValidationNs(0), nValidationReadNs(0), nValidationDecodeNs(0), nReplaceNs(0),
      nCleanupNs(0), nProcessCpuNs(0), nProcessPeakWorkingSetBytes(0)
{
}

void hnAssemblyPerformance::add(const hnAssemblyPerformance &other)
{
    nCompleted += other.nCompleted;
    nResumed += other.nResumed;
    nSkipped += other.nSkipped;
    nPeakPending = qMax(nPeakPending, other.nPeakPending);
    nDecodedImages += other.nDecodedImages;
    nReadCalls += other.nReadCalls;
    nRightCacheHits += other.nRightCacheHits;
    nWriterJobs += other.nWriterJobs;
    nValidatedImages += other.nValidatedImages;
    nReadBytes += other.nReadBytes;
    nWrittenBytes += other.nWrittenBytes;
    nValidationReadBytes += other.nValidationReadBytes;
    nAssembledBytes += other.nAssembledBytes;
    nScanNs += other.nScanNs;
    nRecoveryNs += other.nRecoveryNs;
    nPipelineNs += other.nPipelineNs;
    nSourceReadNs += other.nSourceReadNs;
    nSourceDecodeNs += other.nSourceDecodeNs;
    nGrayConvertNs += other.nGrayConvertNs;
    nAssembleNs += other.nAssembleNs;
    nWriterTaskNs += other.nWriterTaskNs;
    nEncodeNs += other.nEncodeNs;
    nFileWriteNs += other.nFileWriteNs;
    nCommitNs += other.nCommitNs;
    nQueueWaitNs += other.nQueueWaitNs;
    nValidationNs += other.nValidationNs;
    nValidationReadNs += other.nValidationReadNs;
    nValidationDecodeNs += other.nValidationDecodeNs;
    nReplaceNs += other.nReplaceNs;
    nCleanupNs += other.nCleanupNs;
}

QJsonObject hnAssemblyPerformance::toJson() const
{
    QJsonObject json;
    json.insert(QStringLiteral("schemaVersion"), 1);
    json.insert(QStringLiteral("enabled"), bEnabled);
    json.insert(QStringLiteral("project"), qstrProject);
    json.insert(QStringLiteral("executable"), QCoreApplication::applicationFilePath());
    json.insert(QStringLiteral("qtVersion"), QString::fromLatin1(qVersion()));
#ifdef _MSC_VER
    json.insert(QStringLiteral("msvcVersion"), _MSC_VER);
#endif
    json.insert(QStringLiteral("build"), QString::fromLatin1(__DATE__ " " __TIME__));
    json.insert(QStringLiteral("writerThreads"), nWriterThreads);
    json.insert(QStringLiteral("jpegQuality"), nJpegQuality);
    json.insert(QStringLiteral("replaceOriginal"), bReplaceOriginal);
    json.insert(QStringLiteral("logicalProcessors"), nLogicalProcessors);
    json.insert(QStringLiteral("completed"), nCompleted);
    json.insert(QStringLiteral("resumed"), nResumed);
    json.insert(QStringLiteral("skipped"), nSkipped);
    json.insert(QStringLiteral("peakPendingOutputs"), nPeakPending);
    json.insert(QStringLiteral("sourceDecodeCalls"), static_cast<double>(nReadCalls));
    json.insert(QStringLiteral("decodedImages"), static_cast<double>(nDecodedImages));
    json.insert(QStringLiteral("rightCacheHits"), static_cast<double>(nRightCacheHits));
    json.insert(QStringLiteral("writerJobs"), static_cast<double>(nWriterJobs));
    json.insert(QStringLiteral("validatedImages"), static_cast<double>(nValidatedImages));
    json.insert(QStringLiteral("sourceLogicalReadBytes"), static_cast<double>(nReadBytes));
    json.insert(QStringLiteral("logicalWrittenBytes"), static_cast<double>(nWrittenBytes));
    json.insert(QStringLiteral("validationLogicalReadBytes"), static_cast<double>(nValidationReadBytes));
    json.insert(QStringLiteral("assembledGrayBytes"), static_cast<double>(nAssembledBytes));
    json.insert(QStringLiteral("wallMs"), nWallNs / 1000000.0);
    json.insert(QStringLiteral("scanMs"), nScanNs / 1000000.0);
    json.insert(QStringLiteral("recoveryMs"), nRecoveryNs / 1000000.0);
    json.insert(QStringLiteral("pipelineMs"), nPipelineNs / 1000000.0);
    json.insert(QStringLiteral("sourceFileReadMs"), nSourceReadNs / 1000000.0);
    json.insert(QStringLiteral("sourceDecodeOtherMs"), nSourceDecodeNs / 1000000.0);
    json.insert(QStringLiteral("grayConversionMs"), nGrayConvertNs / 1000000.0);
    json.insert(QStringLiteral("assembleMs"), nAssembleNs / 1000000.0);
    json.insert(QStringLiteral("writerTaskSumMs"), nWriterTaskNs / 1000000.0);
    json.insert(QStringLiteral("encodeOtherSumMs"), nEncodeNs / 1000000.0);
    json.insert(QStringLiteral("fileWriteSumMs"), nFileWriteNs / 1000000.0);
    json.insert(QStringLiteral("commitSumMs"), nCommitNs / 1000000.0);
    json.insert(QStringLiteral("queueWaitMs"), nQueueWaitNs / 1000000.0);
    json.insert(QStringLiteral("validationMs"), nValidationNs / 1000000.0);
    json.insert(QStringLiteral("validationFileReadMs"), nValidationReadNs / 1000000.0);
    json.insert(QStringLiteral("validationDecodeOtherMs"), nValidationDecodeNs / 1000000.0);
    json.insert(QStringLiteral("replaceAndRollbackMs"), nReplaceNs / 1000000.0);
    json.insert(QStringLiteral("cleanupMs"), nCleanupNs / 1000000.0);
    qint64 coordinator = nSourceReadNs + nSourceDecodeNs + nGrayConvertNs + nAssembleNs + nQueueWaitNs;
    json.insert(QStringLiteral("otherPipelineMs"), qMax<qint64>(0, nPipelineNs - coordinator) / 1000000.0);
    json.insert(QStringLiteral("overallPairsPerSecond"), nWallNs > 0 ? nCompleted * 1000000000.0 / nWallNs : 0.0);
    json.insert(QStringLiteral("pipelinePairsPerSecond"), nPipelineNs > 0 ? nCompleted * 1000000000.0 / nPipelineNs : 0.0);
    json.insert(QStringLiteral("cpuAvailable"), bCpuAvailable);
    json.insert(QStringLiteral("processCpuMs"), nProcessCpuNs / 1000000.0);
    json.insert(QStringLiteral("averageCpuPercentOfMachine"), bCpuAvailable && nWallNs > 0
        ? nProcessCpuNs * 100.0 / nWallNs / nLogicalProcessors : 0.0);
    json.insert(QStringLiteral("averageBusyCpuCores"), bCpuAvailable && nWallNs > 0 ? nProcessCpuNs * 1.0 / nWallNs : 0.0);
    json.insert(QStringLiteral("memoryAvailable"), bMemoryAvailable);
    json.insert(QStringLiteral("processLifetimePeakWorkingSetBytes"), static_cast<double>(nProcessPeakWorkingSetBytes));
    json.insert(QStringLiteral("measurementNotes"), QStringLiteral(
        "各项目/阶段为实际经过时间；writer *SumMs 为并行任务累计时间，不可与 pipelineMs 相加。"
        "读写为 Qt 文件接口逻辑字节和调用耗时，包含系统缓存，不代表磁盘物理 I/O。"
        "解码/编码 OtherMs 为相应调用经过时间减已测文件调用时间，包含调度等待，不是纯 CPU 时间。"
        "commitSumMs 包含刷新及改名，可能与 fileWriteSumMs 部分重叠。"
        "进程 CPU 包含其他线程，内存峰值自进程启动起累计；关闭替换时校验和清理阶段为零。"));
    return json;
}

QString hnAssemblyPerformance::summary() const
{
    if (!bEnabled)
    {
        return QStringLiteral("性能统计已关闭");
    }
    QString label = qstrProject.isEmpty() ? QStringLiteral("任务") : qstrProject;
    return QStringLiteral("性能[%1]：实际 %2 秒，%3 对/秒；扫描 %4，恢复 %5，拼接流水线 %6，校验 %7，替换/回滚 %8，清理 %9 秒\n")
        .arg(label).arg(nWallNs / 1e9, 0, 'f', 3).arg(nWallNs > 0 ? nCompleted * 1e9 / nWallNs : 0.0, 0, 'f', 2)
        .arg(nScanNs / 1e9, 0, 'f', 3).arg(nRecoveryNs / 1e9, 0, 'f', 3).arg(nPipelineNs / 1e9, 0, 'f', 3)
        .arg(nValidationNs / 1e9, 0, 'f', 3).arg(nReplaceNs / 1e9, 0, 'f', 3).arg(nCleanupNs / 1e9, 0, 'f', 3)
        + QStringLiteral("源读文件 %1，解码其余 %2，灰度转换 %3，内存拼接 %4，队列等待 %5 秒；"
          "编码其余累计 %6，写文件累计 %7，提交累计 %8 秒（并行累计不能相加为总耗时）\n")
        .arg(nSourceReadNs / 1e9, 0, 'f', 3).arg(nSourceDecodeNs / 1e9, 0, 'f', 3)
        .arg(nGrayConvertNs / 1e9, 0, 'f', 3).arg(nAssembleNs / 1e9, 0, 'f', 3).arg(nQueueWaitNs / 1e9, 0, 'f', 3)
        .arg(nEncodeNs / 1e9, 0, 'f', 3).arg(nFileWriteNs / 1e9, 0, 'f', 3).arg(nCommitNs / 1e9, 0, 'f', 3)
        + QStringLiteral("逻辑读取 %1 MB，写入 %2 MB，校验读取 %3 MB；解码 %4 张，右图缓存命中 %5，"
          "待写峰值 %6；线程 %7，JPEG质量 %8")
        .arg(nReadBytes / 1e6, 0, 'f', 2).arg(nWrittenBytes / 1e6, 0, 'f', 2).arg(nValidationReadBytes / 1e6, 0, 'f', 2)
        .arg(nDecodedImages).arg(nRightCacheHits).arg(nPeakPending).arg(nWriterThreads).arg(nJpegQuality);
}

qint64 hnAssemblySystemTiming::processCpuNs(bool *available) const
{
    *available = false;
#ifdef Q_OS_WIN
    FILETIME created, exited, kernel, user;
    if (GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user))
    {
        ULARGE_INTEGER kernelValue, userValue;
        kernelValue.LowPart = kernel.dwLowDateTime;
        kernelValue.HighPart = kernel.dwHighDateTime;
        userValue.LowPart = user.dwLowDateTime;
        userValue.HighPart = user.dwHighDateTime;
        *available = true;
        return static_cast<qint64>(kernelValue.QuadPart + userValue.QuadPart) * 100;
    }
#endif
    return 0;
}

qint64 hnAssemblySystemTiming::processPeakWorkingSetBytes(bool *available) const
{
    *available = false;
#ifdef Q_OS_WIN
    typedef BOOL (WINAPI *hnMemoryQuery)(HANDLE, PPROCESS_MEMORY_COUNTERS, DWORD);
    HMODULE module = GetModuleHandleW(L"kernel32.dll");
    hnMemoryQuery query = reinterpret_cast<hnMemoryQuery>(GetProcAddress(module, "K32GetProcessMemoryInfo"));
    PROCESS_MEMORY_COUNTERS counters = {};
    counters.cb = sizeof(counters);
    if (query && query(GetCurrentProcess(), &counters, sizeof(counters)))
    {
        *available = true;
        return static_cast<qint64>(counters.PeakWorkingSetSize);
    }
#endif
    return 0;
}
