#include "hnReportSpeed.h"
#include "hnMeasurementChannels.h"
#include <QFile>
#include <QTextStream>
#include <cmath>

hnReportSpeed::hnReportSpeed(const QString& qstrRoot, bool bDual)
	: m_vecPrimary(), m_vecRight()
{
	// 单侧采集允许只有 DAQ1，双侧采集分别读取，避免重复计入。
	int nSide = hnMeasurementChannels::primarySide(qstrRoot, QStringLiteral("DAQ"), bDual);
	QDir dir(qstrRoot);
	m_vecPrimary = readChannel(dir.filePath(hnMeasurementChannels::daq(nSide) + QStringLiteral("/Speed_10m.txt")));
	if (bDual)
	{
		m_vecRight = readChannel(dir.filePath(QStringLiteral("DAQ1/Speed_10m.txt")));
	}
}

QVector<double> hnReportSpeed::readChannel(const QString& qstrPath) const
{
	// 缺行值保留占位，避免后续速度与采集区间错位。
	QVector<double> vecValues;
	QFile file(qstrPath);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
	{
		return vecValues;
	}
	QTextStream stream(&file);
	bool bHasValue = false;
	while (!stream.atEnd())
	{
		QStringList listFields = stream.readLine().simplified().split(QLatin1Char(' '));
		double dSpeed = listFields.value(1).toDouble();
		if (!std::isfinite(dSpeed) || dSpeed <= 0.0)
		{
			dSpeed = 0.0;
		}
		else
		{
			bHasValue = true;
		}
		vecValues.append(dSpeed);
	}
	if (!bHasValue)
	{
		vecValues.clear();
	}
	return vecValues;
}

bool hnReportSpeed::hasData() const
{
	// 任一侧可用即可输出车速。
	return !m_vecPrimary.isEmpty() || !m_vecRight.isEmpty();
}

double hnReportSpeed::channelMean(const QVector<double>& vecValues, int nStart, int nEnd) const
{
	// 仅对当前区间内有效样本求均值，不把缺测侧的历史值混入。
	double dSum = 0.0;
	int nCount = 0;
	int nLimit = qMin(nEnd, vecValues.size());
	for (int i = qMax(0, nStart); i < nLimit; ++i)
	{
		if (vecValues.at(i) > 0.0)
		{
			dSum += vecValues.at(i);
			++nCount;
		}
	}
	if (nCount == 0)
	{
		return 0.0;
	}
	return dSum / nCount;
}

double hnReportSpeed::interval(double dStartDmi, double dEndDmi, double dPrevious) const
{
	// 与二维的 Math.Round 中点取偶一致，消除校桩换算在半段边界处的浮点尾差。
	double dStart = std::round((dStartDmi - 0.5) * 1e8) / 1e9;
	double dEnd = std::round(dEndDmi * 1e8) / 1e9;
	int nStart = static_cast<int>(std::nearbyint(dStart));
	int nEnd = qMax(nStart + 1, static_cast<int>(std::nearbyint(dEnd)));
	double dPrimary = channelMean(m_vecPrimary, nStart, nEnd);
	double dRight = channelMean(m_vecRight, nStart, nEnd);
	if (dPrimary > 0.0 && dRight > 0.0)
	{
		return (dPrimary + dRight) / 2.0;
	}
	if (dPrimary > 0.0 || dRight > 0.0)
	{
		return qMax(dPrimary, dRight);
	}
	return dPrevious;
}

const QVector<double>& hnReportSpeed::calibrationValues(bool bRight) const
{
	// 仅整侧速度缺失时借用另一侧，不用合并速度替代已有校正输入。
	if (m_vecPrimary.isEmpty() || (bRight && !m_vecRight.isEmpty()))
	{
		return m_vecRight;
	}
	return m_vecPrimary;
}
