#ifndef HNASSEMBLYBRIGHTNESS_H
#define HNASSEMBLYBRIGHTNESS_H
#include <QImage>
#include <QJsonObject>
#include <QMap>

struct hnAssemblyBrightness
{
    hnAssemblyBrightness(double left = 1.0, double right = 1.0) : leftGain(left), rightGain(right) {}
    double leftGain;
    double rightGain;
    bool isValid() const;
    bool isDefault() const;
    QJsonObject toJson() const;
    bool load(const QString &project, QString *error);
    bool save(const QString &project, QString *error) const;
    // 不修改原图，避免右相机缓存被重复调亮。
    QImage adjust(const QImage &image, double gain) const;
    bool beginRender(const QString &project, bool *canResume, QString *error) const;
    bool finishRender(const QString &project, QString *error) const;
    bool outputMatches(const QString &project, const QString &relative, const QString &metadata,
        const QString &profile, bool allowLegacy) const;
    bool recordOutput(const QString &project, const QString &relative, const QString &metadata,
        const QString &profile, QString *error) const;
};
#endif
