#ifndef HNASSEMBLYREPORT_H
#define HNASSEMBLYREPORT_H

#include "hnImageAssembler.h"
#include <QJsonObject>

// Demo 报告持久化；SDK 调用方直接读取结果结构，不产生额外文件。
class hnAssemblyReport
{
public:
    QJsonObject toJson(const hnAssemblyResult &result) const;
    QString savePerformance(const hnAssemblyResult &result, QString *error) const;
};

#endif
