#include "hnDataManager.h"
#include "hnProjectManager.h"
#include "hnProjectImportValidator.h"
#include "HnXRSettings.h"
#include "hn2dPixScrollWidget.h"
#include "hn3dPixScrollWidget.h"
#include <QApplication>
#include <QDir>
#include <QGroupBox>
#include <QTextStream>

int main(int argc, char** argv)
{
    // 仅对测试目录下的工程副本执行导入，避免创建或更新现场成果库。
    QApplication app(argc, argv);
    QString qstrRoot = QDir(app.arguments().value(1)).canonicalPath();
    if (!qstrRoot.contains(QStringLiteral("/_codex_build_verify/")))
    {
        return 1;
    }
    HnXRSettings::getInstance()->SetConfigFilePath(QDir::current().filePath(QStringLiteral("test.ini")));
    HnXRSettings::getInstance()->Init();
    auto data = hnApp::hnDataManager::getDataManager();
    if (!data->initRoadStandardInfo())
    {
        return 2;
    }

    // XR099 根目录包含 POS/IE/projectInfo.xml；应只识别两个道路工程。
    vector<hnProjectDataInfo> vecProjects;
    PROJECT_TYPE type = PROJECT_23D_TYPE;
    if (!data->getAllProject(qstrRoot, vecProjects, type) || vecProjects.size() != 2)
    {
        return 3;
    }
    auto result = hnProjectImportValidator().validate(vecProjects);
    if (!result.isValid() || result.imageFileCount != 0)
    {
        return 4;
    }
    data->setProjectDiseaseVector(vecProjects);
    if (!data->initProject(vecProjects))
    {
        return 5;
    }
    data->getProjectManager()->initAllProjectMileVector();

    // 共用两个视图切换子工程，验证零影像时相机仍可读取扫描数据。
    auto group = new QGroupBox();
    auto road = new hn2dPixScrollWidget(group);
    auto cloudView = new hn3dPixScrollWidget(group);
    group->show();
    for (auto project : data->getProjectManager()->getAllBaseProject())
    {
        QString qstrName = project->get2DProName();
        if (qstrName.isEmpty())
        {
            qstrName = project->get3DProName();
        }
        if (!data->setCurrentProject(qstrName) || data->getCurrentProject() != project)
        {
            return 6;
        }
        auto cloud = project->get3DProject();
        if (!cloud || !cloud->setCurProject() || !cloud->getAllImage().isEmpty()
            || !cloud->getPavementCamReader() || cloud->getPavementCamReader()->GetScanLines() <= 0)
        {
            return 7;
        }
        road->loadRoadPicture();
        cloudView->load3dImage();
        app.processEvents();
        QTextStream(stdout) << qstrName << " scans=" << cloud->getPavementCamReader()->GetScanLines() << endl;
    }
    delete group;
    return 0;
}
