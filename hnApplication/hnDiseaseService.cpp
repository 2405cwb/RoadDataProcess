#include "../hnDataTable/hnDataTable.h"
#include "../hnProject/hnProject.h"
#include "hnDiseaseService.h"
#include "hnDataManager.h"
#include "../hnCommon/hnDesignLineMeasure.h"
#include <QTemporaryFile>

#include <QDebug>
#include <QElapsedTimer>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <limits>

hnDiseaseService::hnDiseaseService(QObject* parent)
	: QObject(parent), m_geometryRefreshPending(false)
{
	m_project = 0;
	m_allDiseaseCacheValid = false;
	m_diseaseRangeIndexValid = false;
	m_geometryWriteTimer = new QTimer(this);
	m_geometryWriteTimer->setSingleShot(true);
	connect(m_geometryWriteTimer, &QTimer::timeout, this, &hnDiseaseService::startGeometryWrites);
	connect(&m_geometryWriteWatcher, &QFutureWatcher<QVector<int>>::finished, this, [this]()
	{
		finishGeometryWrites();
		if (!m_geometryDraining) startGeometryWrites();
	});
}

hnDiseaseService::~hnDiseaseService()
{
	drainGeometryWrites();
}

void hnDiseaseService::setProject(hnPro::hnProject* project)
{
	if (m_project != project)
	{
		drainGeometryWrites();
		m_project = project;
		invalidateCache();
		qDebug() << "[DiseaseService] SetProject:"
			<< m_project
			<< "db:"
			<< (m_project ? m_project->getDB() : nullptr)
			<< "db open"
			<< (m_project&&m_project->getDB() ? m_project->getDB()->isOpen() : false);
	}
}

bool hnDiseaseService::saveMissing3dGeometry(const hnCommon::hnRoadDiseaseInfo& source,
	const hnCommon::hnRoadDiseaseInfo& mapped)
{
	if (!m_project || !m_project->getDB() || !m_project->get3DProject()) return false;
	if (m_geometryDraining || !source.vec3dRect.empty() || source.vec2dRect.empty()
		|| source.vec2dRect.size() != mapped.vec3dRect.size()) return false;
	const QString key = QString::fromLocal8Bit(source.strDiseaseTableName) + QLatin1Char('|') + QString::number(source.nID);
	if (m_geometryWriteKeys.contains(key)) return true;
	m_geometryWritePath = m_project->getDbResultFilePath();
	m_geometryWriteTables = m_project->getDB()->getDiseaseTable()->geometryTableNames();
	m_geometryWriteKeys.insert(key);
	m_pendingGeometryWrites.append(qMakePair(source, mapped));
	if (!m_geometryWriteBusy && !m_geometryWriteTimer->isActive()) m_geometryWriteTimer->start(150);
	return true;
}

void hnDiseaseService::startGeometryWrites()
{
	if (m_geometryWriteBusy || m_pendingGeometryWrites.isEmpty()) return;
	m_geometryWriteTimer->stop();
	m_geometryWriteBatch = m_pendingGeometryWrites.mid(0, 64);
	m_pendingGeometryWrites.remove(0, m_geometryWriteBatch.size());
	const QString path = m_geometryWritePath;
	const auto tables = m_geometryWriteTables;
	const auto batch = m_geometryWriteBatch;
	m_geometryWriteBusy = true;
	m_geometryWriteWatcher.setFuture(QtConcurrent::run([path, tables, batch]()
	{
		return hnRoadDiseaseTable::saveMissing3dGeometryBatch(path, tables, batch);
	}));
}

void hnDiseaseService::finishGeometryWrites()
{
	if (!m_geometryWriteBusy || !m_geometryWriteWatcher.isFinished()) return;
	const QVector<int> saved = m_geometryWriteWatcher.result();
	for (int i = 0; i < m_geometryWriteBatch.size(); ++i)
	{
		const GeometryWrite& write = m_geometryWriteBatch.at(i);
		const auto& source = write.first;
		m_geometryWriteKeys.remove(QString::fromLocal8Bit(source.strDiseaseTableName) + QLatin1Char('|') + QString::number(source.nID));
		if (!saved.contains(i))
		{
			qWarning() << "[HN_3D_GEOMETRY_SAVE_SKIPPED_OR_FAILED]" << source.strDiseaseTableName << source.nID;
			continue;
		}
		if (!m_allDiseaseCacheValid) continue;
		const int index = findDiseaseIndexInCache(source);
		if (index < 0) continue;
		auto& current = m_allDiseaseCache[index];
		bool matches = current.vec3dRect.empty() && current.vec2dRect.size() == source.vec2dRect.size();
		for (size_t r = 0; matches && r < source.vec2dRect.size(); ++r)
		{
			const hnCommon::hn2dPointWithMileI* a[] = { &current.vec2dRect[r].p0, &current.vec2dRect[r].p1, &current.vec2dRect[r].p2, &current.vec2dRect[r].p3 };
			const hnCommon::hn2dPointWithMileI* b[] = { &source.vec2dRect[r].p0, &source.vec2dRect[r].p1, &source.vec2dRect[r].p2, &source.vec2dRect[r].p3 };
			for (int p = 0; p < 4; ++p) matches = matches && a[p]->x == b[p]->x && a[p]->y == b[p]->y && a[p]->m_dmi == b[p]->m_dmi;
		}
		if (matches) current.vec3dRect = write.second.vec3dRect;
	}
	m_geometryWriteBatch.clear();
	m_geometryWriteBusy = false;
	// 延后并合并刷新，避免绘制过程中同步信号重入。
	if (!saved.isEmpty() && !m_geometryDraining && !m_geometryRefreshPending)
	{
		m_geometryRefreshPending = true;
		QTimer::singleShot(0, this, [this]()
		{
			m_geometryRefreshPending = false;
			emit diseaseChanged();
		});
	}
}

void hnDiseaseService::drainGeometryWrites()
{
	m_geometryDraining = true;
	m_geometryWriteTimer->stop();
	while (m_geometryWriteBusy || !m_pendingGeometryWrites.isEmpty())
	{
		if (!m_geometryWriteBusy) startGeometryWrites();
		if (!m_geometryWriteBusy) break;
		m_geometryWriteWatcher.waitForFinished();
		finishGeometryWrites();
	}
	m_geometryDraining = false;
}

void hnDiseaseService::invalidateCache()
{
	m_allDiseaseCacheValid = false;
	m_allDiseaseCache.clear();
	invalidateDiseaseRangeIndex();
}

void hnDiseaseService::ensureAllDiseaseCache()
{
	if (m_allDiseaseCacheValid)
	{
		return;
	}

	if (m_project == 0)
	{
		return;
	}

	QElapsedTimer timer;
	timer.start();

	m_allDiseaseCache.clear();

	// 病害明细和报表复用同一份已持久化的计量结果。
	m_allDiseaseCache = getAllDisease();
	updateLegacyDesignLineMeasurements(m_allDiseaseCache);
	std::sort(m_allDiseaseCache.begin(), m_allDiseaseCache.end());

	m_allDiseaseCacheValid = true;
	rebuildDiseaseRangeIndex();

	qDebug() << "[DiseaseService] load all diseases:"
		<< timer.elapsed()
		<< "ms, count:"
		<< m_allDiseaseCache.size();
}

void hnDiseaseService::updateLegacyDesignLineMeasurements(QVector<hnRoadDiseaseInfo>& diseases)
{
	if (m_project->getBaseDrawType() != hnCommon::DESIGN || !m_project->getDB())
	{
		return;
	}
	// 识别未计量的旧折线；已有计算结果不因打开工程而覆盖。
	auto rules = hnApp::hnDataManager::getDataManager()->getTableNamesDiseaseInfoMap(m_project->getBaseStandard(), hnCommon::ROAD_WORK_LARGE_RECT);
	QVector<int> vecIndexes;
	QVector<QPair<hnRoadDiseaseInfo, hnRoadDiseaseInfo>> vecChanges;
	for (int i = 0; i < diseases.size(); i++)
	{
		const auto& source = diseases.at(i);
		if (source.nDrawType != 3 || source.ndiseaseType != 0 || source.dArea != 0.0 || source.dRealLen != 0.0)
		{
			continue;
		}
		auto measured = source;
		auto result = hnDesignLineMeasure().measureMatching(measured, rules.value(QString::fromLocal8Bit(source.strDiseaseTableName)));
		if ((result == hnDesignLineMeasure::Measured || result == hnDesignLineMeasure::BelowThreshold)
			&& (measured.dRealLen != source.dRealLen || measured.dReaWidth != source.dReaWidth || measured.dArea != source.dArea))
		{
			vecIndexes.append(i);
			vecChanges.append(qMakePair(source, measured));
		}
	}
	if (vecChanges.isEmpty())
	{
		return;
	}

	// 持久化前保存原成果库；备份或事务失败时，保留旧数据供出表校验。
	drainGeometryWrites();
	QTemporaryFile backup(m_project->getDbResultFilePath() + QStringLiteral(".before-design-line-XXXXXX.db"));
	if (!backup.open())
	{
		return;
	}
	QString qstrBackupPath = backup.fileName();
	backup.close();
	if (!m_project->getDB()->backupDatabase(qstrBackupPath) ||
		!m_project->getDB()->getDiseaseTable()->updateDesignLineMeasurements(vecChanges))
	{
		return;
	}
	backup.setAutoRemove(false);
	for (int i = 0; i < vecIndexes.size(); i++)
	{
		diseases[vecIndexes.at(i)] = vecChanges.at(i).second;
	}
}

void hnDiseaseService::invalidateDiseaseRangeIndex()
{
	m_diseaseRangeIndexValid = false;
	m_diseaseRangeIndex.clear();
	m_diseaseRangePrefixMaxEnd.clear();
}

void hnDiseaseService::rebuildDiseaseRangeIndex()
{
	m_diseaseRangeIndex.clear();
	m_diseaseRangePrefixMaxEnd.clear();
	m_diseaseRangeIndex.reserve(m_allDiseaseCache.size());
	m_diseaseRangePrefixMaxEnd.reserve(m_allDiseaseCache.size());

	for (int i = 0; i < m_allDiseaseCache.size(); ++i)
	{
		const hnCommon::hnRoadDiseaseInfo& disease = m_allDiseaseCache.at(i);
		double diseaseBegin = disease.dDmiStart;
		double diseaseEnd = disease.dDmiEnd;
		if (diseaseBegin <= 0.0 && diseaseEnd <= 0.0)
		{
			diseaseBegin = disease.dMileage;
			diseaseEnd = disease.dMileage;
		}
		if (diseaseBegin > diseaseEnd)
		{
			std::swap(diseaseBegin, diseaseEnd);
		}
		DiseaseRangeIndexEntry entry;
		entry.beginMile = diseaseBegin;
		entry.endMile = diseaseEnd;
		entry.cacheIndex = i;
		m_diseaseRangeIndex.push_back(entry);
	}

	std::sort(m_diseaseRangeIndex.begin(), m_diseaseRangeIndex.end(),
		[](const DiseaseRangeIndexEntry& left, const DiseaseRangeIndexEntry& right)
		{
			if (left.beginMile != right.beginMile) return left.beginMile < right.beginMile;
			if (left.endMile != right.endMile) return left.endMile < right.endMile;
			return left.cacheIndex < right.cacheIndex;
		});

	double prefixMaxEnd = -(std::numeric_limits<double>::max)();
	for (const DiseaseRangeIndexEntry& entry : qAsConst(m_diseaseRangeIndex))
	{
		prefixMaxEnd = qMax(prefixMaxEnd, entry.endMile);
		m_diseaseRangePrefixMaxEnd.push_back(prefixMaxEnd);
	}
	m_diseaseRangeIndexValid = true;
}

void hnDiseaseService::getDiseasesInRange(double beginMile, double endMile, double margin,
	int diseaseTypeFilter, QVector<hnCommon::hnRoadDiseaseInfo>& result)
{
	ensureAllDiseaseCache();
	if (!m_diseaseRangeIndexValid)
	{
		rebuildDiseaseRangeIndex();
	}
	result.clear();
	if (m_diseaseRangeIndex.isEmpty())
	{
		return;
	}

	double viewBegin = qMin(beginMile, endMile) - margin;
	double viewEnd = qMax(beginMile, endMile) + margin;
	const auto upper = std::upper_bound(m_diseaseRangeIndex.cbegin(), m_diseaseRangeIndex.cend(), viewEnd,
		[](double value, const DiseaseRangeIndexEntry& entry) { return value < entry.beginMile; });
	const int upperCount = static_cast<int>(upper - m_diseaseRangeIndex.cbegin());
	if (upperCount <= 0)
	{
		return;
	}
	const auto first = std::lower_bound(m_diseaseRangePrefixMaxEnd.cbegin(),
		m_diseaseRangePrefixMaxEnd.cbegin() + upperCount, viewBegin);
	const int firstIndex = static_cast<int>(first - m_diseaseRangePrefixMaxEnd.cbegin());
	for (int i = firstIndex; i < upperCount; ++i)
	{
		const DiseaseRangeIndexEntry& entry = m_diseaseRangeIndex.at(i);
		if (entry.endMile < viewBegin)
		{
			continue;
		}
		const hnCommon::hnRoadDiseaseInfo& disease = m_allDiseaseCache.at(entry.cacheIndex);
		// 路面只取类型 0；景观保留路基、沿线设施及自定义病害等非零类型。
		if ((diseaseTypeFilter == 0 && disease.ndiseaseType != 0)
			|| (diseaseTypeFilter == 1 && disease.ndiseaseType == 0))
		{
			continue;
		}
		result.push_back(disease);
	}
}
 QVector<hnCommon::hnRoadDiseaseInfo>& hnDiseaseService::getAllDiseases()
{
	ensureAllDiseaseCache();
	return m_allDiseaseCache;
}

 QVector<hnCommon::hnRoadDiseaseInfo> hnDiseaseService::getAllStreetDiseases()
{
	return	getAllTypeDiseases(false);
}

 QVector<hnCommon::hnRoadDiseaseInfo> hnDiseaseService::getAllRoadDiseases()
{
	return	getAllTypeDiseases(true);
}

 QVector<hnCommon::hnRoadDiseaseInfo> hnDiseaseService::getAllDesignDiseases()
 {
	 //error
	 ensureAllDiseaseCache();
	 return m_allDiseaseCache;
 }

void hnDiseaseService::getRoadDiseasesInRange(
	double beginMile,
	double endMile,
	QVector<hnCommon::hnRoadDiseaseInfo>& result)
{
	// 二维、三维路面视图共用此入口，不能把景观坐标当作路面坐标返回。
	getDiseasesInRange(beginMile, endMile, 10.0, 0, result);
}
void hnDiseaseService::getStreetDiseaseInRange(double beginMile, double endMile, QVector<hnCommon::hnRoadDiseaseInfo>& result)
{
	getDiseasesInRange(beginMile, endMile, 0.0, 1, result);
}
bool hnDiseaseService::isDiseaseInMileRange(
	const hnCommon::hnRoadDiseaseInfo& disease,
	double beginMile,
	double endMile, int split) const
{
	double viewBegin = beginMile;
	double viewEnd = endMile;

	if (viewBegin > viewEnd)
	{
		std::swap(viewBegin, viewEnd);
	}

	double diseaseBegin = disease.dDmiStart;
	double diseaseEnd = disease.dDmiEnd;

	if (diseaseBegin <= 0 && diseaseEnd <= 0)
	{
		diseaseBegin = disease.dMileage;
		diseaseEnd = disease.dMileage;
	}

	if (diseaseBegin > diseaseEnd)
	{
		std::swap(diseaseBegin, diseaseEnd);
	}

	const double margin = split;
	viewBegin -= margin;
	viewEnd += margin;

	return diseaseEnd >= viewBegin && diseaseBegin <= viewEnd;
}

QVector<hnCommon::hnRoadDiseaseInfo> hnDiseaseService::getAllDisease()
{
	//获取所有病害
	if (!hnApp::hnDataManager::getDataManager()->isOpenProject())
	{
		return  QVector<hnRoadDiseaseInfo>();
	}
	QVector<hnRoadDiseaseInfo> allDiseaseInfos;

	if (m_project == 0)
	{
		return allDiseaseInfos;
	}

	QString standard = HnProjectEnums::roadTypeEnumToQString(m_project->getBaseStandard());

	if (PROJECT_TYPE::PROJECT_23D_TYPE == m_project->getProjectType() ||
		PROJECT_TYPE::PROJECT_2D_TYPE == m_project->getProjectType())
	{

		// 二三维病害

		QVector<hnMile> miles = m_project->getCurrentMileVector();
		auto setinfo = m_project->getCurProSetInfo();
		if (setinfo.nDrawType == 2)
		{
			m_project->getDB()->
				getDiseaseTable()->readDesignDiseases_Service(standard,
					0,
					m_project->getCurProSetInfo().dEndEnclMile,
					allDiseaseInfos);
		}
		else
		{
			hnDBSqlite * db = m_project->getCurDB();
			/*qDebug() << "[DiseaseService before  read]"
				<< "project" << m_project
				<< "db:" << db
				<< "dieaseTabel:" << &(db->getDiseaseTable()->)
				<< "table sqlite ptr:" << db->getDiseaseTable()->debugDbPtr()
				<< "sizeof(hnDBSqlite)" << sizeof(hnDBSqlite);

			db->getDiseaseTable()->debugIsDBOpen();*/

			db->getDiseaseTable()->readRoadDiseaseData_Service(setinfo,
				miles,
				allDiseaseInfos,
				m_project->getCurrentMarkVector(),
				m_project->getRoadSpace());
		}
		//景观病害
		QVector<hnRoadDiseaseInfo> streetDiseases;
		m_project->getCurDB()->getDiseaseTable()->
			readStreetData_Service(standard, miles, streetDiseases, m_project->getCurProSetInfo().nLineType, m_project->getRoadSpace());

		allDiseaseInfos += streetDiseases;
	}
	else
	{
		std::vector<hnRoadDiseaseInfo> diseases3d;
		// 纯三维病害
		const double projectBeginEncoderMile = 0;
		const double projectEndEncoderMile = m_project->getCurProSetInfo().dEndEnclMile;
		auto xxx = m_project->getCurProSetInfo();

		if (m_project->getCurProSetInfo().nDrawType == 2)
		{
			m_project->getDB()->
				getDiseaseTable()->readDesignDiseases_Service(standard,
					0,
					m_project->getCurProSetInfo().dEndEnclMile,
					allDiseaseInfos);
		}
		else
		{
			m_project->getCurDB()
				->getDiseaseTable()->read3dRoadDiseaseData_Service(standard, projectBeginEncoderMile, projectEndEncoderMile, diseases3d);
			allDiseaseInfos = QVector<hnRoadDiseaseInfo>::fromStdVector(diseases3d);
		}
	}

	return allDiseaseInfos;
}

 QVector<hnCommon::hnRoadDiseaseInfo> hnDiseaseService::getAllTypeDiseases(bool isRoad)
{
	ensureAllDiseaseCache();
	QVector<hnCommon::hnRoadDiseaseInfo> diss;
	for (int i = 0; i < m_allDiseaseCache.size(); ++i)
	{
		hnCommon::hnRoadDiseaseInfo& dis = m_allDiseaseCache[i];
		if (isRoad&& dis.ndiseaseType == 0)
		{
			diss.push_back(dis);

		}
		if (!isRoad&& dis.ndiseaseType != 0)
		{
			diss.push_back(dis);

		}

	}
	return diss;
}

 bool hnDiseaseService::isSameDisease(const hnCommon::hnRoadDiseaseInfo& a, const hnCommon::hnRoadDiseaseInfo& b) const
 {
	 return a.nID == b.nID && std::strcmp(a.strDiseaseTableName, b.strDiseaseTableName) == 0;
 }

 int hnDiseaseService::findDiseaseIndexInCache(const hnCommon::hnRoadDiseaseInfo& disease) const
 {
	 for (int i = 0 ; i < m_allDiseaseCache.size() ;++i)
	 {
		 if (isSameDisease(m_allDiseaseCache.at(i),disease))
		 {
			 return i;
		 }
	 }
	 return -1;
 }

bool hnDiseaseService::addDisease(
	hnCommon::hnRoadDiseaseInfo& disease)
{
	drainGeometryWrites();
	if (m_project == 0)
	{
		return false;
	}
	const hnCommon::hnProjectSetInfo& projectInfo = m_project->getCurProSetInfo();
	const bool traceLittleFrame =
		disease.nDrawType == 1 ||
		disease.vec2dRect.size() >= 128 ||
		disease.vec3dRect.size() >= 128;
	QElapsedTimer addTimer;
	QElapsedTimer stepTimer;
	if (traceLittleFrame)
	{
		addTimer.start();
		stepTimer.start();
	}
	//注意看看这个方法 会不会回填ID
	bool ok = m_project->getDB()->getDiseaseTable()->writeSingleDatas_Service(
		projectInfo,
		disease
	);
	const qint64 writeMs = traceLittleFrame ? stepTimer.restart() : 0;
	if (!ok)
	{
		if (traceLittleFrame)
		{
			#ifdef _DEBUG
			qDebug() << "HN_LITTLE_FRAME_PERF addDisease failed"
				<< "id=" << disease.nID
				<< "drawType=" << disease.nDrawType
				<< "vec2d=" << disease.vec2dRect.size()
				<< "vec3d=" << disease.vec3dRect.size()
				<< "writeMs=" << writeMs
				<< "totalMs=" << addTimer.elapsed();
			#endif
		}
		return false;
	}
	if (m_allDiseaseCacheValid)
	{
		// Database write is the source of truth after an add. Invalidate instead of
		// trusting the caller-filled ID, otherwise SDK views can miss the new disease.
		invalidateCache();
	}
	const qint64 cacheMs = traceLittleFrame ? stepTimer.restart() : 0;
	emit diseaseAdded(disease);
	emit diseaseChanged();
	const qint64 signalMs = traceLittleFrame ? stepTimer.elapsed() : 0;
	if (traceLittleFrame)
	{
		#ifdef _DEBUG
		qDebug() << "HN_LITTLE_FRAME_PERF addDisease"
			<< "id=" << disease.nID
			<< "drawType=" << disease.nDrawType
			<< "vec2d=" << disease.vec2dRect.size()
			<< "vec3d=" << disease.vec3dRect.size()
			<< "writeMs=" << writeMs
			<< "cacheMs=" << cacheMs
			<< "signalMs=" << signalMs
			<< "totalMs=" << addTimer.elapsed();
		#endif
	}
	return true;
}
bool hnDiseaseService::addDataAffairs(QString tableName, bool write, QVector<hnCommon::hnRoadDiseaseInfo>& diseases)
{
	drainGeometryWrites();
	if (m_project == 0)
	{
		return false;
	}
	//注意看看这个方法 会不会回填ID
	bool ok = m_project->getDB()->getDiseaseTable()->writeDataAffairs_Service(
		tableName.toLocal8Bit().data(), write,diseases.toStdVector() 
	);
	if (!ok)
	{
		return false;
	}
	if (m_allDiseaseCacheValid)
	{
		invalidateCache();
	}
	emit diseaseReset();
	return true;
}

bool hnDiseaseService::deleteOneDisease(hnCommon::hnRoadDiseaseInfo& disease)
{
	drainGeometryWrites();
	if (m_project == 0)
	{
		return false;
	}

	bool ok = m_project->getDB()->getDiseaseTable()->deleteDisease_Service(disease);
	if (!ok)
	{
		return false;
	}
	if (m_allDiseaseCacheValid)
	{
		for (int i = m_allDiseaseCache.size() -1; i>=0; --i)
		{
			if (isSameDisease(m_allDiseaseCache.at(i),disease))
			{
				m_allDiseaseCache.remove(i);
				invalidateDiseaseRangeIndex();
				break;
			}
		}
	}

	emit diseaseDeleted(disease);
	emit diseaseChanged();

	return ok;
}

bool hnDiseaseService::deleteAllTargetTypeDisease(QString stand, int drawType)
{
	drainGeometryWrites();
	if (m_project == 0)
	{
		return false;
	}

	bool ok = m_project->getDB()->getDiseaseTable()->deleteAllTargetDrawTypeDisease_Service(stand,drawType);
	if (!ok)
	{
		return false;
	}
	if (m_allDiseaseCacheValid)
	{
		invalidateCache();
	}

	emit diseaseReset(); 
	emit diseaseChanged();
	return ok;
}

bool hnDiseaseService::deleteAllDiseases()
{
	drainGeometryWrites();
	if (m_project == 0)
	{
		return false;
	}

	bool ok = m_project->getDB()->getDiseaseTable()->deleteAllDisease_Service();
	if (!ok)
	{
		return false;
	}
	if (m_allDiseaseCacheValid)
	{
		invalidateCache();
	}

	emit diseaseReset();
	emit diseaseChanged();
	return ok;
}

bool hnDiseaseService::updateDisease(
	 
	hnCommon::hnRoadDiseaseInfo& disease)
{
	drainGeometryWrites();
	if (m_project == 0)
	{
		return false;
	}

	bool ok = m_project->getDB()->getDiseaseTable()->updaetSingleDataInfo_Service(disease);
	if (!ok)
	{
		return false;
	}

	 if (m_allDiseaseCacheValid)
	 {
		 int index = findDiseaseIndexInCache(disease);
		 if (index >=0)
		 {
			 m_allDiseaseCache[index] = disease;
			 invalidateDiseaseRangeIndex();
		 }
		 else
		 {
			 invalidateCache();
		 }
	 }
	 emit diseaseUpdated(disease);
	 emit diseaseChanged();

	return ok;
}

bool hnDiseaseService::findDisease(
	int diseaseId,
	const QString& tableName,
	hnCommon::hnRoadDiseaseInfo& result)
{
	ensureAllDiseaseCache();

	for (int i = 0; i < m_allDiseaseCache.size(); ++i)
	{
		const hnCommon::hnRoadDiseaseInfo& disease = m_allDiseaseCache.at(i);

		if (disease.nID == diseaseId &&
			QString::fromLocal8Bit(disease.strDiseaseTableName) == tableName)
		{
			result = disease;
			return true;
		}
	}

	return false;
}

bool hnDiseaseService::findNextDisease(
	double currentMile,
	hnCommon::hnRoadDiseaseInfo& result)
{
	ensureAllDiseaseCache();

	bool found = false;
	double minDistance = 999999999.0;

	for (int i = 0; i < m_allDiseaseCache.size(); ++i)
	{
		const hnCommon::hnRoadDiseaseInfo& disease = m_allDiseaseCache.at(i);

		double mile = disease.dMileage;

		if (mile <= currentMile)
		{
			continue;
		}

		double distance = mile - currentMile;

		if (distance < minDistance)
		{
			minDistance = distance;
			result = disease;
			found = true;
		}
	}

	return found;
}

bool hnDiseaseService::findPreviousDisease(
	double currentMile,
	hnCommon::hnRoadDiseaseInfo& result)
{
	ensureAllDiseaseCache();

	bool found = false;
	double minDistance = 999999999.0;

	for (int i = 0; i < m_allDiseaseCache.size(); ++i)
	{
		const hnCommon::hnRoadDiseaseInfo& disease = m_allDiseaseCache.at(i);

		double mile = disease.dMileage;

		if (mile >= currentMile)
		{
			continue;
		}

		double distance = currentMile - mile;

		if (distance < minDistance)
		{
			minDistance = distance;
			result = disease;
			found = true;
		}
	}

	return found;
}
