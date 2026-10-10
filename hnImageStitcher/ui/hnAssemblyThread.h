#ifndef HNASSEMBLYTHREAD_H
#define HNASSEMBLYTHREAD_H

#include <QThread>
#include "hnImageAssembler.h"

// 线程结束后再读取结果和销毁，避免窗口关闭时出现 QThread 仍在运行的问题。
class hnAssemblyThread : public QThread
{
    Q_OBJECT
public:
    explicit hnAssemblyThread(const hnAssemblyOptions &options, QObject *pParent = 0);
    hnAssemblyResult result() const;
    void cancel();

signals:
    void imageReady(const QImage &image, const QString &caption);
    void progressChanged(const hnAssemblyProgress &progress);
    void message(const QString &qstrMessage);

protected:
    void run() Q_DECL_OVERRIDE;

private:
    hnAssemblyOptions m_options;
    hnAssemblyResult m_result;
    hnImageAssembler m_assembler;
};

#endif
