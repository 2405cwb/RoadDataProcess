#include <QCoreApplication>
#include <QDir>
#include <QTextStream>
#include <QFile>
#include "../../hnRoadDataProcess/hnSimpleProjectRoadSamples.h"
#include "../../hnRoadDataProcess/hnSimpleProjectExportPaths.h"

int main(int argc, char** argv)
{
    QCoreApplication application(argc, argv);
    const QString root = QString::fromLocal8Bit(argv[1]);
    const QString source = QDir(root).filePath(QStringLiteral("source/projectA"));
    const QString child = QDir(source).filePath(QStringLiteral("child"));
    const QString independent = QDir(root).filePath(QStringLiteral("output"));
    QDir().mkpath(child);
    QDir().mkpath(independent);
    QDir().mkpath(source + QStringLiteral("-other"));
    hnSimpleProjectExportPaths paths;
    QString error;
    QStringList invalid;
    invalid << QFileInfo(source).absolutePath() << source << child
        << source.toUpper() << source + QStringLiteral("/child/..")
        << QDir(root).filePath(QStringLiteral("alias"));
    int checks = 0;
    for (int index = 0; index < invalid.size(); ++index)
    {
        if (paths.validate(QStringList() << source, invalid.at(index), error) || error.isEmpty())
        {
            QTextStream(stderr) << "Conflict accepted:" << invalid.at(index) << " source=" << paths.normalizedPath(source) << " output=" << paths.normalizedPath(invalid.at(index)) << "\n";
            return 1;
        }
        ++checks;
    }
    if (!paths.validate(QStringList() << source, independent, error) || !error.isEmpty() ||
        !paths.validate(QStringList() << source, source + QStringLiteral("-other"), error))
    {
        QTextStream(stderr) << "Independent output rejected:" << error;
        QTextStream(stderr) << "empty/missing check failed: " << error << "\n";
        return 1;
    }
    checks += 2;
    if (paths.validate(QStringList() << source, QString(), error) ||
        paths.validate(QStringList() << source, QDir(root).filePath(QStringLiteral("missing")), error))
    {
        QTextStream(stderr) << "empty/missing check failed: " << error << "\n";
        return 1;
    }
    checks += 2;
    if (paths.validate(QStringList() << independent << source, QFileInfo(source).absolutePath(), error))
    {
        QTextStream(stderr) << "multi-source check failed: " << error << "\n";
        return 1;
    }
    ++checks;
    hnSimpleProjectRoadSamples sampler;
    const int sizes[] = { 0, 3, 5, 12 };
    for (int caseIndex = 0; caseIndex < 4; ++caseIndex)
    {
        const QString camera = QDir(root).filePath(QStringLiteral("samples-%1").arg(sizes[caseIndex]));
        QDir().mkpath(QDir(camera).filePath(QStringLiteral("Image_0000")));
        for (int imageIndex = 0; imageIndex < sizes[caseIndex]; ++imageIndex)
        {
            QFile image(QDir(camera).filePath(QStringLiteral("Image_0000/%1_fixture.jpg")
                .arg(imageIndex, 3, 10, QLatin1Char('0'))));
            if (!image.open(QIODevice::WriteOnly)) return 1;
            image.write("image fixture");
        }
        const QStringList samples = sampler.select(camera);
        if (samples.size() != qMin(5, sizes[caseIndex]) || samples.size() >= 7) return 1;
        ++checks;
    }
    const QString sparseCamera = QDir(root).filePath(QStringLiteral("sparse"));
    QDir().mkpath(QDir(sparseCamera).filePath(QStringLiteral("Image_0001")));
    QFile lateFrame(QDir(sparseCamera).filePath(QStringLiteral("Image_0001/000_late.jpg")));
    if (!lateFrame.open(QIODevice::WriteOnly)) return 1;
    lateFrame.close();
    if (!sampler.select(sparseCamera).isEmpty()) return 1;
    ++checks;
    QTextStream(stdout) << "PASS: " << checks << " Qt path checks; canonical junctions, case, dot paths and independent output";
    return 0;
}
