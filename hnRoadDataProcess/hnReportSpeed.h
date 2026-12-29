#pragma once

#include <QString>
#include <QVector>

// 速度源固定为 10 米，报表及国检按各自的采集里程区间取值，单位 km/h。
class hnReportSpeed
{
public:
	hnReportSpeed(const QString& qstrRoot, bool bDual);
	bool hasData() const;
	double interval(double dStartDmi, double dEndDmi, double dPrevious) const;

	// LP 高程校正仍使用各侧独立的采集速度。
	const QVector<double>& calibrationValues(bool bRight) const;

private:
	QVector<double> readChannel(const QString& qstrPath) const;
	double channelMean(const QVector<double>& vecValues, int nStart, int nEnd) const;

	QVector<double> m_vecPrimary;
	QVector<double> m_vecRight;
};
