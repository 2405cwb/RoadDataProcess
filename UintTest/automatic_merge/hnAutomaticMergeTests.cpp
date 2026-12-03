#include <QtTest>
#include <QTemporaryDir>
#include <QSettings>
#include <QFontDatabase>
#include <vector>
#include "../../hnCommon/hnAutomaticDiseaseMerge.h"
#include "../../hnRoadDataProcess/hnMergeLittleFrameThresholdDlg.h"

struct hnMergeTestPoint { int x=0,y=0; double m_dmi=0; };
struct hnMergeTestRect { hnMergeTestPoint p0,p1,p2,p3; };
struct hnMergeTestDisease
{
    int nDrawType=1,nLevel=0,nRSurfaceType=0,nRectCnt=1,n3dCnt=0;
    double dDmi=0;
    char strDiseaseTableName[32]="DisZXLF";
    char strRoadStandard[32]="test";
    char strRemark[32]="";
    std::vector<hnMergeTestRect> vec2dRect,vec3dRect;
};

class hnAutomaticMergeTests : public QObject
{
    Q_OBJECT
private:
    hnMergeTestDisease disease(int x,int y,int width,int height,double dmi)
    {
        hnMergeTestDisease row;row.dDmi=dmi;
        hnMergeTestRect rect;
        rect.p0.x=rect.p3.x=x;rect.p1.x=rect.p2.x=x+width;
        rect.p0.y=rect.p1.y=y;rect.p2.y=rect.p3.y=y+height;
        rect.p0.m_dmi=rect.p1.m_dmi=rect.p2.m_dmi=rect.p3.m_dmi=dmi;
        row.vec2dRect.push_back(rect);return row;
    }
private slots:
    void thresholdEdges()
    {
        hnCommon::hnAutomaticDiseaseMerge merge;
        std::vector<hnMergeTestDisease> rows={disease(100,0,100,100,0),disease(250,1900,100,100,2)};
        QCOMPARE(merge.merge(rows,2000,.001,.001,2,49,0,false).size(),size_t(2));
        QCOMPARE(merge.merge(rows,2000,.001,.001,2,50,0,false).size(),size_t(1));
        rows[1]=disease(250,1800,100,100,2);
        QCOMPARE(merge.merge(rows,2000,.001,.001,2,50,99,false).size(),size_t(2));
        QCOMPARE(merge.merge(rows,2000,.001,.001,2,50,100,false).size(),size_t(1));
        // 有效路宽 3.2 与图像间隔 2 无关；输入几何不能被补画或平移。
        auto result=merge.merge(rows,2000,.001,.001,2,50,100,false);
        QCOMPARE(result[0].vec2dRect.size(),size_t(2));
        QCOMPARE(result[0].vec2dRect[1].p0.x,250);
        QCOMPARE(result[0].vec2dRect[1].p0.y,1800);
    }
    void scopeAndMetadata()
    {
        hnCommon::hnAutomaticDiseaseMerge merge;
        std::vector<hnMergeTestDisease> rows={disease(100,500,100,100,0),disease(100,700,100,100,0)};
        QCOMPARE(merge.merge(rows,2000,.001,.001,2,0,100,false).size(),size_t(2));
        QCOMPARE(merge.merge(rows,2000,.001,.001,2,0,100,true).size(),size_t(1));
        rows[1].nLevel=1;
        QCOMPARE(merge.merge(rows,2000,.001,.001,2,1000,1000,true).size(),size_t(2));
        rows[1].nLevel=0;strcpy(rows[1].strRemark,"different");
        QCOMPARE(merge.merge(rows,2000,.001,.001,2,1000,1000,true).size(),size_t(2));
        rows[1]=disease(100,1900,100,100,4);
        QCOMPARE(merge.merge(rows,2000,.001,.001,2,1000,5000,true).size(),size_t(2));
    }
    void transitiveAndDuplicates()
    {
        hnCommon::hnAutomaticDiseaseMerge merge;
        std::vector<hnMergeTestDisease> rows={disease(100,0,100,100,0),disease(100,0,100,2000,2),disease(100,1900,100,100,4)};
        auto result=merge.merge(rows,2000,.001,.001,2,0,0,false);
        QCOMPARE(result.size(),size_t(1));QCOMPARE(result[0].vec2dRect.size(),size_t(3));
        rows={disease(100,500,100,100,0),disease(100,500,100,100,0)};
        result=merge.merge(rows,2000,.001,.001,2,0,0,true);
        QCOMPARE(result.size(),size_t(1));QCOMPARE(result[0].vec2dRect.size(),size_t(1));
    }
    void dialogBehaviour()
    {
        QTemporaryDir settingsDir;
        QVERIFY(settingsDir.isValid());
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,settingsDir.path());
        QVERIFY(QFontDatabase::addApplicationFont(QStringLiteral("C:/Windows/Fonts/msyh.ttc")) >= 0);
        hnMergeLittleFrameThresholdDlg dialog;
        dialog.configure(1,3.2/5441,.001,false,true,QStringLiteral("线阵相机 · 自动化模式\n有效路宽 3.20 m   ·   图像间隔 2.00 m"));
        QCOMPARE(dialog.hDisThreshold(),340);QCOMPARE(dialog.vDisThreshold(),300);
        QVERIFY(dialog.ui.autoMap->isHidden());
        QSignalSpy preview(&dialog,SIGNAL(previewRequested()));
        dialog.ui.previewButton->click();QCOMPARE(preview.count(),1);
        dialog.setPreviewResult(3322,3247,3100);
        dialog.ui.hThreshold->setValue(21);
        QCOMPARE(dialog.ui.mergedCount->text(),QStringLiteral("—"));
        dialog.ui.autoMerge->setChecked(false);QVERIFY(!dialog.ui.mergeSettings->isEnabled());
        dialog.ui.autoMerge->setChecked(true);
        dialog.setPreviewBusy(true);QVERIFY(!dialog.ui.pushButtonOK->isEnabled());QVERIFY(!dialog.ui.previewButton->isEnabled());
        dialog.setPreviewBusy(false);QVERIFY(dialog.ui.pushButtonOK->isEnabled());
        dialog.ui.normalPreset->click();QCOMPARE(dialog.hDisThreshold(),340);
        // 截图显示未执行预估状态，避免将示例计数冒充真实项目结果。
        dialog.resize(740,880);dialog.show();QTest::qWait(150);
        QString snapshot=QString::fromLocal8Bit(qgetenv("HN_MERGE_DIALOG_SNAPSHOT"));
        if(!snapshot.isEmpty())QVERIFY(dialog.grab().save(snapshot));
        dialog.ui.hThreshold->setValue(25);dialog.ui.pushButtonOK->click();
        hnMergeLittleFrameThresholdDlg reopened;
        reopened.configure(1,3.2/5441,.001,false,true,QStringLiteral("test"));
        QCOMPARE(reopened.ui.hThreshold->value(),25.0);
        reopened.ui.hThreshold->setValue(99);reopened.reject();
        hnMergeLittleFrameThresholdDlg cancelled;
        cancelled.configure(1,3.2/5441,.001,false,true,QStringLiteral("test"));
        QCOMPARE(cancelled.ui.hThreshold->value(),25.0);
        cancelled.configure(0,.001,.001,true,true,QStringLiteral("manual"));
        QCOMPARE(cancelled.hDisThreshold(),400);QCOMPARE(cancelled.vDisThreshold(),300);
        QVERIFY(cancelled.ui.previewCard->isHidden());
        QVERIFY(!cancelled.ui.writeHint->text().contains(QStringLiteral("自动备份")));
    }
};
QTEST_MAIN(hnAutomaticMergeTests)
#include "hnAutomaticMergeTests.moc"
