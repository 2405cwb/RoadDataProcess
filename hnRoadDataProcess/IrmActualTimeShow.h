#pragma once 
#include <QWidget> 
#include <QVBoxLayout>
#include <QVector>
#include <QtCharts/QLineSeries>
#include "QtCharts/QtCharts" 
#include "../hnRoadDataProcess/CustomChartView.h"
#include "..\hnApplication\hnDataManager.h"
#include "..\hnQtCommon\MyCommonMethods.h"
using namespace QtCharts;
#include "hnIrmReview.h"
class IrmActualTimeShow : public QWidget
{
	Q_OBJECT
public:
	IrmActualTimeShow(QWidget *parent);
	~IrmActualTimeShow();
signals:
	void requestCalculation();
public slots:
	void resetData();
//更新IRI界面
void slot_updateIriFormSlots(double mile,double dmi);
void selectLengthTextChanged(const QString& str);
void selectLengthChanged(int index);

    // 影像与三维面板共享同一组指标及筛选状态。
    void reloadProject();
public:
    hnIrmReview* review() const { return m_review; }
private:
    hnIrmReview* m_review;
    QString m_root;
    double m_diff;
};
