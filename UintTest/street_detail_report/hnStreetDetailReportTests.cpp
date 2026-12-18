#include "../../hnApplication/hnDataManager.h"
#include "../../hnProject/hnProjectManager.h"
#include "../../hnRoadDataProcess/hnStreetDiseaseImageExporter.h"
#include "xlsxdocument.h"
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QMessageBox>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <cstring>

int main(int argc, char** argv)
{
    // 仅在构建验证目录中的可弃工程副本写入夹具记录。
    QApplication app(argc, argv);
    QTextStream out(stdout);
    out.setCodec("UTF-8");
    QString qstrFixture = app.arguments().value(1);
    if (!QFileInfo(qstrFixture).canonicalFilePath().contains(QStringLiteral("/_codex_build_verify/")))
    {
        return 1;
    }
    QDir work(QCoreApplication::applicationDirPath());
    QTemporaryDir output(work.filePath(QStringLiteral("run-XXXXXX")));
    if (!output.isValid())
    {
        return 2;
    }
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, []()
    {
        for (QWidget* widget : QApplication::topLevelWidgets())
        {
            QMessageBox* message = qobject_cast<QMessageBox*>(widget);
            if (message)
            {
                message->accept();
            }
        }
    });
    timer.start(50);
    HnXRSettings::getInstance()->SetConfigFilePath(QDir(output.path()).filePath(QStringLiteral("test.ini")));
    HnXRSettings::getInstance()->Init();
    hnApp::hnDataManager* data = hnApp::hnDataManager::getDataManager();
    std::vector<hnProjectDataInfo> projects;
    PROJECT_TYPE type = PROJECT_2D_TYPE;
    if (!data->initRoadStandardInfo() || !data->getAllProject(qstrFixture, projects, type) || projects.size() != 1)
    {
        return 3;
    }
    data->setProjectDiseaseVector(projects);
    if (!data->initProject(projects))
    {
        return 4;
    }
    data->getProjectManager()->initAllProjectMileVector();
    hnPro::hnProject* project = data->getProjectManager()->getAllBaseProject().front();
    hnMile frame;
    hnMile pointFrame;
    for (const hnMile& mile : project->getLeftStreetMiles())
    {
        if (QFileInfo(mile.leftStreetPicPath).isFile())
        {
            // 第一帧混合框选和点选，第二帧只有点选。
            if (frame.leftStreetPicPath.isEmpty())
            {
                frame = mile;
                continue;
            }
            pointFrame = mile;
            break;
        }
    }
    if (pointFrame.leftStreetPicPath.isEmpty())
    {
        return 5;
    }
    auto info = project->getCurProSetInfo();
    QByteArray standard = HnProjectEnums::roadTypeEnumToQString(project->getBaseStandard()).toLocal8Bit();
    // 两个不同分类的框落在同一原图；第三个病害在没有图像锚点的位置。
    for (int i = 0; i < 6; i++)
    {
        auto types = data->getCurrentProjectStreetDiseases(project->getBaseStandard(), 1 + i % 2);
        if (types.isEmpty())
        {
            return 6;
        }
        hnRoadDiseaseInfo disease;
        disease.nID = 900001 + i;
        disease.dRoadWidth = 3.5;
        disease.ndiseaseType = 1 + i % 2;
        disease.dDmi = frame.dEnclMile;
        if (i >= 4)
        {
            disease.dDmi = pointFrame.dEnclMile;
        }
        if (i == 2)
        {
            // 即使工程按整米取桩，缺照片样本也不能落入两个单桩筛选范围。
            disease.dDmi += 5.1;
        }
        disease.dMileage = disease.dDmi;
        disease.dDmiStart = disease.dDmi;
        disease.dDmiEnd = disease.dDmi;
        disease.dArea = 1 + i;
        disease.nLevel = 1;
        qstrncpy(disease.strRoadStandard, standard.constData(), sizeof(disease.strRoadStandard));
        qstrncpy(disease.strDiseaseTableName, types.front().strDBTableName, sizeof(disease.strDiseaseTableName));
        qstrncpy(disease.strDisName, types.front().strDiseaseTypeName, sizeof(disease.strDisName));
        QByteArray strRemark = QByteArray("street-detail-") + QByteArray::number(i);
        qstrncpy(disease.strRemark, strRemark.constData(), sizeof(disease.strRemark));
        if (i < 2)
        {
            hn2dRectI rect;
            int nX = 110 + i * 140;
            rect.p0 = hn2dPointWithMileI(nX, 180, disease.dDmi, 0);
            rect.p1 = hn2dPointWithMileI(nX + 80, 180, disease.dDmi, 0);
            rect.p2 = hn2dPointWithMileI(nX + 80, 270, disease.dDmi, 0);
            rect.p3 = hn2dPointWithMileI(nX, 270, disease.dDmi, 0);
            disease.vec2dRect.push_back(rect);
        }
        if (!project->getDB()->getDiseaseTable()->writeSingleDatas_Service(info, disease))
        {
            return 7;
        }
    }
    hnStreetDiseaseImageExporter exporter;
    auto first = exporter.exportDetailReport(project, output.path(), {qMakePair(info.dBegMile, info.dEndMile)});
    if (!first.success)
    {
        out << first.error << endl;
        return 8;
    }
    // 回读实际 XLSX，核对照片引用、缺图保留、两类病害以及图上两个框。
    QDir package(first.outputPath);
    auto files = package.entryList(QStringList() << QStringLiteral("*.xlsx"), QDir::Files);
    if (files.size() != 1)
    {
        return 9;
    }
    QXlsx::Document book(package.filePath(files.front()));
    QStringList photo;
    QMap<QString, int> keys;
    for (int i = 2; i <= book.dimension().lastRow(); i++)
    {
        keys[book.read(i, 9).toString()] = i;
    }
    for (int i = 0; i < 6; i++)
    {
        int nRow = keys.value(QStringLiteral("street-detail-%1").arg(i));
        if (!nRow || book.read(nRow, 8).toInt() != i + 1)
        {
            return 10;
        }
        QString qstrCategory = QStringLiteral("沿线设施");
        if (i % 2 == 1)
        {
            qstrCategory = QStringLiteral("路基");
        }
        if (book.read(nRow, 13).toString() != qstrCategory)
        {
            return 11;
        }
        photo.append(book.read(nRow, 15).toString());
    }
    if (photo[0].isEmpty() || photo[0] != photo[1] || !photo[2].isEmpty() || first.skipped < 1)
    {
        return 12;
    }
    QImage image(package.filePath(photo[0]));
    // 混合帧的三个链接一致，纯点选帧两条记录共用另一张带说明区的图。
    QImage pointImage(package.filePath(photo[4]));
    if (photo[3] != photo[0] || photo[4].isEmpty() || photo[4] != photo[5] || photo[4] == photo[0]
        || pointImage.isNull() || pointImage.height() <= QImage(pointFrame.leftStreetPicPath).height())
    {
        return 17;
    }
    if (image.isNull() || image.height() <= QImage(frame.leftStreetPicPath).height())
    {
        return 13;
    }
    for (int nX : {110, 250})
    {
        QColor color(image.pixel(nX, 220));
        if (color.red() - color.green() < 55)
        {
            return 14;
        }
    }
    double dStake = project->enclToTrueMile(frame.dEnclMile);
    auto narrow = exporter.exportDetailReport(project, output.path(), {qMakePair(dStake, dStake), qMakePair(dStake + 2, dStake + 2)});
    if (!narrow.success || narrow.skipped != 0 || narrow.exported != 1 || narrow.outputPath == first.outputPath
        || !QFileInfo(package.filePath(photo[0])).exists())
    {
        return 15;
    }
    // 单独导出也应生成同一批框选照片，便于核对两种出口的标注。
    auto photos = exporter.exportProjects({ project }, output.path(), {});
    if (!photos.success || photos.exported < 2)
    {
        return 16;
    }
    output.setAutoRemove(false);
    out << "PASS: " << first.outputPath << '\n';
    return 0;
}
