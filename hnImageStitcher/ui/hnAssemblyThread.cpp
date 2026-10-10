#include "hnAssemblyThread.h"
#include <QCoreApplication>
#include <exception>

hnAssemblyThread::hnAssemblyThread(const hnAssemblyOptions &options, QObject *pParent)
    : QThread(pParent), m_options(options), m_result(), m_assembler()
{
    m_assembler.moveToThread(this);
    connect(&m_assembler, &hnImageAssembler::imageReady, this, &hnAssemblyThread::imageReady, Qt::DirectConnection);
    connect(&m_assembler, &hnImageAssembler::progressChanged, this, &hnAssemblyThread::progressChanged, Qt::DirectConnection);
    connect(&m_assembler, &hnImageAssembler::message, this, &hnAssemblyThread::message, Qt::DirectConnection);
}

hnAssemblyResult hnAssemblyThread::result() const
{
    // 调用方仅在 finished 信号后取值，此时没有写结果的线程。
    return m_result;
}

void hnAssemblyThread::cancel()
{
    m_assembler.requestCancel();
}

void hnAssemblyThread::run()
{
    // 未预期异常也必须回到界面线程报告，不能让后台异常终止整个进程。
    try
    {
        m_result = m_assembler.run(m_options);
    }
    catch (const std::exception &error)
    {
        m_result.nFailedProjects++;
        m_result.messages.append(QStringLiteral("处理异常：%1").arg(QString::fromLocal8Bit(error.what())));
        emit message(m_result.messages.last());
    }
    catch (...)
    {
        m_result.nFailedProjects++;
        m_result.messages.append(QStringLiteral("处理异常，任务已停止"));
        emit message(m_result.messages.last());
    }
    m_assembler.moveToThread(QCoreApplication::instance()->thread());
}
