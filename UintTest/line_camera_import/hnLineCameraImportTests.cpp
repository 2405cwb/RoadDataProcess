#include <QCoreApplication>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QTextStream>
#include <QVariant>
#include <vector>
#include "../../hnCommon/hnLineCameraDiseaseGeometry.h"
struct hnTestPoint { int x=0,y=0; double m_dmi=0; };
struct hnTestRect { hnTestPoint p0,p1,p2,p3; };
struct hnTestDisease
{
    int nDrawType=1,nPixelWid=0,nPixelLen=0,nRectCnt=0;
    double dDmi=0,dDmiStart=0,dDmiEnd=0,dMileage=0,dRoadWidth=0;
    double dWidth=0,dLength=0,dReaWidth=0,dRealLen=0,dArea=0;
    std::vector<hnTestRect> vec2dRect;
};
hnTestDisease makeDisease(const QVector<QRect>& cells,double dmi)
{
    hnTestDisease disease;
    for(const QRect& cell:cells)
    {
        hnTestRect rect;
        const QPoint points[]={cell.topLeft(),cell.topRight(),cell.bottomRight(),cell.bottomLeft()};
        hnTestPoint* targets[]={&rect.p0,&rect.p1,&rect.p2,&rect.p3};
        for(int i=0;i<4;i++){targets[i]->x=points[i].x();targets[i]->y=points[i].y();targets[i]->m_dmi=dmi;}
        disease.vec2dRect.push_back(rect);
    }
    return disease;
}
// 使用生产解码和计量代码验证残格、无效编号、重复框、跨图合并和实际识别库。
int main(int argc,char**argv)
{
    QCoreApplication app(argc,argv);
    QTextStream out(stdout);
    hnCommon::hnLineCameraDiseaseGeometry geometry;
    QVector<QRect> cells=geometry.decode("0-1-2-36-39-739-740-bad-2-",6000,2000,3.75,350,5750);
    if(cells.size()!=2||cells[0].left()!=350||cells[0].right()!=480||cells[1].left()!=350) return 1;
    hnTestDisease disease=makeDisease(cells,0);
    if(!geometry.update(disease,2000,3.2/5400,0.001,3.2)) return 2;
    if(qAbs(disease.dArea-26000.0*3.2/5400*0.001)>1e-12) return 3;
    double area=disease.dArea;
    disease.vec2dRect.push_back(disease.vec2dRect.front());
    if(!geometry.update(disease,2000,3.2/5400,0.001,3.2)||qAbs(area-disease.dArea)>1e-12) return 4;
    hnTestRect next=disease.vec2dRect.front();next.p0.m_dmi=next.p1.m_dmi=next.p2.m_dmi=next.p3.m_dmi=2;
    disease.vec2dRect.push_back(next);
    if(!geometry.update(disease,2000,3.2/5400,0.001,3.2)||qAbs(disease.dArea-area*1.5)>1e-12) return 5;
    if(!geometry.decode("0-",6000,2000,0,0,6000).isEmpty()) return 6;
    QVector<QRect> full=geometry.decode("36-",6000,2000,3.75,0,6000);
    if(full.size()!=1||full[0].left()!=5760||full[0].right()!=5920) return 7;
    out << "PASS source 37.5 versus 37 columns; remainder omitted; boundary clipping; invalid IDs; duplicates; cross-image union\n";
    if(argc<2)return 0;
    QSqlDatabase db=QSqlDatabase::addDatabase("QSQLITE");db.setConnectOptions("QSQLITE_OPEN_READONLY");db.setDatabaseName(app.arguments().at(1));
    if(!db.open()){out<<db.lastError().text();return 8;}
    int source=0,kept=0,dropped=0,clipped=0,boxes=0;
    double totalArea=0;
    for(const QString& table:db.tables())
    {
        if(!table.startsWith("Dis"))continue;
        QSqlQuery query(db);
        if(!query.exec("select VecRect,Mile,RoadWidth from ["+table+"]"))return 9;
        while(query.next())
        {
            source++;
            double sourceWidth=query.value(2).toDouble();
            QVector<QRect> all=geometry.decode(query.value(0).toString(),6365,2000,sourceWidth,0,6365);
            QVector<QRect> valid=geometry.decode(query.value(0).toString(),6365,2000,sourceWidth,462,5903);
            if(valid.isEmpty()){dropped++;continue;}
            if(valid!=all)clipped++;
            hnTestDisease row=makeDisease(valid,query.value(1).toDouble()-2);
            if(!geometry.update(row,2000,3.2/5441,0.001,3.2))return 10;
            for(const QRect& rect:valid)if(rect.left()<462||rect.right()>5903)return 11;
            if(row.dArea<=0||row.dWidth>3.200001)return 12;
            kept++;boxes+=valid.size();totalArea+=row.dArea;
        }
    }
    if(source!=3322||kept+dropped!=source||clipped==0||boxes==0)return 13;
    out<<"PASS actual DB source="<<source<<" kept="<<kept<<" removed="<<dropped<<" clipped="<<clipped<<" boxes="<<boxes<<" area="<<totalArea<<"\n";
    return 0;
}
