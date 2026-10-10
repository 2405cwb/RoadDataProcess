#ifndef HNASSEMBLYTIMING_H
#define HNASSEMBLYTIMING_H

#include <QElapsedTimer>
#include <QFile>
#include <QSaveFile>

// 只累计 Qt 文件接口调用的时间和字节，不声称测到了磁盘物理读写。
class hnAssemblyMeasuredFile : public QFile
{
public:
    hnAssemblyMeasuredFile(const QString &path, bool enabled)
        : QFile(path), nReadNs(0), nReadBytes(0), m_bEnabled(enabled)
    {
    }
    qint64 nReadNs;
    qint64 nReadBytes;
protected:
    qint64 readData(char *data, qint64 length) override
    {
        if (!m_bEnabled)
        {
            return QFile::readData(data, length);
        }
        QElapsedTimer timer;
        timer.start();
        qint64 result = QFile::readData(data, length);
        nReadNs += timer.nsecsElapsed();
        if (result > 0)
        {
            nReadBytes += result;
        }
        return result;
    }
private:
    bool m_bEnabled;
};

class hnAssemblyMeasuredSaveFile : public QSaveFile
{
public:
    hnAssemblyMeasuredSaveFile(const QString &path, bool enabled)
        : QSaveFile(path), nWriteNs(0), nWriteBytes(0), m_bEnabled(enabled)
    {
    }
    qint64 nWriteNs;
    qint64 nWriteBytes;
protected:
    qint64 writeData(const char *data, qint64 length) override
    {
        if (!m_bEnabled)
        {
            return QSaveFile::writeData(data, length);
        }
        QElapsedTimer timer;
        timer.start();
        qint64 result = QSaveFile::writeData(data, length);
        nWriteNs += timer.nsecsElapsed();
        if (result > 0)
        {
            nWriteBytes += result;
        }
        return result;
    }
private:
    bool m_bEnabled;
};

// 外部计数器随作用域退出更新，失败/取消路径也记录耗时。
class hnAssemblyElapsedScope
{
public:
    explicit hnAssemblyElapsedScope(qint64 *target) : m_pTarget(target)
    {
        if (m_pTarget)
        {
            m_timer.start();
        }
    }
    ~hnAssemblyElapsedScope()
    {
        finish();
    }
    void finish()
    {
        if (m_pTarget)
        {
            *m_pTarget += m_timer.nsecsElapsed();
            m_pTarget = 0;
        }
    }
private:
    Q_DISABLE_COPY(hnAssemblyElapsedScope)
    qint64 *m_pTarget;
    QElapsedTimer m_timer;
};

class hnAssemblySystemTiming
{
public:
    qint64 processCpuNs(bool *available) const;
    qint64 processPeakWorkingSetBytes(bool *available) const;
};

#endif
