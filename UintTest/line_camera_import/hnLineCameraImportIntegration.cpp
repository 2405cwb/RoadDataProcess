#include "hnImportAidcDiseases.h"
#include "mergeAidcDiseases.h"
#include "../../hnCommon/hnLineCameraDiseaseGeometry.h"
#include "../../hnProject/hnProjectManager.h"
#include "../hnApplication/hnDiseaseService.h"
#include <QApplication>
#include <QTimer>
#include <QMessageBox>
#include <QCryptographicHash>
#include <QSqlError>
#include <QTextStream>
#include <QDir>

// 在独立工程副本上调用实际导入器，验证写入、重复替换、手绘保留及失败回滚。
int main(int argc,char**argv)
{
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc,argv);
    QTextStream out(stdout);out.setCodec("UTF-8");
    QString root=app.arguments().value(1);
    if(!root.contains(QStringLiteral("_codex_build_verify")))return 1;
    QTimer closeMessages;
    QObject::connect(&closeMessages,&QTimer::timeout,[](){
        for(QWidget* widget:QApplication::topLevelWidgets())
            if(QMessageBox* message=qobject_cast<QMessageBox*>(widget))
            {
                if(message->property("testCloseScheduled").toBool()) continue;
                message->setProperty("testCloseScheduled",true);
                QTimer::singleShot(150,message,SLOT(accept()));
            }
    });
    closeMessages.start(10);
    HnXRSettings::getInstance()->SetConfigFilePath(QDir(root).filePath("test-settings.ini"));
    HnXRSettings::getInstance()->Init();
    hnApp::hnDataManager* data=hnApp::hnDataManager::getDataManager();
    if(!data->initRoadStandardInfo())return 2;
    vector<hnProjectDataInfo> projects;
    PROJECT_TYPE type=PROJECT_2D_TYPE;
    if(!data->getAllProject(root,projects,type)||projects.empty())return 3;
    data->setProjectDiseaseVector(projects);
    if(!data->initProject(projects))return 4;
    data->getProjectManager()->initAllProjectMileVector();
    hnPro::hnProject* project=data->getProjectManager()->getAllBaseProject().front();
    if(!project||!data->setCurrentProject(project->get2DProName()))return 5;
    out<<"PROJECT width="<<project->getCurProSetInfo().dRoadWidth<<" images="<<project->getCurrentMileVector().size()<<"\n";out.flush();
    QSqlDatabase check=QSqlDatabase::addDatabase("QSQLITE","check");
    check.setDatabaseName(QString::fromLocal8Bit(project->getCurDB()->getDBPath()));
    if(!check.open())return 6;
    auto fingerprint=[&check](bool imported){
        QCryptographicHash hash(QCryptographicHash::Sha256);
        for(const QString& name:check.tables())
        {
            if(!name.startsWith("Dis"))continue;
            QSqlQuery q(check);
            if(!q.exec("select ID,hex(VecRect),Area,RoadWidth from ["+name+"] where AddFile4"+(imported?"=":"!=")+"'aidc_line_v1' order by ID"))continue;
            while(q.next())
            {
                for(int i=0;i<4;i++)
                {
                    if(imported&&i==1)
                    {
                        QByteArray bytes=QByteArray::fromHex(q.value(i).toByteArray());
                        for(int offset=0;offset+sizeof(hn2dRectI)<=bytes.size();offset+=sizeof(hn2dRectI))
                        {
                            hn2dRectI rect;memcpy(&rect,bytes.constData()+offset,sizeof(rect));
                            for(const hn2dPointWithMileI* point:{&rect.p0,&rect.p1,&rect.p2,&rect.p3})
                            {
                                hash.addData(QByteArray::number(point->x)+","+QByteArray::number(point->y)+","+QByteArray::number(point->m_dmi)+";");
                            }
                        }
                    }
                    else hash.addData(q.value(i).toByteArray());
                }
            }
        }
        return hash.result();
    };
    // 仅修改受保护的测试副本，验证非空识别备注会传入合并分组。
    QSqlDatabase sourceCheck=QSqlDatabase::addDatabase("QSQLITE","source-note-check");
    sourceCheck.setDatabaseName(QDir(root).filePath(QStringLiteral("RoadImg/Camera0/自动识别小框.db")));
    if(!sourceCheck.open())return 32;
    QSqlQuery note(sourceCheck);
    note.prepare("UPDATE DisKD SET Remark=? WHERE ID=(SELECT MIN(ID) FROM DisKD)");
    note.addBindValue(QStringLiteral("备注验证"));if(!note.exec())return 33;
    sourceCheck.close();
    QByteArray manual=fingerprint(false);
    hnImportAidcDiseases importer(1,false,false,nullptr);
    if(!importer.loadDb())return 20;
    auto transformed=importer.transformDiseases();
    if(transformed.value(QStringLiteral("DisKD")).empty()
        ||QString::fromLocal8Bit(transformed.value(QStringLiteral("DisKD")).front().strRemark)!=QStringLiteral("备注验证"))return 34;

    if(!importer.writeLineCameraDb(transformed))return 21;
    int count=0;
    for(const QString& name:check.tables())
    {
        if(!name.startsWith("Dis"))continue;
        QSqlQuery q(check);q.exec("select RectCnt,RoadWidth,Area from ["+name+"] where AddFile4='aidc_line_v1'");
        while(q.next()){count++;if(q.value(0).toInt()<=0||q.value(1).toDouble()!=3.2||q.value(2).toDouble()<=0)return 7;}
    }
    out<<"IMPORTED "<<count<<"\n";out.flush();
    if(count!=3247||manual!=fingerprint(false))return 8;
    QByteArray first=fingerprint(true);
    if(!importer.loadDb())return 22;
    transformed=importer.transformDiseases();
    if(!importer.writeLineCameraDb(transformed))return 23;
    if(first!=fingerprint(true)||manual!=fingerprint(false))return 9;
    if(!project->getCurDB()->executeDB("CREATE TRIGGER test_line_import_abort BEFORE INSERT ON DisZXLF BEGIN SELECT RAISE(ABORT,'test'); END"))return 10;
    if(importer.writeLineCameraDb(transformed))return 24;
    if(first!=fingerprint(true)||manual!=fingerprint(false))return 11;
    project->getCurDB()->executeDB("DROP TRIGGER test_line_import_abort");
    // 开启实际合并算法后，残格不能被重新吸附；计量与主入口使用相同生产工具。
    // 当前有效路宽 3.2 米、图像间隔 2 米，参数变化必须产生可观察的合并效果。
    auto countRows=[](const QMap<QString,std::vector<hnRoadDiseaseInfo>>& rows){
        int count=0;for(auto it=rows.constBegin();it!=rows.constEnd();it++)count+=static_cast<int>(it.value().size());return count;
    };
    importer.setAutomaticMergeOptions(qRound(.1/(3.2/5441)),100,false,false);
    int strictCount=countRows(importer.mergeAutomaticDiseases(transformed));
    importer.setAutomaticMergeOptions(qRound(.2/(3.2/5441)),300,false,false);
    auto merged=importer.mergeAutomaticDiseases(transformed);
    int normalCount=countRows(merged);
    importer.setAutomaticMergeOptions(qRound(.4/(3.2/5441)),700,false,false);
    int looseCount=countRows(importer.mergeAutomaticDiseases(transformed));
    importer.setAutomaticMergeOptions(qRound(.4/(3.2/5441)),700,true,true);
    int allCount=countRows(importer.mergeAutomaticDiseases(transformed));
    out<<"THRESHOLDS strict="<<strictCount<<" normal="<<normalCount<<" loose="<<looseCount<<" all+same="<<allCount<<"\n";out.flush();
    if(!(allCount<=looseCount&&looseCount<=normalCount&&normalCount<=strictCount&&looseCount<3247))return 29;
    hnCommon::hnLineCameraDiseaseGeometry geometry;
    int mergedCount=0;
    for(auto it=merged.begin();it!=merged.end();it++)
    for(hnRoadDiseaseInfo& row:it.value())
    {
        for(const hn2dRectI& cell:row.vec2dRect)
        for(const hn2dPointWithMileI* point:{&cell.p0,&cell.p1,&cell.p2,&cell.p3})
            if(point->x<462||point->x>5903)return 25;
        if(!geometry.update(row,2000,3.2/5441,0.001,3.2))return 26;
        double area=row.dArea;
        data->setDiseaseCalcuteSize(row);
        if(qAbs(row.dArea-area)>0.000051)return 27;
        mergedCount++;
    }
    QByteArray beforePreview=fingerprint(true);
    hnImportAidcDiseases previewImporter(1,true,false,nullptr);
    previewImporter.setAutomaticMergeOptions(qRound(.2/(3.2/5441)),300,false,false);
    int sourceCount=0,validCount=0,previewCount=0;
    if(!previewImporter.previewAutomaticImport(sourceCount,validCount,previewCount)
        ||sourceCount!=3322||validCount!=3247||previewCount!=normalCount)return 30;
    if(beforePreview!=fingerprint(true)||manual!=fingerprint(false))return 31;
    if(!importer.writeLineCameraDb(merged)||manual!=fingerprint(false))return 28;
    out<<"MERGED "<<mergedCount<<"\n";
    out<<"PASS actual importer: 3247 records; manual unchanged; repeated import identical; injected failure rolls back\n";
    return 0;
}
