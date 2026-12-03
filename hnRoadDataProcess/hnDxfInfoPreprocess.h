#pragma once
#include <QObject>
#include <QStringList>
#include <QVector>
#include "xlsxdocument.h"
#include "hnOutputXR.h"

struct hnDxfReportInfo
{
    QString path, standard, mode, surface, error;
    QStringList materials;
    double begin, end, width;
    bool smallFrame;
    hnDxfReportInfo() : begin(0), end(0), width(0), smallFrame(false) {}
    bool valid() const { return error.isEmpty(); }
};

// 校验和导出共用同一报表解释规则，不依赖文件名。
class hnDxfInfoPreprocess : public QObject
{
    Q_OBJECT
public:
    explicit hnDxfInfoPreprocess(QObject* parent = NULL);
    bool inspectReport(const QString& path, hnDxfReportInfo& info);
    bool parseMileage(const QString& text, double& value) const;
    int preprocess(bool provincial, const QStringList& files, double begin, double end,
        const QString& output, double width, int direction);
    QString lastError() const { return m_error; }
    int writtenFiles() const { return m_writtenFiles; }
    QMap<QString, int> materialCounts() const { return m_materialCounts; }
    QMap<QString, QString> materialDirectories() const { return m_materialDirectories; }
signals:
    void stageChanged(const QString& text);
private:
    bool readDiseases(const QStringList& files, const QVector<double>& reportWidths, double width, bool smallFrame,
        std::vector<Disease_C>& diseases);
    int materialType(const QString& material) const;
    QString materialError(QXlsx::Document& doc, int row, const QString& fallback) const;
    QString m_error;
    int m_writtenFiles;
    QMap<QString, int> m_materialCounts;
    QMap<QString, QString> m_materialDirectories;
};
