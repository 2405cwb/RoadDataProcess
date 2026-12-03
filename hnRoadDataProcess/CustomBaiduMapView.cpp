#include "CustomBaiduMapView.h"
#include <QVBoxLayout>
#include <QFileInfo>
#include <QCoreApplication> 
#include <QMessageBox> 
#include <QPushButton> 
#include <QFileDialog>
#include <QTimer>
#include <QPointer>
#include "../hnProject/hnProject.h"
#include "../hnProject/hn2DProject.h"
#include "..\hnApplication\hnDataManager.h"
#include "..\hnQtCommon\MyCommonMethods.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QtMath>
#include <QTime>
#include <QDir>
CustomBaiduMapView::CustomBaiduMapView(QWidget *parent)
	: QWidget(parent),m_webView(nullptr)
{
	setupUI();
	//读取数据
	 
	connect(this, &CustomBaiduMapView::signal_loadBaiDuMap,this, [&]() { 
		loadGpsData(); 
		setupWebEngine();
	});
	 
	
}

CustomBaiduMapView::~CustomBaiduMapView()
{
	shutdownWebEngine();
}

void CustomBaiduMapView::shutdownWebEngine()
{
	// The WebEngine global context starts shutting down when the last window
	// closes. Destroy its page synchronously before QApplication reaches that
	// phase, otherwise Chromium still sees a live ResourceScheduler client.
	if (m_webView)
	{
		m_webView->stop();
		if (m_webView->page())
		{
			m_webView->page()->setWebChannel(nullptr);
		}
	}

	if (m_webChannel)
	{
		// Qt 5.8 在网页端尚未初始化时单独注销对象会触发 SignalHandler::remove 断言。
		// 页面已解绑，直接销毁整个通道，由其析构统一清理注册对象及信号连接。
		delete m_webChannel;
		m_webChannel = nullptr;
	}

	delete m_webView;
	m_webView = nullptr;
}

 
void CustomBaiduMapView::clearMapData()
{
	m_showingTrack = false;
	m_showingMile = false;
	m_gpsData.clear();
	m_mileData.clear();
	m_pointCnt = 0;
	m_mileCnt = 0;
	if (m_coordEdit)
	{
		m_coordEdit->clear();
	}
	if (m_tagEdit)
	{
		m_tagEdit->clear();
	}
	if (m_webView)
	{
		m_webView->setHtml(QStringLiteral("<html><body style='margin:0;background:#f5f7fa;'></body></html>"));
	}
}
void CustomBaiduMapView::setupWebEngine()
{
	m_showingTrack = false;
	m_showingMile = false;
	if (!m_webChannel)
	{
		m_webChannel = new QWebChannel(this);
		m_webChannel->registerObject("external", this);
	}
	m_webView->page()->setWebChannel(m_webChannel);

	QString htmlPaht = QCoreApplication::applicationDirPath() + "/tianditu.html";
	if (QFile::exists(htmlPaht))
	{
		m_webView->setUrl(QUrl::fromLocalFile(htmlPaht));
	}
	else
	{
		QMessageBox::warning(this, QString::fromLocal8Bit("错误"), QStringLiteral("未找到地图文件"));
	}

}


//-----------------c++供js异步调用的接口


double CustomBaiduMapView::GetLog()
{
	double log = m_curLng;
	if (m_pointCnt < m_gpsData.size())
	{
		log = m_gpsData[m_pointCnt].gps.x();
	}
	return log;
}

double CustomBaiduMapView::GetLat()
{
	double lat = m_curLat;
	if (m_pointCnt < m_gpsData.size())
	{
		lat = m_gpsData[m_pointCnt].gps.y();
		m_pointCnt++;
	}
	return lat;
}

int CustomBaiduMapView::GetMilePointNum()
{
	return m_mileData.size();
}

double CustomBaiduMapView::GetMileLog()
{
	if (m_mileCnt < m_mileData.size())
	{
		return m_mileData[m_mileCnt].gps.x();
	}
	return m_curLng;
}

double CustomBaiduMapView::GetMileLat()
{
	if (m_mileCnt < m_mileData.size())
	{
		return m_mileData[m_mileCnt].gps.y();
	}
	return m_curLat;
}

QString CustomBaiduMapView::GetMileStr()
{
	QString str = "";
	if (m_mileCnt < m_mileData.size())
	{
		str = m_mileData[m_mileCnt].MileInfo;
		m_mileCnt++;
	}
	return str;
}

void CustomBaiduMapView::SetCurPoint(double lat, double lng)
{
	m_curLat = lat;
	m_curLng = lng;
	m_coordEdit->setText(QString(QString::fromLocal8Bit("经度:%1,纬度:%2")).arg(lng, 0, 'f', 6).arg(lat, 0, 'f', 6));
}

//界面按钮槽函数

void CustomBaiduMapView::onShowRoadClicked()
{
	// GPS 匹配可能在打开工程后完成，点击时重新读取当前文件。
	loadGpsData();
	if (m_gpsData.size() < 2)
	{
		QMessageBox::warning(this, QStringLiteral("无法显示轨迹"),
			QStringLiteral("当前工程没有足够的轨迹坐标，请检查 GPS2Mile.txt。"));
		return;
	}

	QJsonArray coordsArray;
	for (const GpsInfo& point : m_gpsData)
	{
		QJsonArray coordinates;
		coordinates.append(point.gps.x()); // 经度
		coordinates.append(point.gps.y()); // 纬度
		coordinates.append(point.startsSegment);
		coordsArray.append(coordinates);
	}
	const QString json = QString::fromUtf8(QJsonDocument(coordsArray).toJson(QJsonDocument::Compact));
	// 当前地图页没有 LoadNewProjectTrajectory；直接使用已初始化的天地图对象绘制。
	const QString script = QStringLiteral(R"JS(
(function(coordinates) {
    if (!window.map || typeof T === "undefined") return "map_unavailable";
    try {
        var points = [], segments = [], segment = [];
        coordinates.forEach(function(point) {
            if (point[2] && segment.length) { segments.push(segment); segment = []; }
            var position = new T.LngLat(point[0], point[1]);
            segment.push(position); points.push(position);
        });
        if (segment.length) segments.push(segment);
        if (window.hnProjectTrajectory) {
            try { map.removeOverLay(window.hnProjectTrajectory); } catch (ignored) {}
            window.hnProjectTrajectory = null;
        }
        (window.hnProjectTrajectories || []).forEach(function(line) {
            try { map.removeOverLay(line); } catch (ignored) {}
        });
        window.hnProjectTrajectories = [];
        segments.forEach(function(part) {
            if (part.length < 2) return;
            var line = new T.Polyline(part, { color: "red", weight: 4, opacity: 0.85 });
            window.hnProjectTrajectories.push(line); map.addOverLay(line);
        });
        map.setViewport(points);
        return "ok";
    } catch (error) {
        return "draw_error: " + String(error);
    }
})(%1);
)JS").arg(json);
	QPointer<CustomBaiduMapView> view(this);
	m_webView->page()->runJavaScript(script, [view](const QVariant& result)
	{
		if (!view) return;
		if (result.toString() == QStringLiteral("ok"))
		{
			view->m_showingTrack = true;
			return;
		}
		const QString detail = result.toString();
		QMessageBox::warning(view.data(), QStringLiteral("无法显示轨迹"),
			detail == QStringLiteral("map_unavailable")
			? QStringLiteral("地图尚未加载完成或当前无法连接天地图，请稍后重试。")
			: QStringLiteral("轨迹绘制失败：%1").arg(detail.isEmpty()
				? QStringLiteral("地图页面没有返回结果") : detail));
	});
}

void CustomBaiduMapView::onShowMileClicked()
{
	// GPS 匹配可能在打开工程后完成，点击时重新读取当前文件。
	loadGpsData();
	// 一次传递全部桩号，替换本工程的旧图块，避免异步逐字段取数和重复添加。
	QJsonArray markers;
	for (const GpsInfo& point : m_mileData)
	{
		QJsonArray marker;
		marker.append(point.gps.x());
		marker.append(point.gps.y());
		marker.append(point.MileInfo);
		markers.append(marker);
	}
	const QString json = QString::fromUtf8(QJsonDocument(markers).toJson(QJsonDocument::Compact));
	const QString script = QStringLiteral(R"JS(
(function(markers) {
    if (!window.map || typeof T === "undefined") return "map_unavailable";
    (window.hnMileageOverlays || []).forEach(function(overlay) {
        try { map.removeOverLay(overlay); } catch (ignored) {}
    });
    window.hnMileageOverlays = [];
    markers.forEach(function(item) {
        var position = new T.LngLat(item[0], item[1]);
        var marker = new T.Marker(position);
        var label = new T.Label({ text: item[2], position: position, offset: new T.Point(15, -15) });
        window.hnMileageOverlays.push(marker, label);
        map.addOverLay(marker); map.addOverLay(label);
    });
    return "ok";
})(%1);
)JS").arg(json);
	QPointer<CustomBaiduMapView> view(this);
	m_webView->page()->runJavaScript(script, [view](const QVariant& result)
	{
		if (!view) return;
		if (result.toString() == QStringLiteral("ok"))
		{
			view->m_showingMile = true;
		}
		else
		{
			QMessageBox::warning(view.data(), QStringLiteral("无法显示桩号"),
				QStringLiteral("地图尚未准备完成，请稍后重试。"));
		}
	});
}

void CustomBaiduMapView::onClearClicked()
{
	m_showingTrack = false;
	m_showingMile = false;
	m_webView->page()->runJavaScript("ClearAll();");
}

void CustomBaiduMapView::refreshMatchedTrack()
{
	loadGpsData();
	if (m_showingTrack && m_gpsData.size() >= 2) onShowRoadClicked();
	if (m_showingMile) onShowMileClicked();
}
void CustomBaiduMapView::onAddMarkClicked()
{
	if (m_tagEdit->text().isEmpty())
	{
		return;
	}
	QString text = m_tagEdit->text().replace("'", "\\'");
	QString script = QString("AddMark(%1,%2,'%3');")
		.arg(m_curLat, 0, 'f', 6).arg(m_curLng, 0, 'f', 6).arg(text);
	m_webView->page()->runJavaScript(script);
}

void CustomBaiduMapView::onShowStartClicked()
{
	// GPS 匹配可能在打开工程后完成，点击时重新读取当前文件。
	loadGpsData();
	if (m_gpsData.isEmpty())
	{
		return;
	}
	double startLat = m_gpsData.first().gps.y();
	double  startLng = m_gpsData.first().gps.x();

	QString script = QString("ShowStart(%1,%2);")
		.arg(startLat, 0, 'f', 6)
		.arg(startLng, 0, 'f', 6);
	m_webView->page()->runJavaScript(script);
} 
void CustomBaiduMapView::setupUI()
{
	//this->resize(1000, 700);
	QVBoxLayout * mainLayout = new QVBoxLayout(this); 
	QHBoxLayout * topLayout = new QHBoxLayout;
	QPushButton* btnShowStart = new QPushButton(QStringLiteral("定位到起点"), this);
	QPushButton* btnShowRoad = new QPushButton(QStringLiteral("显示轨迹"), this);
	QPushButton* btnShowMile = new QPushButton(QStringLiteral("显示桩号"), this);
	QPushButton* btnClear = new QPushButton(QStringLiteral("清空地图"), this);

	m_coordEdit = new QLineEdit;
	m_coordEdit->setPlaceholderText(QStringLiteral("点击地图获取坐标..."));
	m_coordEdit->setReadOnly(true);

	m_tagEdit = new QLineEdit;
	m_tagEdit->setPlaceholderText(QStringLiteral("输入自定义标签..."));

	QPushButton * btnAddMark = new QPushButton(QStringLiteral("添加标签"));
	topLayout->addWidget(btnShowStart);
	topLayout->addWidget(btnShowRoad);
	topLayout->addWidget(btnShowMile);
	topLayout->addWidget(btnClear);
	topLayout->addWidget(m_coordEdit);
	topLayout->addWidget(m_tagEdit);
	topLayout->addWidget(btnAddMark);

	m_webView = new QWebEngineView;
	mainLayout->addLayout(topLayout);
	mainLayout->addWidget(m_webView);

	//绑定事件
	connect(btnShowRoad, &QPushButton::clicked, this, &CustomBaiduMapView::onShowRoadClicked);
	connect(btnShowMile, &QPushButton::clicked, this, &CustomBaiduMapView::onShowMileClicked);
	connect(btnClear, &QPushButton::clicked, this, &CustomBaiduMapView::onClearClicked);
	connect(btnAddMark, &QPushButton::clicked, this, &CustomBaiduMapView::onAddMarkClicked);
	connect(btnShowStart, &QPushButton::clicked, this, &CustomBaiduMapView::onShowStartClicked);

	//mainLayout->setContentsMargins(0, 0, 0, 0); 
} 
void  CustomBaiduMapView::loadGpsData()
{
	m_gpsData.clear();
	m_mileData.clear();
	m_pointCnt = 0;
	m_mileCnt = 0;
	auto dataManager = hnApp::hnDataManager::getDataManager();
	hnPro::hnProject* curProject = dataManager->getCurrentProject();

	//弹出界面
	if (!dataManager->isOpenProject() || !curProject || !curProject->get2DProject())
	{
		return ;
	}
	if (curProject->getProjectType() == PROJECT_TYPE::PROJECT_23D_TYPE || curProject->getProjectType() == PROJECT_TYPE::PROJECT_2D_TYPE)
	{
		//获取gps信息
		QString gpsFilePath = curProject->get2DProject()->getGpsResultFilePath();
		const double endDmi = curProject->getCurProSetInfo().dEndEnclMile;
		QFile gpsFile(gpsFilePath);
		if (!gpsFile.exists())
		{
			return ;
		}
		QFile file(gpsFilePath);

		if (!file.exists() || !file.open(QIODevice::ReadOnly | QIODevice::Text)) {
			qDebug() << QStringLiteral( "无法打开文件：" )<< gpsFilePath;
			return ;
		}

		// GPSInfo 保存原始有效定位的时间；长时间缺测时禁止连接或插值公里桩。
		QList<QPair<int, int> > missingRanges;
		QFile sourceGps(QFileInfo(gpsFilePath).dir().filePath(QStringLiteral("GPSInfo.txt")));
		if (sourceGps.open(QIODevice::ReadOnly | QIODevice::Text))
		{
			QTextStream sourceStream(&sourceGps);
			int previousTime = -1;
			int dayOffset = 0;
			while (!sourceStream.atEnd())
			{
				const QString timeText = sourceStream.readLine().section(' ', 0, 0).trimmed();
				const QTime time = QTime::fromString(timeText, QStringLiteral("HHmmsszzz"));
				if (!time.isValid()) continue;
				int currentTime = time.msecsSinceStartOfDay() + dayOffset;
				if (previousTime >= 0 && currentTime < previousTime - 43200000)
				{
					dayOffset += 86400000;
					currentTime += 86400000;
				}
				if (previousTime >= 0 && currentTime - previousTime > 5000)
				{
					missingRanges.append(qMakePair(previousTime, currentTime));
				}
				previousTime = currentTime;
			}
		}
		QTextStream ts(&file);
		double previousMile = 0.0;
		int previousTime = -1;
		int lastReadTime = -1;
		int dayOffset = 0;
		QPointF previousPoint;
		while (!ts.atEnd())
		{
			const QStringList fields = ts.readLine().trimmed().split(
				QRegularExpression(QStringLiteral("\\s+")), QString::SkipEmptyParts);
			if (fields.size() < 6) continue;
			bool longitudeOk = false, latitudeOk = false, mileOk = false, dmiOk = false;
			const double longitude = fields.at(1).toDouble(&longitudeOk);
			const double latitude = fields.at(2).toDouble(&latitudeOk);
			const double dmi = fields.at(4).toDouble(&dmiOk);
			const double mile = fields.at(5).toDouble(&mileOk);
			const QTime time = QTime::fromString(fields.at(0), QStringLiteral("HHmmsszzz"));
			if (!longitudeOk || !latitudeOk || !mileOk || !dmiOk || !time.isValid() ||
				!qIsFinite(dmi) || dmi < 0.0 || (endDmi > 0.0 && dmi > endDmi + 0.001) ||
				!qIsFinite(longitude) || !qIsFinite(latitude) || !qIsFinite(mile) ||
				qAbs(longitude) > 180.0 || qAbs(latitude) > 90.0 ||
				(longitude == 0.0 && latitude == 0.0)) continue;
			int currentTime = time.msecsSinceStartOfDay() + dayOffset;
			if (lastReadTime >= 0 && currentTime < lastReadTime - 43200000)
			{
				dayOffset += 86400000;
				currentTime += 86400000;
			}
			lastReadTime = currentTime;
			bool missing = false;
			bool startsSegment = m_gpsData.isEmpty();
			for (const auto& range : missingRanges)
			{
				if (currentTime > range.first && currentTime < range.second) missing = true;
				if (previousTime >= 0 && previousTime <= range.first && currentTime >= range.second)
					startsSegment = true;
			}
			if (missing) continue;
			const QPointF point(longitude, latitude);
			GpsInfo gps(QString(), point);
			gps.startsSegment = startsSegment;
			m_gpsData.append(gps);
			if (m_gpsData.size() == 1)
			{
				const int startMile = qRound(mile);
				m_mileData.append(GpsInfo(QStringLiteral("起点 K%1+%2")
					.arg(startMile / 1000).arg(startMile % 1000, 3, 10, QChar('0')), point));
			}
			else if (!startsSegment && mile != previousMile && qAbs(mile - previousMile) <= 100.0)
			{
				// 按实际桩号变化找整公里，兼容上/下行；异常的大跨度不生成虚假的公里位置。
				const bool increasing = mile > previousMile;
				int kilometer = increasing ? int(qFloor(previousMile / 1000.0)) + 1
					: int(qCeil(previousMile / 1000.0)) - 1;
				for (; increasing ? kilometer * 1000.0 <= mile : kilometer * 1000.0 >= mile;
					kilometer += increasing ? 1 : -1)
				{
					const double ratio = (kilometer * 1000.0 - previousMile) / (mile - previousMile);
					m_mileData.append(GpsInfo(QStringLiteral("K%1").arg(kilometer),
						previousPoint + (point - previousPoint) * ratio));
				}
			}
			previousMile = mile;
			previousTime = currentTime;
			previousPoint = point;
		}
		if (!m_gpsData.isEmpty())
		{
			const int endMile = qRound(previousMile);
			m_mileData.append(GpsInfo(QStringLiteral("终点 K%1+%2")
				.arg(endMile / 1000).arg(endMile % 1000, 3, 10, QChar('0')), previousPoint));
		}
		file.close();
	}
}
void CustomBaiduMapView::captureScreenshot()
{
	// 应用特效：变暗并添加绿色边框
	m_webView->page()->runJavaScript(R"(
        var mapContainer = document.getElementById('map');
        if (mapContainer) {
            mapContainer.style.filter = 'brightness(0.6)';
            mapContainer.style.border = '5px solid green';
        }
    )");

	// 延迟800毫秒后截图并恢复样式
	QTimer::singleShot(800, this, [this]() {
		// 捕获截图
		QPixmap screenshot = m_webView->grab();

		// 恢复原始样式
		m_webView->page()->runJavaScript(R"(
            var mapContainer = document.getElementById('map');
            if (mapContainer) {
                mapContainer.style.filter = '';
                mapContainer.style.border = '';
            }
        )");

		// 保存截图
		QString fileName = QFileDialog::getSaveFileName(this,
			QStringLiteral("保存截图"),
			"",
			"PNG (*.png);;JPEG (*.jpg);;BMP (*.bmp)");

		if (!fileName.isEmpty()) {
			QString format = QFileInfo(fileName).suffix().toUpper();
			screenshot.save(fileName, format.toUtf8().constData());
			qDebug() << QStringLiteral("截图已保存为") << fileName;
		}
	});
}

