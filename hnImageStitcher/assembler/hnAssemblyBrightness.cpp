#include "hnAssemblyBrightness.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QtMath>
#include <QCryptographicHash>
#include <opencv2/core.hpp>

namespace
{
bool writeSettings(const QString &path, const QJsonObject &object, QString *error)
{
    if (QFileInfo(path).isSymLink())
    {
        *error = QStringLiteral("亮度配置不能是链接文件：%1").arg(path);
        return false;
    }
    QSaveFile file(path);
    QByteArray bytes = QJsonDocument(object).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
    {
        *error = QStringLiteral("无法保存亮度配置：%1，%2").arg(path, file.errorString());
        return false;
    }
    return true;
}
}

bool hnAssemblyBrightness::isValid() const
{
    return qIsFinite(leftGain) && qIsFinite(rightGain) && leftGain >= 0.25 && leftGain <= 3.0 && rightGain >= 0.25 && rightGain <= 3.0;
}
bool hnAssemblyBrightness::isDefault() const
{
    return leftGain == 1.0 && rightGain == 1.0;
}
QJsonObject hnAssemblyBrightness::toJson() const
{
    QJsonObject object;
    object.insert(QStringLiteral("version"), 1);
    object.insert(QStringLiteral("leftGain"), leftGain);
    object.insert(QStringLiteral("rightGain"), rightGain);
    return object;
}
bool hnAssemblyBrightness::load(const QString &project, QString *error)
{
    QString path = QDir(project).filePath(QStringLiteral("ImageStitching.json"));
    if (!QFileInfo::exists(path)) { *this = hnAssemblyBrightness(); return true; }
    QFile file(path);
    QJsonParseError parse;
    if (!file.open(QIODevice::ReadOnly)) { *error = file.errorString(); return false; }
    QJsonObject object = QJsonDocument::fromJson(file.readAll(), &parse).object();
    hnAssemblyBrightness value(object.value(QStringLiteral("leftGain")).toDouble(-1), object.value(QStringLiteral("rightGain")).toDouble(-1));
    if (parse.error != QJsonParseError::NoError || object.value(QStringLiteral("version")).toInt() != 1 || !value.isValid())
    {
        *error = QStringLiteral("工程亮度配置无效：%1").arg(path);
        return false;
    }
    *this = value;
    return true;
}
bool hnAssemblyBrightness::save(const QString &project, QString *error) const
{
    if (!isValid()) { *error = QStringLiteral("亮度系数超出有效范围"); return false; }
    return writeSettings(QDir(project).filePath(QStringLiteral("ImageStitching.json")), toJson(), error);
}
QImage hnAssemblyBrightness::adjust(const QImage &image, double gain) const
{
    if (image.isNull() || !qIsFinite(gain) || gain < 0.25 || gain > 3.0) return QImage();
    QImage gray = image.convertToFormat(QImage::Format_Grayscale8);
    if (gain == 1.0) return gray;
    QImage output(gray.size(), QImage::Format_Grayscale8);
    if (output.isNull()) return output;
    output.fill(0);
    cv::Mat source(gray.height(), gray.width(), CV_8UC1, const_cast<uchar *>(gray.constBits()), gray.bytesPerLine());
    cv::Mat target(output.height(), output.width(), CV_8UC1, output.bits(), output.bytesPerLine());
    try { source.convertTo(target, CV_8U, gain); }
    catch (const cv::Exception &) { return QImage(); }
    return output;
}
bool hnAssemblyBrightness::beginRender(const QString &project, bool *canResume, QString *error) const
{
    QString path = QDir(project).filePath(QStringLiteral(".image-assembly-render.json"));
    *canResume = isDefault() && !QFileInfo::exists(path);
    if (*canResume) return true;
    QFile file(path);
    if (file.open(QIODevice::ReadOnly))
    {
        QJsonObject old = QJsonDocument::fromJson(file.readAll()).object();
        *canResume = old.value(QStringLiteral("complete")).toBool() && old.value(QStringLiteral("leftGain")).toDouble(-1) == leftGain && old.value(QStringLiteral("rightGain")).toDouble(-1) == rightGain;
        file.close();
    }
    // 先标记未完成，崩溃或取消后不得误用不同亮度的旧输出。
    QJsonObject object = toJson();
    object.insert(QStringLiteral("complete"), false);
    return writeSettings(path, object, error);
}
bool hnAssemblyBrightness::finishRender(const QString &project, QString *error) const
{
    if (isDefault() && !QFileInfo::exists(QDir(project).filePath(QStringLiteral(".image-assembly-render.json")))) return true;
    QJsonObject object = toJson();
    object.insert(QStringLiteral("complete"), true);
    return writeSettings(QDir(project).filePath(QStringLiteral(".image-assembly-render.json")), object, error);
}

bool hnAssemblyBrightness::outputMatches(const QString &project, const QString &relative,
    const QString &metadata, const QString &profile, bool allowLegacy) const
{
    QString name = QString::fromLatin1(QCryptographicHash::hash(relative.toUtf8(), QCryptographicHash::Sha256).toHex()) + QStringLiteral(".json");
    QString path = QDir(project).filePath(QStringLiteral(".image-assembly-ready/") + name);
    if (!QFileInfo::exists(path)) return allowLegacy;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonObject record = QJsonDocument::fromJson(file.readAll()).object();
    return record.value(QStringLiteral("version")).toInt() == 1 &&
        record.value(QStringLiteral("leftGain")).toDouble(-1) == leftGain &&
        record.value(QStringLiteral("rightGain")).toDouble(-1) == rightGain &&
        record.value(QStringLiteral("relative")).toString() == relative &&
        record.value(QStringLiteral("metadata")).toString() == metadata &&
        record.value(QStringLiteral("profile")).toString() == profile;
}

bool hnAssemblyBrightness::recordOutput(const QString &project, const QString &relative,
    const QString &metadata, const QString &profile, QString *error) const
{
    // 默认亮度的旧流程仍可按 JPEG 尺寸续作；调整亮度后逐张记录原子提交成功的文件。
    if (isDefault() && !QFileInfo::exists(QDir(project).filePath(QStringLiteral(".image-assembly-render.json")))) return true;
    QString directory = QDir(project).filePath(QStringLiteral(".image-assembly-ready"));
    if (QFileInfo(directory).isSymLink() || !QDir().mkpath(directory))
    {
        *error = QStringLiteral("无法创建安全的断点记录目录：%1").arg(directory);
        return false;
    }
    QString name = QString::fromLatin1(QCryptographicHash::hash(relative.toUtf8(), QCryptographicHash::Sha256).toHex()) + QStringLiteral(".json");
    QJsonObject record = toJson();
    record.insert(QStringLiteral("relative"), relative);
    record.insert(QStringLiteral("metadata"), metadata);
    record.insert(QStringLiteral("profile"), profile);
    return writeSettings(QDir(directory).filePath(name), record, error);
}
