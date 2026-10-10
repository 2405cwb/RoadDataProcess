#include "TiledGraphicsView.h"
#include "VirtualImageSequence.h"
#include "ViewPerformanceRecorder.h"
#include "../../hnApplication/hnNavigationRefreshGate.h"
#include <QtTest>
#include <QScrollBar>
#include <QMutexLocker>
#include <QTableView>
#include <QStandardItemModel>
#include <QSortFilterProxyModel>
#include <QTemporaryDir>
#include <QSettings>
#include "../../hnConfigService/HnXRSettings.h"

struct hnRoadDiseaseInfo { double geometryOffset = 0.0; };
Q_DECLARE_METATYPE(hnRoadDiseaseInfo)
enum ProjectType { PROJECT_23D_TYPE, PROJECT_2D_TYPE, PROJECT_3D_TYPE };
struct TestProject
{
    ProjectType type = PROJECT_23D_TYPE;
    ProjectType getProjectType() const { return type; }
};
namespace hnApp
{
class hnDataManager
{
public:
    static hnDataManager* getDataManager() { static hnDataManager manager; return &manager; }
    TestProject project;
    TestProject* getCurrentProject() { return &project; }
};
}
// 复用生产列表方法，只隔离工程依赖；排序、筛选和数据模型均使用真实 Qt 模型。
class hnDiseaseListWidget : public QObject
{
    Q_OBJECT
public:
    QTableView* m_view = nullptr;
    hnDiseaseListWidget()
    {
        m_listNavigationTimer = new QTimer(this);
        m_listNavigationTimer->setSingleShot(true);
        connect(m_listNavigationTimer, &QTimer::timeout, this, [this]()
        {
            const QModelIndex index = m_pendingNavigationIndex;
            if (index.isValid()) slot_itemDoubleClicked(index);
        });
    }
    QTimer* m_listNavigationTimer = nullptr;
    QElapsedTimer m_listNavigationClock;
    QPersistentModelIndex m_pendingNavigationIndex;
    QVector<int> navigatedRows;
    void scheduleListNavigation(const QModelIndex& index);
    void slot_itemDoubleClicked(const QModelIndex& index)
    {
        m_listNavigationTimer->stop();
        m_pendingNavigationIndex = QPersistentModelIndex();
        m_listNavigationClock.start();
        navigatedRows.append(index.row());
    }
    QSortFilterProxyModel* sortDiseaseTypeModel = nullptr;
    int m_idColumn = 0;
    int m_centerMileColumn = 1;
    int m_prefetchDirection = 1;
    void publishPrefetchTargets();
    double diseaseJumpEncoderMile(double mile, const hnRoadDiseaseInfo& disease) const
    { return mile + disease.geometryOffset; }
signals:
    void signal_prefetchDiseaseMiles(const QVector<double>& miles, bool source2d);
};
#include "production-list.inc"
#include "production-navigation.inc"

class CountingSource : public ISequenceFrameSource
{
public:
    bool file = true;
    int delay = 30;
    QSize size = QSize(256, 256);
    QColor color = QColor(40, 170, 80);
    quint64 count = 100;
    quint64 frameCount() const override { return count; }
    bool requiresFullResolutionWhenIdle() const override { return file; }
    SequenceFrameDescriptor descriptor(quint64 index) const override
    {
        SequenceFrameDescriptor frame;
        frame.imageName = QStringLiteral("frame_%1").arg(index);
        frame.sourceKey = frame.imageName;
        frame.filePath = frame.imageName;
        frame.imageSize = size;
        return frame;
    }
    QImage decodeThumbnail(quint64 index, const QSize&) override
    {
        return decode(index, false);
    }
    QImage decodeFullImage(quint64 index) override { return decode(index, true); }
    int reads(int index, bool full = true)
    {
        QMutexLocker locker(&m_mutex);
        return m_counts.value(QStringLiteral("%1:%2").arg(index).arg(full));
    }
    int totalFullReads()
    {
        QMutexLocker locker(&m_mutex);
        int total = 0;
        for (auto it = m_counts.constBegin(); it != m_counts.constEnd(); ++it)
            if (it.key().endsWith(QStringLiteral(":1"))) total += it.value();
        return total;
    }
private:
    QImage decode(quint64 index, bool full)
    {
        {
            QMutexLocker locker(&m_mutex);
            ++m_counts[QStringLiteral("%1:%2").arg(index).arg(full)];
        }
        QThread::msleep(delay);
        QImage image(full ? size : QSize(64, 64), QImage::Format_RGB32);
        image.fill(color);
        return image;
    }
    QMutex m_mutex;
    QHash<QString, int> m_counts;
};

class NavigationTests : public QObject
{
    Q_OBJECT
private:
    void load(TiledGraphicsView& view, const QSharedPointer<CountingSource>& source)
    {
        view.resize(300, 280);
        view.show();
        SequenceLoadOptions options;
        options.decodedCacheBytes = 64LL * 1024 * 1024;
        options.maxDecodeJobs = 2;
        QVERIFY(view.loadVirtualSequence(source, options, LayoutOrientation::Vertical, false, false));
        view.resetTransform();
        view.scrollToImagePixel(QStringLiteral("frame_0"), 128, false);
    }
private slots:
    void thumbnailPreferenceDefaultsAndPersistsInUserConfiguration()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString configPath = directory.path() + QStringLiteral("/XRSetting.ini");
        QSettings fixture(configPath, QSettings::IniFormat);
        fixture.setValue(QStringLiteral("SETTING/DefaultPath"), QStringLiteral("test"));
        fixture.sync();
        HnXRSettings* settings = HnXRSettings::getInstance();
        settings->SetConfigFilePath(configPath);
        settings->Init();
        settings->readData();
        QVERIFY(!settings->useThumbnailPreview());
        QVERIFY(settings->saveUseThumbnailPreview(false));
        settings->readData();
        QVERIFY(!settings->useThumbnailPreview());
        QSettings saved(directory.path() + QStringLiteral("/Playback.ini"), QSettings::IniFormat);
        QVERIFY(!saved.value(QStringLiteral("View/UseThumbnailPreview"), true).toBool());
        QVERIFY(settings->saveUseThumbnailPreview(true));
        settings->readData();
        QVERIFY(settings->useThumbnailPreview());
    }
    void disabledThumbnailsUseOnlyFullImagesDuringNavigation()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource());
        source->file = false;
        QVERIFY(view.thumbnailPreviewEnabled());
        view.setThumbnailPreviewEnabled(false);
        load(view, source);
        view.verticalScrollBar()->setSliderDown(true);
        view.setNavigationPreviewActive(true);
        QTest::keyClick(&view, Qt::Key_Down);
        QTest::keyClick(&view, Qt::Key_Down);
        QVERIFY(!view.isNavigationPreviewActive());
        QVERIFY(view.sequenceShouldUseHighResolution(0.1));
        view.scrollToImagePixel(QStringLiteral("frame_70"), 128, false);
        QTRY_COMPARE(view.sequenceImageForPaint(70, false).size(), source->size);
        QCOMPARE(source->reads(70, false), 0);
        QCOMPARE(source->reads(0, false), 0);
        view.setThumbnailPreviewEnabled(true);
        QVERIFY(view.isNavigationPreviewActive());
        view.scrollToImagePixel(QStringLiteral("frame_90"), 128, false);
        QTRY_VERIFY(source->reads(90, false) > 0);
        view.setThumbnailPreviewEnabled(false);
        QTRY_COMPARE(view.sequenceImageForPaint(90, false).size(), source->size);
        QVERIFY(!view.isNavigationPreviewActive());
        view.verticalScrollBar()->setSliderDown(false);
    }
    void listRepeatsNavigateLatestAndDropRemovedTargets()
    {
        hnDiseaseListWidget list;
        QStandardItemModel model(10, 1);
        list.scheduleListNavigation(model.index(0, 0));
        QCOMPARE(list.navigatedRows, QVector<int>() << 0);
        list.scheduleListNavigation(model.index(1, 0));
        list.scheduleListNavigation(model.index(2, 0));
        list.scheduleListNavigation(model.index(3, 0));
        QTRY_COMPARE(list.navigatedRows.size(), 2);
        QCOMPARE(list.navigatedRows, QVector<int>() << 0 << 3);
        list.scheduleListNavigation(model.index(4, 0));
        model.removeRows(4, 1);
        QTest::qWait(100);
        QCOMPARE(list.navigatedRows, QVector<int>() << 0 << 3);
    }
    void diseaseRefreshIsThrottledNotPostponedUntilRelease()
    {
        hnNavigationRefreshGate gate;
        QVERIFY(gate.allowRefresh(true));
        int refreshes = 1;
        for (int i = 0; i < 14; ++i)
        {
            QTest::qWait(20);
            if (gate.allowRefresh(true)) ++refreshes;
        }
        QVERIFY(refreshes >= 3);
        QVERIFY(refreshes <= 5);
        QVERIFY(gate.allowRefresh(false));
        QVERIFY(!gate.wasDragging());
        QCOMPARE(gate.delayMs(), 0);
        QVERIFY(gate.allowRefresh(true));
        QVERIFY(!gate.allowRefresh(true));
        QVERIFY(gate.wasDragging());
        gate.reset();
        QVERIFY(gate.allowRefresh(true));
    }

    void performanceReportIsBoundedAndFlushedOnDestruction()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QString path;
        {
            ViewPerformanceRecorder recorder(directory.path(), QStringLiteral("2D"), QStringLiteral("test"));
            path = recorder.path();
            recorder.record(QStringLiteral("test_stage"), 10.0);
            recorder.record(QStringLiteral("test_stage"), 40.0);
            recorder.record(QStringLiteral("unavailable"), -1.0);
            for (int i = 0; i < 200; ++i)
            {
                recorder.sample(12.0, 3.0, 100, 0, 0);
                recorder.record(QStringLiteral("slow_stage"), 25.0);
            }
            QTest::qWait(120);
            QThread::msleep(200);
            QCoreApplication::processEvents();
            recorder.flush();
            recorder.record(QStringLiteral("after_flush"), 5.0);
        }
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QJsonParseError error;
        const QJsonObject report = QJsonDocument::fromJson(file.readAll(), &error).object();
        QCOMPARE(error.error, QJsonParseError::NoError);
        QCOMPARE(report.value(QStringLiteral("samples")).toArray().size(), 120);
        QVERIFY(report.value(QStringLiteral("slow_events")).toArray().size() <= 80);
        const QJsonObject stages = report.value(QStringLiteral("stages")).toObject();
        const QJsonObject stage = stages.value(QStringLiteral("test_stage")).toObject();
        QCOMPARE(stage.value(QStringLiteral("count")).toInt(), 2);
        QCOMPARE(stage.value(QStringLiteral("average_ms")).toDouble(), 25.0);
        QCOMPARE(stage.value(QStringLiteral("maximum_ms")).toDouble(), 40.0);
        QVERIFY(!stages.contains(QStringLiteral("unavailable")));
        QVERIFY(stages.contains(QStringLiteral("after_flush")));
        QVERIFY(stages.value(QStringLiteral("gui_timer_lateness")).toObject()
            .value(QStringLiteral("maximum_ms")).toDouble() >= 40.0);
    }

    void performanceRetentionLimitsCountBytesAndProtectsActiveReports()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QDir dir(directory.path());
        const QString unrelated = dir.filePath(QStringLiteral("view-user-notes.json"));
        QFile note(unrelated);
        QVERIFY(note.open(QIODevice::WriteOnly));
        note.write("keep");
        note.close();
        QString activePath;
        {
            ViewPerformanceRecorder active(directory.path(), QStringLiteral("3D"), QStringLiteral("test"));
            activePath = active.path();
            active.flush();
            QTest::qWait(100);
            active.flush();
            QTRY_VERIFY(QFile::exists(activePath));
            for (int i = 0; i < 60; ++i)
            {
                const QString name = QStringLiteral("view-20200101-000000-000-2D-%1.json")
                    .arg(QUuid::createUuid().toString().mid(1, 36));
                QFile report(dir.filePath(name));
                QVERIFY(report.open(QIODevice::WriteOnly));
                QCOMPARE(report.write("{}"), qint64(2));
            }
            ViewPerformanceLogRetention().prune(directory.path());
            QVERIFY(dir.entryList(QStringList() << QStringLiteral("view-*-2D-*.json")
                << QStringLiteral("view-*-3D-*.json"), QDir::Files).size() <= ViewPerformanceLogRetention::MaxFiles);
            QVERIFY(QFile::exists(activePath));
            ViewPerformanceLogRetention().prune(directory.path(), QDateTime::currentDateTimeUtc().addDays(8));
            QVERIFY(QFile::exists(activePath));
            QCOMPARE(dir.entryList(QStringList() << QStringLiteral("view-*-2D-*.json"), QDir::Files).size(), 0);
        }
        ViewPerformanceLogRetention().prune(directory.path(), QDateTime::currentDateTimeUtc().addDays(8));
        QVERIFY(!QFile::exists(activePath));
        QVERIFY(QFile::exists(unrelated));
        for (int i = 0; i < 3; ++i)
        {
            QFile report(dir.filePath(QStringLiteral("view-20200101-000000-000-2D-%1.json")
                .arg(QUuid::createUuid().toString().mid(1, 36))));
            QVERIFY(report.open(QIODevice::WriteOnly));
            const QByteArray bytes(8 * 1024 * 1024, 'x');
            QCOMPARE(report.write(bytes), qint64(bytes.size()));
        }
        ViewPerformanceLogRetention().prune(directory.path());
        qint64 totalBytes = 0;
        const QFileInfoList reports = dir.entryInfoList(QStringList() << QStringLiteral("view-*-2D-*.json"), QDir::Files);
        for (const QFileInfo& file : reports) totalBytes += file.size();
        QVERIFY(totalBytes <= ViewPerformanceLogRetention::MaxBytes);
        QCOMPARE(reports.size(), 2);
        QVERIFY(QFile::exists(unrelated));
    }

    void timedFileDecodeMatchesOriginalDecode()
    {
        QTemporaryDir directory;
        const QString path = QDir(directory.path()).filePath(QStringLiteral("frame.jpg"));
        QImage original(512, 256, QImage::Format_RGB32);
        original.fill(QColor(55, 120, 175));
        QVERIFY(original.save(path, "JPG"));
        auto source = FileSequenceFrameSource::create(QStringList() << path, original.size());
        QVERIFY(!source.isNull());
        qint64 readNs = -1, decodeNs = -1;
        const QImage timed = source->decodeFullImageTimed(0, readNs, decodeNs);
        QVERIFY(!timed.isNull());
        QCOMPARE(timed, source->decodeFullImage(0));
        QVERIFY(readNs >= 0);
        QVERIFY(decodeNs >= 0);
    }

    void navigationPreviewCoversLinkedAndNativeDragging()
    {
        TiledGraphicsView view;
        QVERIFY(!view.isNavigationPreviewActive());
        view.setNavigationPreviewActive(true);
        QVERIFY(view.isNavigationPreviewActive());
        view.setNavigationPreviewActive(false);
        QVERIFY(!view.isNavigationPreviewActive());
        view.verticalScrollBar()->setSliderDown(true);
        QVERIFY(view.isNavigationPreviewActive());
        view.verticalScrollBar()->setSliderDown(false);
        QVERIFY(!view.isNavigationPreviewActive());
    }

    void liveViewRecordsDecodeAndPaintStages()
    {
        QTemporaryDir directory;
        QString path;
        {
            TiledGraphicsView view;
            QSharedPointer<CountingSource> source(new CountingSource);
            load(view, source);
            view.beginPerformanceRecording(directory.path(), QStringLiteral("3D"), QStringLiteral("test"));
            path = view.performanceRecorder()->path();
            QTest::qWait(600);
            double fps, paintMs;
            qint64 hdMs, waitingMs;
            int pending;
            view.takeSequencePerformance(fps, paintMs, hdMs, pending, waitingMs);
            QVERIFY(hdMs >= source->delay);
        }
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto report = QJsonDocument::fromJson(file.readAll()).object();
        const auto stages = report.value(QStringLiteral("stages")).toObject();
        QVERIFY(stages.contains(QStringLiteral("hd_queue")));
        QVERIFY(stages.contains(QStringLiteral("hd_decode")));
        QVERIFY(stages.contains(QStringLiteral("hd_gui_delivery")));
        QVERIFY(stages.contains(QStringLiteral("paint")));
        QVERIFY(!stages.contains(QStringLiteral("hd_file_read")));
        QCOMPARE(report.value(QStringLiteral("samples")).toArray().size(), 1);
    }

    void performanceMeasuresPaintsAndVisibleHdRequests()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource);
        source->delay = 150;
        load(view, source);
        view.updateVisibleTiles();
        double fps = 0.0, paintMs = 0.0;
        qint64 hdMs = -1, waitingMs = 0;
        int pending = 0;
        view.takeSequencePerformance(fps, paintMs, hdMs, pending, waitingMs);
        QVERIFY(pending > 0);
        QVERIFY(waitingMs >= 0);
        QTest::qWait(800);
        view.viewport()->repaint();
        view.takeSequencePerformance(fps, paintMs, hdMs, pending, waitingMs);
        QVERIFY(fps > 0.0);
        QVERIFY(paintMs >= 0.0);
        QVERIFY(hdMs >= source->delay);
        QCOMPARE(pending, 0);
        QTest::qWait(300);
        view.takeSequencePerformance(fps, paintMs, hdMs, pending, waitingMs);
        QCOMPARE(fps, 0.0);
        QCOMPARE(paintMs, 0.0);
        view.clearImages();
        view.takeSequencePerformance(fps, paintMs, hdMs, pending, waitingMs);
        QCOMPARE(fps, 0.0);
        QCOMPARE(hdMs, qint64(-1));
        QCOMPARE(pending, 0);
    }

    void listTargetsFollowFilteredAndSortedRows()
    {
        qRegisterMetaType<QVector<double>>();
        QStandardItemModel model(6, 2);
        for (int row = 0; row < 6; ++row)
        {
            hnRoadDiseaseInfo disease;
            disease.geometryOffset = 0.5;
            model.setData(model.index(row, 0), row);
            model.setData(model.index(row, 0), QVariant::fromValue(disease), Qt::UserRole);
            model.setData(model.index(row, 1), row * 10.0);
        }
        QSortFilterProxyModel proxy;
        proxy.setSourceModel(&model);
        proxy.setFilterKeyColumn(0);
        proxy.setFilterRegExp(QRegExp(QStringLiteral("^[135]$")));
        proxy.sort(1, Qt::DescendingOrder);
        QTableView table;
        table.setModel(&proxy);
        table.setCurrentIndex(proxy.index(0, 0));
        hnDiseaseListWidget list;
        list.m_view = &table;
        list.sortDiseaseTypeModel = &proxy;
        QSignalSpy spy(&list, &hnDiseaseListWidget::signal_prefetchDiseaseMiles);
        list.publishPrefetchTargets();
        QCOMPARE(spy.count(), 1);
        QCOMPARE(qvariant_cast<QVector<double>>(spy.last().at(0)), QVector<double>({30.5, 10.5}));
        QVERIFY(spy.last().at(1).toBool());
        table.setCurrentIndex(proxy.index(1, 0));
        list.m_prefetchDirection = -1;
        list.publishPrefetchTargets();
        QCOMPARE(qvariant_cast<QVector<double>>(spy.last().at(0)), QVector<double>({50.5, 10.5}));
        hnApp::hnDataManager::getDataManager()->project.type = PROJECT_3D_TYPE;
        list.publishPrefetchTargets();
        QCOMPARE(qvariant_cast<QVector<double>>(spy.last().at(0)), QVector<double>({50.0, 10.0}));
        QVERIFY(!spy.last().at(1).toBool());
        table.setCurrentIndex(QModelIndex());
        list.publishPrefetchTargets();
        QVERIFY(qvariant_cast<QVector<double>>(spy.last().at(0)).isEmpty());
        hnApp::hnDataManager::getDataManager()->project.type = PROJECT_23D_TYPE;
    }
    void queuedCancellationDoesNotCancelRunning()
    {
        SequenceDecodeRequestState queued;
        QVERIFY(queued.cancelQueued());
        QVERIFY(!queued.begin());
        SequenceDecodeRequestState running;
        QVERIFY(running.begin());
        QVERIFY(!running.cancelQueued());
        QVERIFY(!running.begin());
    }
    void fileNavigationStartsHighResolutionImmediately()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource());
        load(view, source);
        QVERIFY(view.sequenceShouldUseHighResolution(0.2));
        QTRY_VERIFY(source->reads(0) > 0);
        QTRY_VERIFY(!view.sequenceImageForPaint(0, true).isNull());
        QCOMPARE(source->reads(0, false), 0);
        QCOMPARE(source->reads(0), 1);
        QTRY_VERIFY(source->reads(1) > 0);
        const QImage pixels = view.grab().toImage();
        QVERIFY(!pixels.isNull());
        QCOMPARE(pixels.pixelColor(pixels.width()/2, pixels.height()/2), source->color);
    }
    void sliderReleaseImmediatelyRestoresHighResolution()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource());
        load(view, source);
        view.verticalScrollBar()->setSliderDown(true);
        QVERIFY(!view.sequenceShouldUseHighResolution(1.0));
        view.verticalScrollBar()->setValue(view.verticalScrollBar()->maximum()/2);
        view.updateVisibleTiles();
        view.verticalScrollBar()->setSliderDown(false);
        QVERIFY(view.sequenceShouldUseHighResolution(0.1));
        const QStringList visible = view.visibleImageFileNames();
        QVERIFY(!visible.isEmpty());
        const int index = visible.first().mid(6).toInt();
        QTRY_VERIFY(source->reads(index) > 0);
    }
    void runningFrameIsNotDecodedAgainWhenBatchChanges()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource());
        source->delay = 150;
        load(view, source);
        QTRY_VERIFY(source->reads(0) > 0);
        for (int i = 0; i < 12; ++i)
        {
            view.scrollToImagePixel(QStringLiteral("frame_0"), i % 2 ? 230 : 20, false);
            view.sequenceImageForPaint(0, true);
        }
        QTRY_VERIFY(!view.sequenceImageForPaint(0, true).isNull());
        QCOMPARE(source->reads(0), 1);
    }
    void scrollbarActionsPublishUserNavigationAndLinkedPreview()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource());
        load(view, source);
        int navigationSignals = 0;
        connect(&view, &TiledGraphicsView::sigUserViewBottomAnchorChanged, this,
            [&navigationSignals](const TiledViewAnchor&) { ++navigationSignals; });
        view.verticalScrollBar()->setSliderDown(true);
        view.verticalScrollBar()->setValue(view.verticalScrollBar()->maximum()/2);
        QTRY_VERIFY(navigationSignals > 0);
        const int beforeRelease = navigationSignals;
        view.verticalScrollBar()->setSliderDown(false);
        QVERIFY(navigationSignals > beforeRelease);
        navigationSignals = 0;
        view.verticalScrollBar()->triggerAction(QAbstractSlider::SliderToMaximum);
        QTRY_VERIFY(navigationSignals > 0);
        view.setNavigationPreviewActive(true);
        QVERIFY(!view.sequenceShouldUseHighResolution(1.0));
        view.setNavigationPreviewActive(false);
        QVERIFY(view.sequenceShouldUseHighResolution(1.0));
    }
    void scrollbarDragUsesPreviewAndRestoresFullImage()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource());
        load(view, source);
        QTRY_VERIFY(!view.sequenceImageForPaint(0, true).isNull());
        view.verticalScrollBar()->setSliderDown(true);
        QVERIFY(!view.sequenceShouldUseHighResolution(1.0));
        view.scrollToImagePixel(QStringLiteral("frame_70"), 128, false);
        QTRY_VERIFY(source->reads(70, false) > 0);
        QTest::qWait(150);
        QCOMPARE(source->reads(70, true), 0);
        QCOMPARE(view.sequenceImageForPaint(70, true).size(), QSize(64, 64));
        view.verticalScrollBar()->setSliderDown(false);
        QTRY_VERIFY(source->reads(70, true) > 0);
        QTRY_COMPARE(view.sequenceImageForPaint(70, true).size(), source->size);
        QTest::qWait(400);
        view.setNavigationPreviewActive(true);
        QTRY_COMPARE(view.sequenceImageForPaint(70, true).size(), QSize(64, 64));
        view.setNavigationPreviewActive(false);
        QCOMPARE(view.sequenceImageForPaint(70, true).size(), source->size);
    }
    void explicitTargetsArePrefetchedWithoutMovingView()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource());
        load(view, source);
        QTest::qWait(100);
        const QPointF center = view.mapToScene(view.viewport()->rect().center());
        view.setSequencePrefetchTargets(QStringList() << "frame_40" << "frame_41" << "frame_40");
        QTRY_VERIFY(source->reads(40) > 0);
        QTRY_VERIFY(source->reads(41) > 0);
        QCOMPARE(view.mapToScene(view.viewport()->rect().center()), center);
        view.scrollToImagePixel(QStringLiteral("frame_40"), 128, false);
        QTRY_VERIFY(!view.sequenceImageForPaint(40, true).isNull());
        QCOMPARE(source->reads(40), 1);
    }
    void hiddenViewDoesNotScheduleImagesAndResumes()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource());
        load(view, source);
        QTest::qWait(100);
        view.setBrowseSuspended(true);
        view.scrollToImagePixel(QStringLiteral("frame_80"), 128, false);
        view.setSequencePrefetchTargets(QStringList() << "frame_80");
        view.updateVisibleTiles();
        QTest::qWait(250);
        QCOMPARE(source->reads(80), 0);
        QCOMPARE(source->reads(80, false), 0);
        view.setBrowseSuspended(false);
        QTRY_VERIFY(source->reads(80) > 0);
    }
    void rapidNavigationKeepsHighResolutionInDrawingMode()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource());
        load(view, source);
        QTest::keyClick(&view, Qt::Key_Down);
        QVERIFY(!view.isNavigationPreviewActive());
        QTest::keyClick(&view, Qt::Key_Down);
        QVERIFY(view.isNavigationPreviewActive());
        view.setNavigationHighResolutionGuard([]() { return true; });
        QVERIFY(!view.isNavigationPreviewActive());
        QVERIFY(view.sequenceShouldUseHighResolution(1.0));
        view.setNavigationHighResolutionGuard([]() { return false; });
        QTest::qWait(500);
        QVERIFY(!view.isNavigationPreviewActive());
    }
    void reloadRejectsOldSequenceResults()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> oldSource(new CountingSource());
        oldSource->delay = 150;
        load(view, oldSource);
        QTRY_VERIFY(oldSource->reads(0) > 0);
        QSharedPointer<CountingSource> newSource(new CountingSource());
        newSource->color = QColor(190, 40, 70);
        load(view, newSource);
        QTRY_VERIFY(!view.sequenceImageForPaint(0, true).isNull());
        QTest::qWait(250);
        QCOMPARE(view.sequenceImageForPaint(0, true).pixelColor(20, 20), newSource->color);
    }
    void actualJpegFilesRenderAtOriginalResolution()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QStringList paths;
        QImage original(512, 256, QImage::Format_RGB32);
        original.fill(QColor(120, 80, 40));
        for (int i = 0; i < 4; ++i)
        {
            const QString path = directory.path() + QStringLiteral("/image_%1.jpg").arg(i);
            QVERIFY(original.save(path, "JPG", 95));
            paths.append(path);
        }
        QSharedPointer<FileSequenceFrameSource> source = FileSequenceFrameSource::create(paths, original.size());
        QVERIFY(!source.isNull());
        TiledGraphicsView view;
        view.resize(500, 280);
        view.show();
        QVERIFY(view.loadVirtualSequence(source, SequenceLoadOptions(), LayoutOrientation::VerticalReverse, true, true));
        view.scrollToImagePixel(QStringLiteral("image_1"), 128, false);
        QTRY_VERIFY(!view.sequenceImageForPaint(1, true).isNull());
        const QImage decoded = view.sequenceImageForPaint(1, true);
        QCOMPARE(decoded.size(), original.size());
        QVERIFY(qAbs(decoded.pixelColor(20, 20).red() - 120) <= 2);
        QVERIFY(view.sequenceHorizontalMirror());
        QVERIFY(view.sequenceVerticalMirror());
    }
    void brightnessChangeRejectsOldAdjustedResults()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource());
        source->delay = 120;
        load(view, source);
        QTRY_VERIFY(source->reads(0) > 0);
        ImageDisplayAdjustments adjustments;
        adjustments.brightness = 20;
        view.setImageAdjustments(adjustments);
        QTRY_VERIFY(!view.sequenceImageForPaint(0, true).isNull());
        QCOMPARE(view.sequenceImageForPaint(0, true).pixelColor(20, 20), QColor(60, 190, 100));
    }
    void backgroundRequestsRespectDecodedMemoryBudget()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource());
        source->size = QSize(1024, 2048);
        load(view, source);
        QStringList targets;
        for (int i = 40; i < 70; ++i) targets << QStringLiteral("frame_%1").arg(i);
        view.setSequencePrefetchTargets(targets);
        QTest::qWait(800);
        QVERIFY(source->totalFullReads() <= 9);
        QVERIFY(!view.sequenceImageForPaint(0, true).isNull());
    }
    void packQualityPolicyIsUnchanged()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource());
        source->file = false;
        load(view, source);
        QVERIFY(!view.sequenceShouldUseHighResolution(1.0));
        QTest::qWait(400);
        QVERIFY(view.sequenceShouldUseHighResolution(1.0));
        QVERIFY(!view.sequenceShouldUseHighResolution(0.2));
    }
    void largeSequenceOnlyDecodesViewportWindow()
    {
        TiledGraphicsView view;
        QSharedPointer<CountingSource> source(new CountingSource());
        source->count = 100000;
        load(view, source);
        QCOMPARE(view.imageCount(), 100000);
        QTest::qWait(250);
        QVERIFY(source->totalFullReads() < 30);
        view.scrollToImagePixel(QStringLiteral("frame_99990"), 128, false);
        QTRY_VERIFY(!view.sequenceImageForPaint(99990, true).isNull());
        QVERIFY(source->totalFullReads() < 60);
    }
};
QTEST_MAIN(NavigationTests)
#include "main.moc"
