#include "hnLineImportRepair.h"
#include "../hnCommon/hnRoadTypeDef.h"
#include "../hnProject/hnLineCameraConfig.h"
#include <QDateTime>
#include <QDirIterator>
#include <QImageReader>
#include <QRegularExpression>
#include <QSaveFile>

namespace
{
    // 仅在本次确认的采集规格下推断景观间距，绝不借用路面编码器的起点。
    const int nTriggerStep = 10000;
    const int nStreetMeters = 6;

    QByteArray readBytes(const QString& qstrPath)
    {
        // 保留原始字节，包括 BOM、行尾和未参与校核的参数。
        QFile file(qstrPath);
        if (!file.open(QIODevice::ReadOnly)) return QByteArray();
        const QByteArray data = file.readAll();
        return file.error() == QFile::NoError ? data : QByteArray();
    }

    bool writeBytes(const QString& qstrPath, const QByteArray& data)
    {
        // 同目录原子替换，写失败不覆盖原件。
        QSaveFile file(qstrPath);
        return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
    }

    QString field(QString& qstrText, const QString& qstrKey, const QString& qstrNew = QString())
    {
        // 只替换唯一键的值，重复或缺失时拒绝猜测。
        QRegularExpression re(QStringLiteral("(?m)^%1[ \\t]*[：:=][ \\t]*([^\\r\\n]+)").arg(qstrKey));
        auto matches = re.globalMatch(qstrText);
        if (!matches.hasNext()) return QString();
        const auto match = matches.next();
        if (matches.hasNext()) return QString();
        if (!qstrNew.isNull()) qstrText.replace(match.capturedStart(1), match.capturedLength(1), qstrNew);
        return match.captured(1).trimmed();
    }

    QString stake(double dMeters)
    {
        // 先按毫米取整再拆分，避免千米进位产生负尾数。
        const qint64 nMm = qRound64(dMeters * 1000);
        return QStringLiteral("K%1+%2.%3").arg(nMm / 1000000, 4, 10, QChar('0'))
            .arg(nMm / 1000 % 1000, 3, 10, QChar('0')).arg(nMm % 1000, 3, 10, QChar('0'));
    }

    int roadFrames(const QString& qstrRoot, const QSize& size, bool bVerify)
    {
        // 按千张分目录核对连续编号与每张图像头，不将缺帧折算为短里程。
        QDir camera(qstrRoot + "/RoadImg/Camera0");
        int nCount = 0;
        const QStringList groups = camera.entryList(QStringList("Image_*"), QDir::Dirs, QDir::Name);
        for (const QString& qstrGroup : groups)
        {
            if (qstrGroup != QStringLiteral("Image_%1").arg(nCount / 1000, 4, 10, QChar('0')) || nCount % 1000) return 0;
            QDir group(camera.filePath(qstrGroup));
            const QStringList files = group.entryList(QStringList("*.jpg"), QDir::Files, QDir::Name);
            if (files.isEmpty() || files.size() > 1000) return 0;
            for (const QString& qstrName : files)
            {
                if (!qstrName.startsWith(QStringLiteral("%1_").arg(nCount % 1000, 3, 10, QChar('0')))) return 0;
                if (bVerify && QImageReader(group.filePath(qstrName)).size() != size) return 0;
                nCount++;
            }
        }
        return nCount;
    }

    int triggerCount(const QString& qstrFile, bool bStreet)
    {
        // 景观重复上报同一序号；路面按十进制计数，允许一个脉冲量化误差。
        QFile file(qstrFile);
        if (!file.open(QIODevice::ReadOnly)) return 0;
        int nCount = 0;
        qint64 nLast = 0;
        while (!file.atEnd())
        {
            const auto fields = file.readLine().trimmed().split(',');
            if (fields.size() < 6) return 0;
            bool bOk = false;
            if (bStreet)
            {
                const int nId = fields[1].toInt(&bOk, 16);
                if (!bOk || nId < nCount || nId > nCount + 1) return 0;
                if (!nId) continue;
                const qint64 nPulse = fields[3].toLongLong(&bOk, 16);
                if (!bOk || (nCount && nPulse - nLast != (nId - nCount) * nTriggerStep)) return 0;
                nLast = nPulse;
                nCount = nId;
            }
            else
            {
                const qint64 nPulse = fields[5].toLongLong(&bOk);
                if (!bOk || (nCount && qAbs(nPulse - nLast - 4000) > 1)) return 0;
                nLast = nPulse;
                nCount++;
            }
        }
        return nCount;
    }

    int streetCount(const QString& qstrRoot, double dLength)
    {
        // 两路分别验证脉冲、张数及覆盖范围，帧号从零开始。
        QDirIterator it(qstrRoot + "/Camera0", QStringList("*.jpg"), QDir::Files, QDirIterator::Subdirectories);
        int nCount = 0;
        while (it.hasNext())
        {
            it.next();
            nCount++;
        }
        if (nCount < 10 || qAbs(nCount * nStreetMeters - dLength) > dLength * 0.05) return 0;
        const int nTriggers = triggerCount(qstrRoot + "/SYN/trigger.txt", true);
        return nTriggers > 0 && qAbs(nTriggers + 1 - nCount) <= 1 ? nCount : 0;
    }

    struct hnRepairPlan
    {
        QString qstrRoot;
        QString qstrBackup;
        QString qstrSummary;
        QMap<QString, QByteArray> original;
        QMap<QString, QByteArray> updated;
        double dStart;
        double dEnd;
        double dLength;
        int nIndex;
        QString qstrDatabase;

        bool prepare(const hnCommon::hnProjectDataInfo& project, QString& qstrError)
        {
            // 面阵、三维和未确认采集规格的设备走原流程，不根据 RoadDis 判错。
            const auto& info = project.proSetInfo;
            if (info.nWorkType != hnCommon::PROJECT_2D_TYPE) return false;
            qstrRoot = QDir::cleanPath(QString::fromLocal8Bit(project.strProjectPath));
            if (!hnPro::hnLineCameraConfig::isLineCameraProject(qstrRoot)) return false;
            const auto camera = hnPro::hnLineCameraConfig::load(qstrRoot);
            if (!camera.cameraConfigValid || camera.imageHeight != 4000 || qAbs(camera.mmPerPixelHeight - 0.6) > 0.000001) return false;
            const QString qstrInfo = QStringLiteral("ProjectInfo.txt");
            const QString qstrIni = QStringLiteral("工程信息.ini");
            const QString qstrSetting = QStringLiteral("Setting.ini");
            const QString qstrDmi = QStringLiteral("Dmi2Mile.txt");
            const QString qstrCali = QStringLiteral("MileStoneCaliInfo.txt");
            for (const QString& qstrName : {qstrInfo, qstrIni, qstrSetting, qstrDmi, qstrCali})
            {
                original[qstrName] = readBytes(qstrRoot + "/" + qstrName);
            }
            QString qstrConfig = QString::fromUtf8(original[qstrSetting]);
            if (field(qstrConfig, "DeviceNo") != "IRM-2017") return false;
            QString qstrText = QString::fromUtf8(original[qstrInfo]);
            const QString qstrTotal = QStringLiteral("工程总里程数");
            const QString qstrBegin = QStringLiteral("工程起点桩号");
            const QString qstrFinish = QStringLiteral("工程终点道路标识桩号");
            const bool bMalformed = field(qstrText, qstrTotal).contains("+-");
            const QString qstrName = QFileInfo(qstrRoot).fileName();
            const QSize size(camera.imageWidth, camera.imageHeight);
            const int nCount = roadFrames(qstrRoot, size, false);
            if (!nCount)
            {
                if (bMalformed) qstrError = qstrName + QStringLiteral("：请检查路面图片编号和尺寸。");
                return false;
            }
            dLength = qRound64(nCount * camera.imageLengthMeters() * 1000) / 1000.0;
            const double dTolerance = camera.imageLengthMeters() + 0.001;
            const bool bSpan = qAbs((info.dEndMile - info.dBegMile) * info.nLineType - dLength) > dTolerance;
            const int nLeft = field(qstrConfig, "StreetDis").toInt();
            const int nRight = field(qstrConfig, "StreetDis2").toInt();
            const bool bStreet = nLeft != nStreetMeters || nRight != nStreetMeters;
            const QStringList values = QString::fromUtf8(original[qstrDmi]).simplified().split(' ');
            bool bNumbers = values.size() == 4;
            for (const QString& qstrValue : values)
            {
                bool bOk = false;
                const double dValue = qstrValue.toDouble(&bOk);
                if (!bOk || !qIsFinite(dValue)) bNumbers = false;
            }
            const bool bDmi = bNumbers && qAbs(values[2].toDouble() - values[0].toDouble() - dLength) > dTolerance;
            const bool bConflict = bNumbers && (qAbs(values[1].toDouble() - info.dBegMile) > 0.001
                || qAbs(values[3].toDouble() - info.dEndMile) > 0.001);
            if (!bMalformed && !bSpan && int(bConflict) + int(bDmi) + int(bStreet) < 2) return false;

            // 原始双点标定须一致；不覆盖人工多点、损坏记录或无法验证的采集方向。
            const int nRoadTriggers = triggerCount(qstrRoot + "/RoadImg/SYN/trigger.txt", false);
            const int nLeftCount = streetCount(qstrRoot + "/StreetImg", dLength);
            const int nRightCount = streetCount(qstrRoot + "/StreetImg2", dLength);
            if (!nLeftCount || !nRightCount || qAbs(nRoadTriggers - nCount) > 1 || roadFrames(qstrRoot, size, true) != nCount)
            {
                if (bMalformed) qstrError = qstrName + QStringLiteral("：影像与触发记录不匹配，请人工校核。");
                return false;
            }
            if (!bNumbers || values[2].toDouble() <= values[0].toDouble() || original[qstrCali].simplified() != original[qstrDmi].simplified()
                || !QRegularExpression("^K[0-9]+\\+[0-9]{3}(\\.[0-9]+)?$").match(field(qstrText, qstrBegin)).hasMatch()
                || info.dBegMile < 0 || !qIsFinite(info.dBegMile) || qAbs(info.nLineType) != 1)
            {
                qstrError = qstrName + QStringLiteral("：请核对起点、方向及人工标定，未自动修复。");
                return false;
            }

            // 下行不足以覆盖全程时，以终点零反推起点，不能将线路压缩到原起点。
            dStart = info.nLineType < 0 ? qMax(info.dBegMile, dLength) : info.dBegMile;
            dEnd = dStart + info.nLineType * dLength;
            const QString qstrDistance = QString::number(dLength, 'f', 3);
            const QString qstrStart = QString::number(dStart, 'f', 3);
            const QString qstrEnd = QString::number(dEnd, 'f', 3);
            const QByteArray bom = QByteArray::fromHex("efbbbf");
            QString qstrMeta = QString::fromUtf8(original[qstrIni]);
            if (field(qstrText, qstrBegin, stake(dStart)).isEmpty() || field(qstrText, qstrFinish, stake(dEnd)).isEmpty()
                || field(qstrText, qstrTotal, stake(dLength)).isEmpty()
                || field(qstrMeta, QStringLiteral("起始里程"), qstrStart).isEmpty()
                || field(qstrMeta, QStringLiteral("结束里程"), qstrEnd).isEmpty()
                || field(qstrConfig, "StreetDis", QString::number(nStreetMeters)).isEmpty()
                || field(qstrConfig, "StreetDis2", QString::number(nStreetMeters)).isEmpty())
            {
                qstrError = qstrName + QStringLiteral("：工程字段缺失或重复。");
                return false;
            }
            updated[qstrInfo] = qstrText.toUtf8();
            updated[qstrIni] = qstrMeta.toUtf8();
            updated[qstrSetting] = qstrConfig.toUtf8();
            for (const QString& qstrFile : {qstrDmi, qstrCali})
            {
                const QString qstrNl = original[qstrFile].contains("\r\n") ? "\r\n" : "\n";
                updated[qstrFile] = ("0 " + qstrStart + qstrNl + qstrDistance + " " + qstrEnd + qstrNl).toUtf8();
            }
            for (auto it = updated.begin(); it != updated.end(); it++)
            {
                const QByteArray data = original[it.key()];
                if (QString::fromUtf8(data).contains(QChar::ReplacementCharacter))
                {
                    qstrError = qstrName + QStringLiteral("：无法安全识别文件编码。");
                    return false;
                }
                if (data.startsWith(bom) && !it.value().startsWith(bom)) it.value().prepend(bom);
                if (!data.endsWith('\n') && it.value().endsWith('\n')) it.value().chop(it.value().endsWith("\r\n") ? 2 : 1);
            }
            // 仅处理本工程内唯一的标准数据库，绝不递归移走其他成果。
            const QString qstrResults = qstrRoot + QStringLiteral("/成果数据");
            QDirIterator it(qstrResults, QStringList(QStringLiteral("成果.db")), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
            if (it.hasNext())
            {
                qstrDatabase = it.next();
                if (it.hasNext() || QFileInfo(qstrResults).isSymLink() || QFileInfo(qstrDatabase).isSymLink()
                    || QFileInfo(QFileInfo(qstrDatabase).absolutePath()).isSymLink()
                    || !QFileInfo(qstrDatabase).canonicalFilePath().startsWith(QFileInfo(qstrResults).canonicalFilePath() + "/"))
                {
                    qstrError = qstrName + QStringLiteral("：无法确定唯一的工程成果库。");
                    return false;
                }
            }
            qstrSummary = QStringLiteral("%1\n桩号 %2 → %3 改为 %4 → %5；长度 %6 m；景观 %7/%8 → 6/6 m")
                .arg(qstrName).arg(info.dBegMile).arg(info.dEndMile).arg(dStart).arg(dEnd).arg(dLength).arg(nLeft).arg(nRight);
            if (nCount != nRoadTriggers) qstrSummary += QStringLiteral("；路面 %1 张、触发 %2 条").arg(nCount).arg(nRoadTriggers);
            if (nLeftCount != nRightCount) qstrSummary += QStringLiteral("；景观 %1/%2 张").arg(nLeftCount).arg(nRightCount);
            return true;
        }

        bool apply(QString& qstrError)
        {
            // 原始库保留一份完整备份。数据库有未合并日志时不能只移动主文件。
            const QString qstrDbBackup = QStringLiteral("/成果.db.bak");
            if (!qstrDatabase.isEmpty() && (QFileInfo::exists(qstrDatabase + "-wal")
                || QFileInfo::exists(qstrDatabase + "-shm") || QFileInfo::exists(qstrDatabase + "-journal")))
            {
                qstrError = QStringLiteral("成果库尚未关闭：") + qstrDatabase;
                return false;
            }
            qstrBackup = qstrRoot + QStringLiteral("/里程修复备份_") + QDateTime::currentDateTime().toString("yyyyMMddhhmmsszzz");
            qstrError = QStringLiteral("修复失败，请检查目录权限和文件占用：") + qstrRoot;
            if (!QDir().mkdir(qstrBackup)) return false;
            for (auto it = original.constBegin(); it != original.constEnd(); it++)
            {
                const QString qstrPath = qstrRoot + "/" + it.key();
                const QString qstrCopy = qstrBackup + "/" + it.key() + ".bak";
                if (readBytes(qstrPath) != it.value() || !writeBytes(qstrCopy, it.value()) || readBytes(qstrCopy) != it.value()) return false;
            }
            const QString qstrLog = qstrBackup + QStringLiteral("/修复记录.txt");
            const QString qstrRecord = QDateTime::currentDateTime().toString(Qt::ISODate) + "\n" + qstrSummary
                + QStringLiteral("\n路面：2.4 m/张；原成果库：") + (qstrDatabase.isEmpty() ? QStringLiteral("无") : qstrDatabase) + "\n";
            if (!writeBytes(qstrLog, (qstrRecord + QStringLiteral("准备修复\n")).toUtf8())) return false;
            // 同卷重命名一次完成原库备份与移出，原路径交给正常导入流程重建。
            if (!qstrDatabase.isEmpty() && !QDir().rename(qstrDatabase, qstrBackup + qstrDbBackup)) return false;
            QStringList written;
            for (auto it = updated.constBegin(); it != updated.constEnd(); it++)
            {
                const QString qstrPath = qstrRoot + "/" + it.key();
                if (writeBytes(qstrPath, it.value()))
                {
                    written.append(it.key());
                    if (readBytes(qstrPath) == it.value())
                    {
                        if (written.size() < updated.size() || writeBytes(qstrLog, (qstrRecord + QStringLiteral("参数修复完成，原库已移出或不存在，待导入重建。\n")).toUtf8())) continue;
                    }
                }
                // 任意一项失败就还原本工程已写入的内容及原成果目录。
                bool bRestored = true;
                for (const QString& qstrName : written)
                {
                    if (!writeBytes(qstrRoot + "/" + qstrName, original[qstrName])) bRestored = false;
                }
                if (!qstrDatabase.isEmpty() && !QDir().rename(qstrBackup + qstrDbBackup, qstrDatabase)) bRestored = false;
                if (!bRestored) qstrError += QStringLiteral("\n请从备份恢复：") + qstrBackup;
                return false;
            }
            qstrError.clear();
            return true;
        }
    };
}

bool hnLineImportRepair::check(std::vector<hnCommon::hnProjectDataInfo>& projects, QString& qstrError) const
{
    // 先完成整批采集校核，确认符合修复条件后再备份、更新并继续导入。
    qstrError.clear();
    QVector<hnRepairPlan> plans;
    for (int i = 0; i < int(projects.size()); i++)
    {
        hnRepairPlan plan = {};
        plan.nIndex = i;
        if (plan.prepare(projects[i], qstrError))
        {
            plans.append(plan);
        }
        if (!qstrError.isEmpty()) return false;
    }
    for (hnRepairPlan& plan : plans)
    {
        if (!plan.apply(qstrError)) return false;
        // 同步本轮导入已读取的参数和标定，不覆盖用户所选绘制模式。
        auto& project = projects[plan.nIndex];
        auto& info = project.proSetInfo;
        info.dBegMile = plan.dStart;
        info.dEndMile = plan.dEnd;
        info.dLength = info.dEndEnclMile = plan.dLength;
        info.dBegEnclMile = 0;
        project.vecMilePile.clear();
        for (int i = 0; i < 2; i++)
        {
            hnCommon::hnMilePile pile = {};
            pile.nID = i;
            pile.dEnclMile = i ? plan.dLength : 0;
            pile.dTrueMile = i ? plan.dEnd : plan.dStart;
            project.vecMilePile.push_back(pile);
        }
    }
    return true;
}
