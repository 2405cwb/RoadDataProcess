#include "hnImageAssembler.h"
#include "hnAssemblyIO.h"
#include "hnAssemblyReplaceService.h"
#include "hnAssemblyReport.h"
#include "hnAssemblyHostGuard.h"
#include "hnAssemblyBrightnessWidget.h"
#include <QDoubleSpinBox>
#include <QTreeWidget>
#include <QSlider>
#include <QSpinBox>
#include <QToolButton>
#include <QWheelEvent>
#include <QImageReader>
#include <QTimer>
#include <QMessageBox>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include "hnImageStitchingDialog.h"
#include <QtTest>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QPushButton>
#include <QProgressBar>
#include <QLabel>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTextCodec>
#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#endif

class hnAssemblerTests : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase();
    void pixelMapping();
    void boundaries();
    void timeAverage();
    void batchAndOverwrite();
    void segmentedFrameNumbers();
    void configEncodings();
    void missingAndCorrupt();
    void duplicatesAndConfig();
    void lockedOutputIsPreserved();
    void cancellation();
    void windowCloseDuringWork();
    void replaceSuccessAndRepeat();
    void replaceRejectsUnsafeData();
    void replaceRollbackFailures();
    void replaceCleanupAndRecovery();
    void replaceInterruptedMoves();
    void replaceCancellationAndChanges();
    void replaceIndependentProjects();
    void replaceInvalidOutputs();
    void replaceCancelDuringCommit();
    void replaceLockedDirectory();
    void replaceRecoveryJournalFailure();
    void replaceSourceChangesDuringMoves();
    void replaceSdkCancelBeforeSwap();
    void performanceCountersAndOptOut();
    void performanceReplacementAndReport();
    void performanceFailedAndCanceledTasks();
    void replacementProgressStages();
    void cancelDuringValidation();
    void windowShowsCurrentStage();
    void resumePartialAndReplaceFailure();
    void resumeOnlyDirectoryRetry();
    void resumeMissingChangedAndParameters();
    void resumeSizeMismatchAndOptOut();
    void resumeMultipleProjects();
    void backupInterruptedMoves();
    void backupInterruptedPreparation();
    void backupCancelDuringCopy();
    void hostGuardTargets();
    void dialogRejectsLoadedProject();
    void dialogClosesLoadedProject();
    void dialogEscapeDuringWork();
    void modalCloseDuringWork();
    void brightnessPixelsAndSettings();
    void brightnessResumeAndBatch();
    void brightnessProjectEditor();
    void stitchedPreviewPixels();
    void stitchedPreviewBrowsing();
    void brightnessPartialResume();
    void stitchingLivePlayback();
    void rebuildFromBackup();
    void rebuildMissingAndCanceled();
    void rebuildRollbackAndRecovery();
    void rebuildDialog();

private:
    bool createProject(const QString &qstrRoot, int nFrames, const QByteArray &config);
    bool prepareReplacement(const QString &root);
    hnAssemblyProject completedProject(const QString &root, bool fromBackup = false);
    QImage pattern(int nWidth, int nHeight, int nBase);
    QString framePath(const QString &qstrRoot, int nCamera, int nFrame);
    bool writeBytes(const QString &qstrPath, const QByteArray &bytes);
    QByteArray readBytes(const QString &qstrPath);
};

// 直接测试目录事务时，模拟写入器交付的成功文件元数据。
hnAssemblyProject hnAssemblerTests::completedProject(const QString &root, bool fromBackup)
{
    hnAssemblyProject project = hnAssemblyIO().inspectProject(root, true, fromBackup);
    QDir left(QDir(root).filePath(fromBackup ? QStringLiteral("RoadImg/原始数据/Camera0") : QStringLiteral("RoadImg/Camera0")));
    for (auto it = project.leftFrames.constBegin(); it != project.leftFrames.constEnd(); it++)
    {
        QString relative = left.relativeFilePath(it.value().qstrPath);
        QFileInfo info(QDir(project.qstrOutput).filePath(relative));
        if (info.isFile())
        {
            project.completedOutputs.insert(relative, QString::number(info.size()) + QLatin1Char(':') +
                QString::number(info.lastModified().toMSecsSinceEpoch()));
        }
    }
    return project;
}

void hnAssemblerTests::initTestCase()
{
    qRegisterMetaType<hnAssemblyProgress>("hnAssemblyProgress");
    QApplication::setQuitOnLastWindowClosed(false);
}

void hnAssemblerTests::brightnessPixelsAndSettings()
{
    hnAssemblyBrightness value(1.5, 0.5);
    QImage source = pattern(7, 4, 100);
    QImage original = source.copy();
    QImage bright = value.adjust(source, value.leftGain);
    QVERIFY(!bright.isNull());
    QCOMPARE(source, original);
    for (int y = 0; y < source.height(); ++y)
        for (int x = 0; x < source.width(); ++x)
            QVERIFY(qAbs(int(bright.constScanLine(y)[x]) - qMin(255, qRound(source.constScanLine(y)[x] * 1.5))) <= 1);
    QCOMPARE(value.adjust(source, 1.0), source);
    QVERIFY(value.adjust(source, 0.0).isNull());
    QVERIFY(value.adjust(QImage(), 1.0).isNull());
    QTemporaryDir temp;
    QString error;
    QVERIFY(value.save(temp.path(), &error));
    hnAssemblyBrightness restored;
    QVERIFY(restored.load(temp.path(), &error));
    QCOMPARE(restored.leftGain, 1.5); QCOMPARE(restored.rightGain, 0.5);
    QVERIFY(writeBytes(QDir(temp.path()).filePath("ImageStitching.json"), "{bad}"));
    QVERIFY(!restored.load(temp.path(), &error));
    QCOMPARE(restored.leftGain, 1.5);
}

void hnAssemblerTests::brightnessResumeAndBatch()
{
    QTemporaryDir temp;
    QString a = QDir(temp.path()).filePath("A"), b = QDir(temp.path()).filePath("B");
    QVERIFY(createProject(a, 3, "[Cam]\nDiffValue=1\nRightStartX=1\n"));
    QVERIFY(createProject(b, 3, "[Cam]\nDiffValue=1\nRightStartX=1\n"));
    hnAssemblyOptions options;
    options.qstrInputDirectory = temp.path(); options.bReplaceOriginal = false;
    options.projectBrightness.insert(a, hnAssemblyBrightness(1.5, 0.5));
    options.projectBrightness.insert(b, hnAssemblyBrightness(0.5, 1.5));
    hnImageAssembler assembler;
    hnAssemblyResult first = assembler.run(options);
    QCOMPARE(first.nCompleted, 6); QCOMPARE(first.nResumed, 0); QCOMPARE(first.nSkipped, 0);
    QImage left, right, next, expected;
    QString pixelError; bool black = false;
    hnAssemblyIO io;
    QVERIFY(io.readGray(framePath(a, 0, 0), &left, &pixelError));
    QVERIFY(io.readGray(framePath(a, 1, 0), &right, &pixelError));
    QVERIFY(io.readGray(framePath(a, 1, 1), &next, &pixelError));
    hnAssemblyBrightness gains(1.5, 0.5);
    QVERIFY(assembler.assemble(gains.adjust(left, 1.5), gains.adjust(right, 0.5), gains.adjust(next, 0.5), 1, 1, &expected, &black, &pixelError));
    QString relative = QDir(QDir(a).filePath("RoadImg/Camera0")).relativeFilePath(framePath(a, 0, 0));
    QImage actual(QDir(a).filePath("RoadImg/AssemblingImg/" + relative));
    actual = actual.convertToFormat(QImage::Format_Grayscale8);
    QCOMPARE(actual.size(), expected.size());
    int totalError = 0;
    for (int y = 0; y < expected.height(); ++y)
        for (int x = 0; x < expected.width(); ++x) totalError += qAbs(int(expected.constScanLine(y)[x]) - int(actual.constScanLine(y)[x]));
    QVERIFY(totalError < expected.width() * expected.height() * 3);
    hnAssemblyResult second = assembler.run(options);
    QCOMPARE(second.nCompleted, 6); QCOMPARE(second.nFailedProjects, 0);
    QCOMPARE(second.nResumed, 6);
    options.projectBrightness[a] = hnAssemblyBrightness();
    hnAssemblyResult changed = assembler.run(options);
    QCOMPARE(changed.nCompleted, 6); QCOMPARE(changed.nResumed, 6);
    QString error;
    hnAssemblyBrightness stored;
    QVERIFY(stored.load(b, &error)); QCOMPARE(stored.rightGain, 1.5);
    hnAssemblyResult interrupted = assembler.run(options);
    QCOMPARE(interrupted.nResumed, 6); QCOMPARE(interrupted.nCompleted, 6);
    QString c = QDir(temp.path()).filePath("C");
    QVERIFY(prepareReplacement(c));
    QByteArray originalConfig = readBytes(QDir(c).filePath("RoadImg/Camera0/LineCamSetting.ini"));
    options.qstrInputDirectory = c; options.bReplaceOriginal = true;
    options.projectBrightness.insert(c, hnAssemblyBrightness(1.2, 0.9));
    hnAssemblyResult replaced = assembler.run(options);
    QCOMPARE(replaced.nReplacedProjects, 1); QCOMPARE(replaced.nFailedProjects, 0);
    QCOMPARE(readBytes(QDir(c).filePath(QStringLiteral("RoadImg/原始数据/Camera0/LineCamSetting.ini"))), originalConfig);
    QVERIFY(stored.load(c, &error)); QCOMPARE(stored.leftGain, 1.2);
    hnAssemblyResult repeated = assembler.run(options);
    QCOMPARE(repeated.nCompleted, 0); QCOMPARE(repeated.nReplacedProjects, 1);
}

void hnAssemblerTests::brightnessProjectEditor()
{
    QTemporaryDir temp;
    QString a = QDir(temp.path()).filePath("A"), b = QDir(temp.path()).filePath("B");
    QVERIFY(createProject(a, 2, "[Cam]\nDiffValue=0\nRightStartX=1\n"));
    QVERIFY(createProject(b, 2, "[Cam]\nDiffValue=0\nRightStartX=1\n"));
    hnAssemblyBrightnessWidget editor;
    editor.resize(1000, 350); editor.show(); editor.loadDirectory(temp.path());
    QTreeWidget *list = editor.findChild<QTreeWidget *>("brightnessProjects");
    QDoubleSpinBox *left = editor.findChild<QDoubleSpinBox *>("leftGain");
    QDoubleSpinBox *right = editor.findChild<QDoubleSpinBox *>("rightGain");
    QVERIFY(list && left && right); QCOMPARE(list->topLevelItemCount(), 2);
    left->setValue(1.35); right->setValue(0.8);
    QVERIFY(QMetaObject::invokeMethod(&editor, "applyAll"));
    QCOMPARE(editor.settings().value(b).leftGain, 1.35);
    list->setCurrentItem(list->topLevelItem(1));
    right->setValue(0.95);
    list->setCurrentItem(list->topLevelItem(0));
    QCOMPARE(right->value(), 0.8);
    QCOMPARE(editor.settings().value(b).rightGain, 0.95);
    QVERIFY(QMetaObject::invokeMethod(&editor, "saveSettings"));
    hnAssemblyBrightness stored; QString error;
    QVERIFY(stored.load(b, &error)); QCOMPARE(stored.rightGain, 0.95);
    QTest::qWait(150);
    editor.grab().save(QDir(QCoreApplication::applicationDirPath()).filePath("brightness-editor.png"));
    hnImageStitchingDialog dialog;
    dialog.setInputDirectory(temp.path()); dialog.show(); QTest::qWait(150);
    dialog.grab().save(QDir(QCoreApplication::applicationDirPath()).filePath("brightness-dialog.png"));
    dialog.resize(900, 680); QTest::qWait(100);
    QCOMPARE(dialog.size(), QSize(900, 680));
    dialog.grab().save(QDir(QCoreApplication::applicationDirPath()).filePath("brightness-dialog-small.png"));
}

void hnAssemblerTests::stitchedPreviewPixels()
{
    QTemporaryDir temp;
    QVERIFY(createProject(temp.path(), 3, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnAssemblyBrightness brightness(1.4, 0.65);
    hnAssemblyPreview preview = hnReadAssemblyPreview(hnAssemblyPreview(), temp.path(), 0, 1, brightness);
    QVERIFY2(preview.error.isEmpty(), qPrintable(preview.error));
    QCOMPARE(preview.output.size(), QSize(52, 24)); QVERIFY(!preview.blackFilled);
    QImage left, right, next, expected;
    QString error; bool black = false;
    hnAssemblyIO io; hnImageAssembler assembler;
    QVERIFY(io.readGray(framePath(temp.path(), 0, 0), &left, &error));
    QVERIFY(io.readGray(framePath(temp.path(), 1, 0), &right, &error));
    QVERIFY(io.readGray(framePath(temp.path(), 1, 1), &next, &error));
    QVERIFY(assembler.assemble(brightness.adjust(left, 1.4), brightness.adjust(right, 0.65),
        brightness.adjust(next, 0.65), 3, 12, &expected, &black, &error));
    QCOMPARE(preview.output, expected);
    hnAssemblyPreview changed = hnReadAssemblyPreview(preview, temp.path(), 0, 1, hnAssemblyBrightness());
    QCOMPARE(changed.left, preview.left); QCOMPARE(changed.right, preview.right);
    QVERIFY(assembler.assemble(left, right, next, 3, 12, &expected, &black, &error));
    QCOMPARE(changed.output, expected);
    hnAssemblyPreview last = hnReadAssemblyPreview(changed, temp.path(), 2, 1, brightness);
    QVERIFY(last.error.isEmpty()); QVERIFY(last.blackFilled);
    for (int y = 0; y < 3; ++y)
        for (int x = 32; x < 52; ++x) QCOMPARE(last.output.constScanLine(y)[x], uchar(0));
    // 分段末帧必须使用下一分段的 000，不得跳到不连续的帧号。
    for (int camera = 0; camera < 2; ++camera)
    {
        QString segment = QDir(temp.path()).filePath(QStringLiteral("RoadImg/Camera%1/Image_0001").arg(camera));
        QVERIFY(QDir().mkpath(segment));
        QVERIFY(QFile::rename(framePath(temp.path(), camera, 2), QDir(segment).filePath("000_120000002.jpg")));
    }
    hnAssemblyPreview boundary = hnReadAssemblyPreview(hnAssemblyPreview(), temp.path(), 1, 2, brightness);
    QVERIFY(boundary.error.isEmpty()); QVERIFY(!boundary.blackFilled); QVERIFY(!boundary.nextRight.isNull());
    QVERIFY(QFile::remove(framePath(temp.path(), 1, 1)));
    hnAssemblyPreview missing = hnReadAssemblyPreview(hnAssemblyPreview(), temp.path(), 1, 3, brightness);
    QVERIFY(!missing.error.isEmpty()); QVERIFY(missing.output.isNull());
    QVERIFY(writeBytes(QDir(temp.path()).filePath("RoadImg/Camera1/LineCamSetting.ini"), "bad config"));
    hnAssemblyPreview invalid = hnReadAssemblyPreview(hnAssemblyPreview(), temp.path(), 0, 4, brightness);
    QVERIFY(!invalid.error.isEmpty()); QVERIFY(invalid.output.isNull());
}

void hnAssemblerTests::stitchedPreviewBrowsing()
{
    QTemporaryDir temp;
    QString a = QDir(temp.path()).filePath("A"), b = QDir(temp.path()).filePath("B");
    QVERIFY(createProject(a, 4, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    QVERIFY(createProject(b, 2, "[Cam]\nDiffValue=0\nRightStartX=0\n"));
    hnAssemblyBrightnessWidget editor;
    editor.resize(1000, 400); editor.show();
    QSignalSpy updates(&editor, SIGNAL(previewChanged()));
    editor.loadDirectory(temp.path());
    QSlider *frames = editor.findChild<QSlider *>("frameSlider");
    QSpinBox *number = editor.findChild<QSpinBox *>("frameNumber");
    QLabel *image = editor.findChild<QLabel *>("stitchedPreview");
    QTreeWidget *projects = editor.findChild<QTreeWidget *>("brightnessProjects");
    QToolButton *previous = editor.findChild<QToolButton *>("previousFrame");
    QToolButton *next = editor.findChild<QToolButton *>("nextFrame");
    QDoubleSpinBox *gain = editor.findChild<QDoubleSpinBox *>("rightGain");
    QVERIFY(frames && number && image && projects && previous && next && gain);
    QTRY_VERIFY(!updates.isEmpty());
    QCOMPARE(frames->maximum(), 3); QVERIFY(!previous->isEnabled()); QVERIFY(next->isEnabled());
    QVERIFY(image->pixmap() && !image->pixmap()->isNull());
    updates.clear(); next->click(); QTRY_VERIFY(!updates.isEmpty()); QCOMPARE(number->value(), 2);
    updates.clear(); frames->setValue(3); QTRY_VERIFY(!updates.isEmpty()); QVERIFY(!next->isEnabled());
    QWheelEvent wheel(QPointF(10, 10), QPointF(10, 10), QPoint(), QPoint(0, 120), 120, Qt::Vertical, Qt::NoButton, Qt::NoModifier);
    updates.clear(); QApplication::sendEvent(image, &wheel); QTRY_VERIFY(!updates.isEmpty()); QCOMPARE(number->value(), 3);
    updates.clear(); gain->setValue(1.2); gain->setValue(0.7); frames->setValue(0); frames->setValue(2);
    QTRY_VERIFY(!updates.isEmpty()); QCOMPARE(number->value(), 3); QCOMPARE(editor.settings().value(a).rightGain, 0.7);
    updates.clear(); projects->setCurrentItem(projects->topLevelItem(1));
    projects->setCurrentItem(projects->topLevelItem(0)); projects->setCurrentItem(projects->topLevelItem(1));
    QTRY_VERIFY(!updates.isEmpty()); QCOMPARE(frames->maximum(), 1); QCOMPARE(number->value(), 1);
    updates.clear(); projects->setCurrentItem(projects->topLevelItem(0)); QTRY_VERIFY(!updates.isEmpty());
    QCOMPARE(number->value(), 3); QCOMPARE(gain->value(), 0.7);
    // 关闭时后台读取只持有值对象，不能引用已销毁窗口。
    hnAssemblyBrightnessWidget *closing = new hnAssemblyBrightnessWidget;
    closing->loadDirectory(temp.path()); QTest::qWait(65); delete closing;
    QTest::qWait(100);
    QString invalid = QDir(temp.path()).filePath("Bad");
    QVERIFY(createProject(invalid, 1, "bad config"));
    updates.clear(); editor.loadDirectory(invalid); QTRY_VERIFY(!updates.isEmpty());
    QVERIFY(!image->pixmap() || image->pixmap()->isNull());
    int count = updates.count(); QTest::qWait(200); QCOMPARE(updates.count(), count);
}

void hnAssemblerTests::brightnessPartialResume()
{
    QTemporaryDir temp;
    QVERIFY(createProject(temp.path(), 12, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnAssemblyOptions options;
    options.qstrInputDirectory = temp.path(); options.bReplaceOriginal = false; options.nWriterThreads = 1;
    options.projectBrightness.insert(temp.path(), hnAssemblyBrightness(1.3, 0.8));
    hnImageAssembler assembler;
    int stopAfter = 3;
    connect(&assembler, &hnImageAssembler::progressChanged, &assembler, [&](const hnAssemblyProgress &progress)
    {
        if (stopAfter > 0 && progress.nCompleted >= stopAfter) assembler.requestCancel();
    });
    hnAssemblyResult partial = assembler.run(options);
    QVERIFY(partial.bCanceled); QCOMPARE(partial.nCompleted, 3);
    stopAfter = 0; assembler.resetCancel();
    hnAssemblyResult resumed = assembler.run(options);
    QCOMPARE(resumed.nCompleted, 12); QCOMPARE(resumed.nResumed, partial.nCompleted);
    QCOMPARE(resumed.nSkipped, 0);
    options.projectBrightness[temp.path()] = hnAssemblyBrightness(1.5, 0.9);
    stopAfter = 2;
    hnAssemblyResult changed = assembler.run(options);
    QVERIFY(changed.bCanceled); QCOMPARE(changed.nResumed, 2); QCOMPARE(changed.nCompleted, 2);
    options.projectBrightness[temp.path()] = hnAssemblyBrightness(1.3, 0.8);
    stopAfter = 0; assembler.resetCancel();
    hnAssemblyResult mixed = assembler.run(options);
    QCOMPARE(mixed.nCompleted, 12); QCOMPARE(mixed.nResumed, 12);
    hnAssemblyResult crashRetry = assembler.run(options);
    QCOMPARE(crashRetry.nResumed, 12);
    QVERIFY(writeBytes(QDir(temp.path()).filePath("RoadImg/Camera1/LineCamSetting.ini"), "[Cam]\nDiffValue=2\nRightStartX=12\n"));
    hnAssemblyResult geometry = assembler.run(options);
    QCOMPARE(geometry.nCompleted, 12); QCOMPARE(geometry.nResumed, 12);
}

void hnAssemblerTests::stitchingLivePlayback()
{
    QTemporaryDir temp;
    QVERIFY(prepareReplacement(temp.path()));
    hnImageStitchingDialog dialog;
    dialog.setInputDirectory(temp.path()); dialog.show();
    hnAssemblyBrightnessWidget *editor = dialog.findChild<hnAssemblyBrightnessWidget *>();
    QDoubleSpinBox *gain = dialog.findChild<QDoubleSpinBox *>("leftGain");
    QSlider *frames = dialog.findChild<QSlider *>("frameSlider");
    QTreeWidget *projects = dialog.findChild<QTreeWidget *>("brightnessProjects");
    QPushButton *start = dialog.findChild<QPushButton *>("assemblyStart");
    QPushButton *apply = dialog.findChild<QPushButton *>("applyBrightnessAll");
    QPushButton *save = dialog.findChild<QPushButton *>("saveBrightness");
    QLabel *image = dialog.findChild<QLabel *>("stitchedPreview");
    QVERIFY(editor && gain && frames && projects && start && apply && save && image);
    gain->setValue(1.25);
    bool sawLiveOutput = false;
    connect(editor, &hnAssemblyBrightnessWidget::previewChanged, &dialog, [&]()
    {
        if (!gain->isEnabled() && image->pixmap() && !image->pixmap()->isNull()) sawLiveOutput = true;
    });
    QVERIFY(QMetaObject::invokeMethod(&dialog, "start"));
    QVERIFY(editor->isEnabled()); QVERIFY(!gain->isEnabled()); QVERIFY(!frames->isEnabled());
    QVERIFY(!projects->isEnabled()); QVERIFY(!apply->isEnabled()); QVERIFY(!save->isEnabled());
    hnAssemblyBrightness before = editor->settings().value(temp.path());
    QVERIFY(QMetaObject::invokeMethod(editor, "applyAll"));
    QVERIFY(QMetaObject::invokeMethod(editor, "saveSettings"));
    QCOMPARE(editor->settings().value(temp.path()).leftGain, before.leftGain);
    QTRY_VERIFY(start->isEnabled()); QVERIFY(sawLiveOutput); QVERIFY(gain->isEnabled());
    QVERIFY(image->pixmap() && !image->pixmap()->isNull());
    QImage last = image->pixmap()->toImage(); QTest::qWait(200);
    QVERIFY(image->pixmap()); QCOMPARE(image->pixmap()->toImage(), last);
    // 播放信号必须来自已经原子保存的 JPEG，并能保持完整长宽比。
    QTemporaryDir raw;
    QVERIFY(createProject(raw.path(), 4, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnImageAssembler assembler; QSignalSpy output(&assembler, SIGNAL(imageReady(QImage,QString)));
    hnAssemblyOptions options; options.qstrInputDirectory = raw.path(); options.bReplaceOriginal = false; options.bPreview = true; options.nWriterThreads = 1;
    hnAssemblyResult result = assembler.run(options);
    QCOMPARE(result.nCompleted, 4); QVERIFY(!output.isEmpty());
    QImage live = qvariant_cast<QImage>(output.last().at(0));
    QImageReader reader(QDir(raw.path()).filePath("RoadImg/AssemblingImg/Image_0000/" + QFileInfo(framePath(raw.path(), 0, 3)).fileName()));
    reader.setScaledSize(QSize(52, 24).scaled(1600, 900, Qt::KeepAspectRatio));
    QCOMPARE(live, reader.read());
}

QImage hnAssemblerTests::pattern(int nWidth, int nHeight, int nBase)
{
    // 每个像素有可识别的行列数值，检查补边是否反序、错行或裁错列。
    QImage image(nWidth, nHeight, QImage::Format_Grayscale8);
    image.fill(0);
    for (int y = 0; y < nHeight; y++)
    {
        for (int x = 0; x < nWidth; x++)
        {
            image.scanLine(y)[x] = static_cast<uchar>((nBase + y * 7 + x) % 256);
        }
    }
    return image;
}

QString hnAssemblerTests::framePath(const QString &qstrRoot, int nCamera, int nFrame)
{
    return QDir(qstrRoot).filePath(QStringLiteral("RoadImg/Camera%1/Image_0000/%2_120000000.jpg")
                                 .arg(nCamera).arg(nFrame, 3, 10, QLatin1Char('0')));
}

bool hnAssemblerTests::writeBytes(const QString &qstrPath, const QByteArray &bytes)
{
    QFile file(qstrPath);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

QByteArray hnAssemblerTests::readBytes(const QString &qstrPath)
{
    QFile file(qstrPath);
    if (!file.open(QIODevice::ReadOnly))
    {
        return QByteArray();
    }
    return file.readAll();
}

bool hnAssemblerTests::createProject(const QString &qstrRoot, int nFrames, const QByteArray &config)
{
    for (int c = 0; c < 2; c++)
    {
        if (!QDir().mkpath(QDir(qstrRoot).filePath(QStringLiteral("RoadImg/Camera%1/Image_0000").arg(c))))
        {
            return false;
        }
        for (int i = 0; i < nFrames; i++)
        {
            if (!pattern(32, 24, c * 20 + i * 40).save(framePath(qstrRoot, c, i), "JPG", 100))
            {
                return false;
            }
        }
    }
    return writeBytes(QDir(qstrRoot).filePath(QStringLiteral("RoadImg/Camera1/LineCamSetting.ini")), config);
}

void hnAssemblerTests::pixelMapping()
{
    hnImageAssembler assembler;
    QImage left = pattern(4, 5, 10);
    QImage right = pattern(6, 5, 60);
    QImage next = pattern(6, 5, 160);
    QImage output;
    QString qstrError;
    bool bBlack = false;
    QVERIFY(assembler.assemble(left, right, next, 2, 3, &output, &bBlack, &qstrError));
    QCOMPARE(output.size(), QSize(7, 5));
    QVERIFY(!bBlack);
    for (int y = 0; y < 5; y++)
    {
        for (int x = 0; x < 4; x++)
        {
            QCOMPARE(output.constScanLine(y)[x], left.constScanLine(y)[x]);
        }
    }
    // 明确列出预期源行，避免测试仅照抄实现的偏移表达式。
    const int rows[5] = {3, 4, 0, 1, 2};
    for (int y = 0; y < 5; y++)
    {
        const QImage *pSource = &right;
        if (y < 2)
        {
            pSource = &next;
        }
        for (int x = 0; x < 3; x++)
        {
            QCOMPARE(output.constScanLine(y)[x + 4], pSource->constScanLine(rows[y])[x + 3]);
        }
    }
    QVERIFY(assembler.assemble(left, right, next, 2, 3, &left, &bBlack, &qstrError));
    QCOMPARE(left, output);
}

void hnAssemblerTests::boundaries()
{
    hnImageAssembler assembler;
    QImage left = pattern(4, 5, 10);
    QImage right = pattern(6, 5, 80);
    QImage output;
    QString qstrError;
    bool bBlack = false;
    QVERIFY(assembler.assemble(left, right, QImage(), 2, 3, &output, &bBlack, &qstrError));
    QVERIFY(bBlack);
    for (int y = 0; y < 2; y++)
    {
        for (int x = 4; x < 7; x++)
        {
            QCOMPARE(output.constScanLine(y)[x], static_cast<uchar>(0));
        }
    }
    QVERIFY(assembler.assemble(left, right, QImage(), 0, 0, &output, &bBlack, &qstrError));
    QVERIFY(!bBlack);
    QCOMPARE(output.size(), QSize(10, 5));
    QVERIFY(assembler.assemble(left, right, right, 4, 5, &output, &bBlack, &qstrError));
    QCOMPARE(output.size(), QSize(5, 5));
    QVERIFY(!assembler.assemble(left, right, QImage(), 5, 0, &output, &bBlack, &qstrError));
    QVERIFY(!assembler.assemble(left, right, QImage(), -1, 0, &output, &bBlack, &qstrError));
    QVERIFY(!assembler.assemble(left, right, QImage(), 0, 6, &output, &bBlack, &qstrError));
    QVERIFY(!assembler.assemble(left, pattern(6, 6, 1), QImage(), 0, 0, &output, &bBlack, &qstrError));
    QVERIFY(assembler.assemble(left, right, pattern(7, 5, 1), 2, 3, &output, &bBlack, &qstrError));
    QVERIFY(bBlack);
}

void hnAssemblerTests::timeAverage()
{
    hnImageAssembler assembler;
    QString qstrTime;
    QVERIFY(assembler.averageTime(QStringLiteral("183728017"), QStringLiteral("183718025"), &qstrTime));
    QCOMPARE(qstrTime, QStringLiteral("183723021"));
    QVERIFY(assembler.averageTime(QStringLiteral("125959900"), QStringLiteral("130000100"), &qstrTime));
    QCOMPARE(qstrTime, QStringLiteral("130000000"));
    QVERIFY(assembler.averageTime(QStringLiteral("235959999"), QStringLiteral("000000000"), &qstrTime));
    QCOMPARE(qstrTime, QStringLiteral("000000000"));
    QVERIFY(assembler.averageTime(QStringLiteral("000000000"), QStringLiteral("235959999"), &qstrTime));
    QCOMPARE(qstrTime, QStringLiteral("000000000"));
    QVERIFY(!assembler.averageTime(QStringLiteral("250000000"), QStringLiteral("000000000"), &qstrTime));
}

void hnAssemblerTests::batchAndOverwrite()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QString qstrFirst = QDir(dir.path()).filePath(QStringLiteral("中文项目甲"));
    QString qstrSecond = QDir(dir.path()).filePath(QStringLiteral("项目乙"));
    QByteArray config = QByteArray("\xef\xbb\xbf") + QStringLiteral("[Cam]\r\nDiffValue=3；单位pix\r\nRightStartX=12;裁切\r\n").toUtf8();
    QVERIFY(createProject(qstrFirst, 3, config));
    QVERIFY(createProject(qstrSecond, 2, "[Cam]\nDiffValue=0\nRightStartX=0\n"));
    // 右图时间不同，结果仍必须逐字沿用 Camera0 文件名。
    QVERIFY(QFile::rename(framePath(qstrFirst, 1, 0),
                          QDir(qstrFirst).filePath(QStringLiteral("RoadImg/Camera1/Image_0000/000_120000100.jpg"))));
    hnImageAssembler assembler;
    QSignalSpy spy(&assembler, SIGNAL(progressChanged(hnAssemblyProgress)));
    hnAssemblyOptions options;
    options.bResume = false;
    options.bReplaceOriginal = false;
    options.qstrInputDirectory = dir.path();
    hnAssemblyResult result = assembler.run(options);
    QCOMPARE(result.nTotal, 5);
    QCOMPARE(result.nCompleted, 5);
    QCOMPARE(result.nSkipped, 0);
    QCOMPARE(result.nBlackFilled, 1);
    QVERIFY(!spy.isEmpty());
    int nPrevious = 0;
    for (int i = 0; i < spy.size(); i++)
    {
        hnAssemblyProgress progress = qvariant_cast<hnAssemblyProgress>(spy.at(i).at(0));
        QCOMPARE(progress.nOverallTotal, 5);
        QVERIFY(progress.nOverallDone >= nPrevious);
        nPrevious = progress.nOverallDone;
    }
    QString qstrFile = QDir(qstrFirst).filePath(QStringLiteral("RoadImg/AssemblingImg/Image_0000/000_120000000.jpg"));
    QCOMPARE(QImage(qstrFile).size(), QSize(52, 24));
    QByteArray original = readBytes(qstrFile);
    QVERIFY(!original.isEmpty());
    result = assembler.run(options);
    QCOMPARE(result.nCompleted, 5);
    QCOMPARE(readBytes(qstrFile), original);
    QVERIFY(QDir(QFileInfo(qstrFile).absolutePath()).entryList(QStringList() << QStringLiteral("*.tmp*"), QDir::Files).isEmpty());
}

void hnAssemblerTests::segmentedFrameNumbers()
{
    QTemporaryDir dir;
    QVERIFY(createProject(dir.path(), 2, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    for (int c = 0; c < 2; c++)
    {
        QString qstrSegment = QDir(dir.path()).filePath(QStringLiteral("RoadImg/Camera%1/Image_0001").arg(c));
        QVERIFY(QDir().mkpath(qstrSegment));
        for (int n = 0; n < 2; n++)
        {
            QString qstrName = QStringLiteral("%1_120001%2.jpg")
                               .arg(n, 3, 10, QLatin1Char('0')).arg(n, 3, 10, QLatin1Char('0'));
            QVERIFY(pattern(32, 24, 90 + c * 20 + n * 10).save(QDir(qstrSegment).filePath(qstrName), "JPG", 100));
        }
    }
    hnImageAssembler assembler;
    hnAssemblyOptions options;
    options.bResume = false;
    options.bReplaceOriginal = false;
    options.qstrInputDirectory = dir.path();
    hnAssemblyResult result = assembler.run(options);
    QCOMPARE(result.nTotal, 4);
    QCOMPARE(result.nCompleted, 4);
    QCOMPARE(result.nSkipped, 0);
    QCOMPARE(result.nBlackFilled, 1);
    QDir output(QDir(dir.path()).filePath(QStringLiteral("RoadImg/AssemblingImg")));
    QCOMPARE(output.entryList(QStringList() << QStringLiteral("*.jpg"), QDir::Files).size(), 0);
    QCOMPARE(QDir(output.filePath(QStringLiteral("Image_0000"))).entryList(QStringList() << QStringLiteral("*.jpg"), QDir::Files).size(), 2);
    QCOMPARE(QDir(output.filePath(QStringLiteral("Image_0001"))).entryList(QStringList() << QStringLiteral("*.jpg"), QDir::Files).size(), 2);
    QImage boundary(output.filePath(QStringLiteral("Image_0000/001_120000000.jpg")));
    QCOMPARE(boundary.size(), QSize(52, 24));
    QVERIFY(boundary.pixelColor(35, 1).red() > 20);
    QImage last(output.filePath(QStringLiteral("Image_0001/001_120001001.jpg")));
    QCOMPARE(last.size(), QSize(52, 24));
    QVERIFY(last.pixelColor(35, 1).red() < 20);
}

void hnAssemblerTests::configEncodings()
{
    QTemporaryDir dir;
    QString qstrConfig = QStringLiteral("[Cam]\r\nDiffValue=3；单位pix\r\nRightStartX=12\r\n");
    QList<QByteArray> encodings;
    encodings.append(qstrConfig.toUtf8());
    encodings.append(QTextCodec::codecForName("GB18030")->fromUnicode(qstrConfig));
    encodings.append(QTextCodec::codecForName("UTF-16")->fromUnicode(qstrConfig));
    hnAssemblyOptions options;
    options.bResume = false;
    options.bReplaceOriginal = false;
    options.qstrInputDirectory = dir.path();
    hnImageAssembler assembler;
    for (int i = 0; i < encodings.size(); i++)
    {
        QVERIFY(createProject(dir.path(), 1, encodings.at(i)));
        hnAssemblyResult result = assembler.run(options);
        QCOMPARE(result.nCompleted, 1);
        QCOMPARE(result.nFailedProjects, 0);
    }
}

void hnAssemblerTests::missingAndCorrupt()
{
    QTemporaryDir dir;
    QVERIFY(createProject(dir.path(), 3, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    QVERIFY(QFile::remove(framePath(dir.path(), 1, 1)));
    hnAssemblyOptions options;
    options.bResume = false;
    options.bReplaceOriginal = false;
    options.qstrInputDirectory = dir.path();
    hnImageAssembler assembler;
    hnAssemblyResult result = assembler.run(options);
    QCOMPARE(result.nTotal, 3);
    QCOMPARE(result.nCompleted, 2);
    QCOMPARE(result.nSkipped, 1);
    QCOMPARE(result.nBlackFilled, 2);
    QVERIFY(writeBytes(framePath(dir.path(), 1, 1), "not an image"));
    result = assembler.run(options);
    QCOMPARE(result.nSkipped, 1);
    QCOMPARE(result.nBlackFilled, 2);
    QVERIFY(pattern(32, 24, 60).save(framePath(dir.path(), 1, 1), "JPG"));
    QVERIFY(QFile::remove(framePath(dir.path(), 0, 1)));
    result = assembler.run(options);
    QCOMPARE(result.nSkipped, 1);
    QCOMPARE(result.nBlackFilled, 1); // 下一帧只有右图时仍可补前一帧的边缘。
}

void hnAssemblerTests::duplicatesAndConfig()
{
    QTemporaryDir dir;
    QString qstrFirst = QDir(dir.path()).filePath(QStringLiteral("first"));
    QString qstrBad = QDir(dir.path()).filePath(QStringLiteral("bad"));
    QVERIFY(createProject(qstrFirst, 2, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    QVERIFY(createProject(qstrBad, 1, "[Cam]\nDiffValue=3junk\nRightStartX=12\n"));
    QString qstrDuplicate = QDir(qstrFirst).filePath(QStringLiteral("RoadImg/Camera1/Image_0000/001_120000001.jpg"));
    QVERIFY(QFile::copy(framePath(qstrFirst, 1, 1), qstrDuplicate));
    hnImageAssembler assembler;
    hnAssemblyOptions options;
    options.bResume = false;
    options.bReplaceOriginal = false;
    options.qstrInputDirectory = dir.path();
    hnAssemblyResult result = assembler.run(options);
    QCOMPARE(result.nTotal, 3);
    QCOMPARE(result.nCompleted, 1);
    QCOMPARE(result.nSkipped, 2);
    QCOMPARE(result.nFailedProjects, 1);
    QCOMPARE(result.nBlackFilled, 1);
}

void hnAssemblerTests::lockedOutputIsPreserved()
{
#ifdef Q_OS_WIN
    QTemporaryDir dir;
    QVERIFY(createProject(dir.path(), 1, "[Cam]\nDiffValue=0\nRightStartX=12\n"));
    QString qstrOutputDir = QDir(dir.path()).filePath(QStringLiteral("RoadImg/AssemblingImg/Image_0000"));
    QVERIFY(QDir().mkpath(qstrOutputDir));
    QString qstrOutput = QDir(qstrOutputDir).filePath(QStringLiteral("000_120000000.jpg"));
    QVERIFY(writeBytes(qstrOutput, "previous output must survive"));
    HANDLE hFile = CreateFileW(reinterpret_cast<LPCWSTR>(qstrOutput.utf16()), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    QVERIFY(hFile != INVALID_HANDLE_VALUE);
    hnImageAssembler assembler;
    hnAssemblyOptions options;
    options.bResume = false;
    options.bReplaceOriginal = false;
    options.qstrInputDirectory = dir.path();
    hnAssemblyResult result = assembler.run(options);
    CloseHandle(hFile);
    QCOMPARE(result.nSkipped, 1);
    QCOMPARE(readBytes(qstrOutput), QByteArray("previous output must survive"));
    QCOMPARE(QDir(qstrOutputDir).entryList(QDir::Files | QDir::Hidden).size(), 1);
    result = assembler.run(options);
    QCOMPARE(result.nCompleted, 1);
    QVERIFY(!QImage(qstrOutput).isNull());
#endif
}

void hnAssemblerTests::cancellation()
{
    QTemporaryDir dir;
    QVERIFY(createProject(dir.path(), 2, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnImageAssembler assembler;
    hnAssemblyOptions options;
    options.bResume = false;
    options.bReplaceOriginal = false;
    options.qstrInputDirectory = dir.path();
    assembler.requestCancel();
    hnAssemblyResult result = assembler.run(options);
    QVERIFY(result.bCanceled);
    QCOMPARE(result.nCompleted, 0);
    assembler.resetCancel();
    result = assembler.run(options);
    QVERIFY(!result.bCanceled);
    QCOMPARE(result.nCompleted, 2);
}

void hnAssemblerTests::windowCloseDuringWork()
{
    QTemporaryDir dir;
    QVERIFY(createProject(dir.path(), 12, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    QVERIFY(prepareReplacement(dir.path()));
    hnImageStitchingDialog window;
    window.findChild<QLineEdit *>()->setText(dir.path());
    window.show();
    QVERIFY(QMetaObject::invokeMethod(&window, "start", Qt::DirectConnection));
    window.close();
    QTRY_VERIFY_WITH_TIMEOUT(!window.isVisible(), 10000);
    // 再次运行验证线程清理后没有悬空对象或残留运行状态。
    window.show();
    QVERIFY(QMetaObject::invokeMethod(&window, "start", Qt::DirectConnection));
    window.close();
    QTRY_VERIFY_WITH_TIMEOUT(!window.isVisible(), 10000);
}


// 可控故障用于验证改名/日志/清理失败；仅操作 QTemporaryDir 测试目录。
class hnReplaceFault : public hnAssemblyReplaceService
{
public:
    hnReplaceFault() : failRename(0), renameCount(0), failWrite(0), writeCount(0), failCleanup(false), mutateOriginal(false), cancelDuringMoves(false), canceled(false) {}
    int failRename;
    int renameCount;
    int failWrite;
    int writeCount;
    bool failCleanup;
    bool mutateOriginal;
    bool cancelDuringMoves;
    bool canceled;
protected:
    bool renameDirectory(const QString &from, const QString &to) override
    {
        renameCount++;
        bool success = renameCount != failRename && hnAssemblyReplaceService::renameDirectory(from, to);
        if (success && renameCount == 1)
        {
            if (cancelDuringMoves) { canceled = true; }
            if (mutateOriginal)
            {
                QFile config(to + QStringLiteral("/LineCamSetting.ini"));
                if (config.open(QIODevice::Append)) { config.write("new acquisition data"); }
            }
        }
        return success;
    }
    bool writeJournal(const QString &road, const QJsonObject &journal) override
    {
        writeCount++;
        return writeCount != failWrite && hnAssemblyReplaceService::writeJournal(road, journal);
    }
    bool removeTree(const QString &path) override
    {
        return !failCleanup && hnAssemblyReplaceService::removeTree(path);
    }
    bool writeRebuildJournal(const QString &road, const QJsonObject &journal) override
    {
        writeCount++;
        return writeCount != failWrite && hnAssemblyReplaceService::writeRebuildJournal(road, journal);
    }
};

void hnAssemblerTests::rebuildFromBackup()
{
    QTemporaryDir temp;
    QVERIFY(prepareReplacement(temp.path()));
    hnAssemblyOptions options; options.qstrInputDirectory = temp.path();
    hnImageAssembler assembler;
    QCOMPARE(assembler.run(options).nReplacedProjects, 1);
    QDir road(QDir(temp.path()).filePath(QStringLiteral("RoadImg")));
    QString setting = road.filePath(QStringLiteral("原始数据/Camera1/LineCamSetting.ini"));
    QVERIFY(writeBytes(setting, "[Cam]\nDiffValue=2\nRightStartX=10\n"));
    QMap<QString, QString> backup; QString error;
    QVERIFY(hnAssemblyReplaceService().snapshotBackup(temp.path(), &backup, &error));
    QByteArray oldImage = readBytes(framePath(temp.path(), 0, 0));
    options.bRebuild = true;
    options.projectBrightness.insert(temp.path(), hnAssemblyBrightness(1.2, 0.75));
    hnAssemblyResult rebuilt = assembler.run(options);
    QCOMPARE(rebuilt.nTotal, 2); QCOMPARE(rebuilt.nCompleted, 2); QCOMPARE(rebuilt.nResumed, 0);
    QCOMPARE(rebuilt.nReplacedProjects, 1); QCOMPARE(rebuilt.nFailedProjects, 0);
    QVERIFY(readBytes(framePath(temp.path(), 0, 0)) != oldImage);
    QCOMPARE(QImage(framePath(temp.path(), 0, 0)).size(), QSize(54, 24));
    QCOMPARE(readBytes(road.filePath(QStringLiteral("Camera0/LineCamSetting.ini"))),
        readBytes(road.filePath(QStringLiteral("原始数据/Camera0/LineCamSetting.ini"))));
    QMap<QString, QString> after;
    QVERIFY(hnAssemblyReplaceService().snapshotBackup(temp.path(), &after, &error)); QCOMPARE(after, backup);
    QCOMPARE(readBytes(road.filePath(QStringLiteral("SYN/nested/gps.txt"))), readBytes(road.filePath(QStringLiteral("原始数据/SYN0/nested/gps.txt"))));
    options.bRebuild = false; QCOMPARE(assembler.run(options).nCompleted, 0);
    options.bRebuild = true;
    QCOMPARE(assembler.run(options).nResumed, 0);
    QVERIFY(!road.exists(QStringLiteral(".restitch-old"))); QVERIFY(!road.exists(QStringLiteral(".assembly-restitch.json")));
    hnAssemblyPreview preview = hnReadAssemblyPreview(hnAssemblyPreview(), temp.path(), 0, 1, hnAssemblyBrightness());
    QVERIFY(preview.error.isEmpty()); QVERIFY(preview.project.bFromBackup); QCOMPARE(preview.output.size(), QSize(54,24));
}

void hnAssemblerTests::rebuildMissingAndCanceled()
{
    QTemporaryDir temp;
    QVERIFY(prepareReplacement(temp.path()));
    hnAssemblyOptions options; options.qstrInputDirectory = temp.path(); options.bRebuild = true;
    hnImageAssembler assembler;
    hnAssemblyResult missing = assembler.run(options);
    QCOMPARE(missing.nCompleted, 0); QCOMPARE(missing.nFailedProjects, 1);
    QVERIFY(missing.messages.join(QString()).contains(QStringLiteral("缺失备份数据")));
    options.bRebuild = false; QCOMPARE(assembler.run(options).nReplacedProjects, 1);
    QByteArray old = readBytes(framePath(temp.path(), 0, 0));
    QMap<QString, QString> backup; QString error;
    QVERIFY(hnAssemblyReplaceService().snapshotBackup(temp.path(), &backup, &error));
    options.bRebuild = true; options.nWriterThreads = 1;
    connect(&assembler, &hnImageAssembler::progressChanged, &assembler, [&](const hnAssemblyProgress &p)
    {
        if (p.nCompleted >= 1 && p.qstrStage == QStringLiteral("拼接图片")) assembler.requestCancel();
    });
    hnAssemblyResult canceled = assembler.run(options);
    QVERIFY(canceled.bCanceled); QCOMPARE(canceled.nResumed, 0); QCOMPARE(canceled.nReplacedProjects, 0);
    QCOMPARE(readBytes(framePath(temp.path(), 0, 0)), old);
    QMap<QString, QString> after;
    QVERIFY(hnAssemblyReplaceService().snapshotBackup(temp.path(), &after, &error)); QCOMPARE(after, backup);
}

void hnAssemblerTests::rebuildRollbackAndRecovery()
{
    for (int fail = 1; fail <= 4; ++fail)
    {
        QTemporaryDir temp; QVERIFY(prepareReplacement(temp.path()));
        hnImageAssembler assembler; hnAssemblyOptions options; options.qstrInputDirectory = temp.path();
        QCOMPARE(assembler.run(options).nReplacedProjects, 1);
        QByteArray old = readBytes(framePath(temp.path(), 0, 0));
        options.bRebuild = true; options.bReplaceOriginal = false;
        QCOMPARE(assembler.run(options).nCompleted, 2);
        hnReplaceFault service; service.failRename = fail;
        hnAssemblyReplaceResult failed = service.replace(completedProject(temp.path(), true));
        QVERIFY(!failed.bReplaced); QCOMPARE(readBytes(framePath(temp.path(), 0, 0)), old);
        QString error; QVERIFY2(hnAssemblyReplaceService().recoverRebuild(temp.path(), &error), qPrintable(error));
        QVERIFY(QDir(QDir(temp.path()).filePath("RoadImg/AssemblingImg")).exists());
    }
    for (int backward = 0; backward < 2; ++backward)
    {
        for (int step = 0; step < 4; ++step)
        {
            QTemporaryDir temp; QVERIFY(prepareReplacement(temp.path()));
            hnImageAssembler assembler; hnAssemblyOptions options; options.qstrInputDirectory = temp.path();
            QCOMPARE(assembler.run(options).nReplacedProjects, 1);
            QByteArray old = readBytes(framePath(temp.path(), 0, 0));
            options.bRebuild = true; options.bReplaceOriginal = false;
            QCOMPARE(assembler.run(options).nCompleted, 2);
            QDir road(QDir(temp.path()).filePath("RoadImg"));
            QVERIFY(road.mkdir(".restitch-old")); QVERIFY(road.mkpath(".restitch-syn/nested"));
            QVERIFY(QFile::copy(road.filePath("SYN/nested/gps.txt"), road.filePath(".restitch-syn/nested/gps.txt")));
            QStringList from, to;
            from << "Camera0" << "SYN" << "AssemblingImg" << ".restitch-syn";
            to << ".restitch-old/Camera0" << ".restitch-old/SYN" << "Camera0" << "SYN";
            int applied = backward ? 4 : step + 1;
            for (int i = 0; i < applied; ++i) QVERIFY(road.rename(from.at(i), to.at(i)));
            if (backward) for (int i = 3; i >= step; --i) QVERIFY(road.rename(to.at(i), from.at(i)));
            QJsonObject journal;
            journal.insert("version", 1); journal.insert("state", "moving");
            journal.insert("direction", backward ? "rollback" : "forward");
            journal.insert("done", backward ? step + 1 : step); journal.insert("intent", step);
            QVERIFY(writeBytes(road.filePath(".assembly-restitch.json"), QJsonDocument(journal).toJson()));
            QString error;
            QVERIFY2(hnAssemblyReplaceService().recoverRebuild(temp.path(), &error), qPrintable(error));
            QCOMPARE(readBytes(framePath(temp.path(), 0, 0)), old);
            QVERIFY(road.exists("AssemblingImg")); QVERIFY(road.exists(QStringLiteral("原始数据/Camera1")));
            QVERIFY(!road.exists(".restitch-old")); QVERIFY(!road.exists(".restitch-syn"));
        }
    }
}

void hnAssemblerTests::rebuildDialog()
{
    QTemporaryDir temp; QVERIFY(prepareReplacement(temp.path()));
    hnImageStitchingDialog dialog; dialog.setInputDirectory(temp.path()); dialog.show();
    QPushButton *button = dialog.findChild<QPushButton *>("assemblyRebuild"); QVERIFY(button);
    QTimer::singleShot(50, []()
    {
        foreach (QWidget *widget, QApplication::topLevelWidgets())
        {
            QMessageBox *box = qobject_cast<QMessageBox *>(widget); if (box) box->accept();
        }
    });
    button->click(); QVERIFY(dialog.findChild<QPushButton *>("assemblyStart")->isEnabled());
    hnImageAssembler assembler; hnAssemblyOptions options; options.qstrInputDirectory = temp.path();
    QCOMPARE(assembler.run(options).nReplacedProjects, 1);
    QTimer::singleShot(50, []()
    {
        foreach (QWidget *widget, QApplication::topLevelWidgets())
        {
            QMessageBox *box = qobject_cast<QMessageBox *>(widget);
            if (box && box->button(QMessageBox::Yes)) box->button(QMessageBox::Yes)->click();
        }
    });
    button->click(); QVERIFY(!button->isEnabled());
    QTRY_VERIFY(button->isEnabled());
    dialog.grab().save(QDir(QCoreApplication::applicationDirPath()).filePath("rebuild-dialog.png"));
}

bool hnAssemblerTests::prepareReplacement(const QString &root)
{
    if (!createProject(root, 2, "[Cam]\nDiffValue=3\nRightStartX=12\n")) { return false; }
    QDir road(QDir(root).filePath(QStringLiteral("RoadImg")));
    return road.mkpath(QStringLiteral("SYN0/nested")) && road.mkpath(QStringLiteral("SYN1")) &&
        writeBytes(road.filePath(QStringLiteral("Camera0/LineCamSetting.ini")), QByteArray("[Cam]\r\nDiffValue=27;original\r\n")) &&
        writeBytes(road.filePath(QStringLiteral("SYN0/nested/gps.txt")), QByteArray("gps\0bytes\r\n", 12)) &&
        writeBytes(road.filePath(QStringLiteral("SYN1/trigger.txt")), QByteArray("right trigger"));
}

void hnAssemblerTests::replaceSuccessAndRepeat()
{
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    QDir road(dir.path() + QStringLiteral("/RoadImg"));
    QByteArray config = readBytes(road.filePath(QStringLiteral("Camera0/LineCamSetting.ini")));
    QByteArray syn = readBytes(road.filePath(QStringLiteral("SYN0/nested/gps.txt")));
    hnImageAssembler assembler;
    hnAssemblyOptions options;
    options.bResume = false;
    QVERIFY(options.bReplaceOriginal);
    options.qstrInputDirectory = dir.path();
    hnAssemblyResult result = assembler.run(options);
    QVERIFY2(result.nFailedProjects == 0, qPrintable(result.messages.join(QLatin1Char('\n'))));
    QCOMPARE(result.nReplacedProjects, 1);
    QCOMPARE(result.nCompleted, 2);
    QCOMPARE(result.nCleanupPendingProjects, 0);
    QCOMPARE(readBytes(road.filePath(QStringLiteral("Camera0/LineCamSetting.ini"))), config);
    QCOMPARE(readBytes(road.filePath(QStringLiteral("SYN/nested/gps.txt"))), syn);
    QVERIFY(!road.exists(QStringLiteral("Camera1")));
    QVERIFY(!road.exists(QStringLiteral("SYN1")));
    QVERIFY(!road.exists(QStringLiteral("SYN0")));
    QVERIFY(!road.exists(QStringLiteral("AssemblingImg")));
    QCOMPARE(QImage(framePath(dir.path(), 0, 0)).size(), QSize(52,24));
    QByteArray image = readBytes(framePath(dir.path(), 0, 0));
    options.qstrInputDirectory = road.absolutePath();
    result = assembler.run(options);
    QCOMPARE(result.nReplacedProjects, 1);
    QCOMPARE(result.nCompleted, 0);
    QCOMPARE(result.nFailedProjects, 0);
    QCOMPARE(readBytes(framePath(dir.path(), 0, 0)), image);
}

void hnAssemblerTests::replaceRejectsUnsafeData()
{
    // 缺 SYN0、已有 SYN、旧输出、无效命名、缺图、坏图、重复号均保留原始数据。
    for (int fault = 0; fault < 8; fault++)
    {
        QTemporaryDir dir;
        QVERIFY(prepareReplacement(dir.path()));
        QDir road(dir.path() + QStringLiteral("/RoadImg"));
        if (fault == 0) { QVERIFY(road.rename(QStringLiteral("SYN0"), QStringLiteral("missingSyn"))); }
        if (fault == 1) { QVERIFY(road.mkdir(QStringLiteral("SYN"))); }
        if (fault == 2)
        {
            QVERIFY(road.mkpath(QStringLiteral("AssemblingImg")));
            QVERIFY(writeBytes(road.filePath(QStringLiteral("AssemblingImg/old.jpg")), "old"));
        }
        if (fault == 3) { QVERIFY(QFile::copy(framePath(dir.path(), 0, 0), road.filePath(QStringLiteral("Camera0/invalid.jpg")))); }
        if (fault == 4) { QVERIFY(QFile::remove(framePath(dir.path(), 1, 0))); }
        if (fault == 5) { QVERIFY(writeBytes(framePath(dir.path(), 1, 0), "corrupt image")); }
        if (fault == 6) { QVERIFY(QFile::copy(framePath(dir.path(), 0, 0), road.filePath(QStringLiteral("Camera0/Image_0000/000_120000001.jpg")))); }
        if (fault == 7)
        {
            QVERIFY(road.mkdir(QStringLiteral("原始数据")));
            QVERIFY(writeBytes(road.filePath(QStringLiteral("原始数据/customer.txt")), "customer backup"));
        }
        QByteArray original = readBytes(framePath(dir.path(), 0, 0));
        hnImageAssembler assembler;
        hnAssemblyOptions options;
    options.bResume = false;
        options.qstrInputDirectory = dir.path();
        hnAssemblyResult result = assembler.run(options);
        QCOMPARE(result.nReplacedProjects, 0);
        QCOMPARE(result.nReplaceFailedProjects, 1);
        QCOMPARE(result.nFailedProjects, 1);
        QVERIFY(road.exists(QStringLiteral("Camera1")));
        QCOMPARE(readBytes(framePath(dir.path(), 0, 0)), original);
        QVERIFY(!road.exists(QStringLiteral(".assembly-replace.json")));
    }
}

void hnAssemblerTests::replaceRollbackFailures()
{
    // 每一个改名点、每一个提交前日志写入点都可以回滚。
    for (int kind = 0; kind < 2; kind++)
    {
        int count = kind == 0 ? 6 : 15;
        for (int failure = 1; failure <= count; failure++)
        {
            QTemporaryDir dir;
            QVERIFY(prepareReplacement(dir.path()));
            hnAssemblyOptions options;
    options.bResume = false;
            options.bReplaceOriginal = false;
            options.qstrInputDirectory = dir.path();
            hnImageAssembler assembler;
            QCOMPARE(assembler.run(options).nCompleted, 2);
            QByteArray original = readBytes(framePath(dir.path(), 0, 0));
            hnAssemblyProject project = completedProject(dir.path());
            hnReplaceFault service;
            if (kind == 0) { service.failRename = failure; }
            else { service.failWrite = failure; }
            hnAssemblyReplaceResult result = service.replace(project);
            QVERIFY2(!result.bReplaced, qPrintable(result.qstrError));
            QCOMPARE(readBytes(framePath(dir.path(), 0, 0)), original);
            QDir road(dir.path() + QStringLiteral("/RoadImg"));
            QVERIFY(road.exists(QStringLiteral("SYN0")));
            QVERIFY(road.exists(QStringLiteral("Camera1")));
            QVERIFY(!road.exists(QStringLiteral("SYN")));
            QVERIFY(!road.exists(QStringLiteral(".assembly-replace.json")));
        }
    }
}

void hnAssemblerTests::replaceCleanupAndRecovery()
{
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    hnAssemblyOptions options;
    options.bResume = false;
    options.qstrInputDirectory = dir.path();
    options.bReplaceOriginal = false;
    hnImageAssembler assembler;
    QCOMPARE(assembler.run(options).nCompleted, 2);
    hnReplaceFault service;
    service.failCleanup = true;
    hnAssemblyReplaceResult result = service.replace(completedProject(dir.path()));
    QVERIFY(result.bReplaced);
    QVERIFY(!result.bCleanupPending);
    QString backup = dir.path() + QStringLiteral("/RoadImg/原始数据");
    QVERIFY(QFileInfo(backup + QStringLiteral("/Camera0")).isDir());
    QCOMPARE(QImage(backup + QStringLiteral("/Camera0/Image_0000/000_120000000.jpg")).width(), 32);
    QVERIFY(QFileInfo(backup + QStringLiteral("/Camera1")).isDir());
    QVERIFY(QFileInfo(backup + QStringLiteral("/SYN0/nested/gps.txt")).isFile());
    QVERIFY(QFileInfo(backup + QStringLiteral("/SYN1/trigger.txt")).isFile());
    QString error, residual;
    QCOMPARE(service.recover(dir.path(), &error, &residual), 1);
    hnAssemblyResult recovered = assembler.run(options);
    QCOMPARE(recovered.nFailedProjects, 0);
    QCOMPARE(recovered.nReplacedProjects, 1);
    QVERIFY(QFileInfo(backup).isDir());
    QCOMPARE(hnAssemblyReplaceService().recover(dir.path(), &error, &residual), 1);
}

void hnAssemblerTests::replaceInterruptedMoves()
{
    // 模拟每个改名刚完成、尚未提交 done，以及每个回滚刚完成的断电现场。
    for (int backward = 0; backward < 2; backward++)
    {
        for (int step = 0; step < 5; step++)
        {
            QTemporaryDir dir;
            QVERIFY(prepareReplacement(dir.path()));
            hnAssemblyOptions options;
    options.bResume = false;
            options.bReplaceOriginal = false;
            options.qstrInputDirectory = dir.path();
            hnImageAssembler assembler;
            QCOMPARE(assembler.run(options).nCompleted, 2);
            QByteArray original = readBytes(framePath(dir.path(), 0, 0));
            QDir road(dir.path() + QStringLiteral("/RoadImg"));
            QString staging = QStringLiteral(".assembly-old-0123456789abcdef0123456789abcdef");
            QVERIFY(road.mkdir(staging));
            QStringList from, to;
            from << "Camera0" << "AssemblingImg" << "SYN0" << "Camera1" << "SYN1";
            to << staging + "/Camera0" << "Camera0" << "SYN" << staging + "/Camera1" << staging + "/SYN1";
            int applied = backward ? 5 : step + 1;
            for (int i = 0; i < applied; i++) { QVERIFY(road.rename(from.at(i), to.at(i))); }
            if (backward)
            {
                for (int i = 4; i >= step; i--) { QVERIFY(road.rename(to.at(i), from.at(i))); }
            }
            QJsonObject journal;
            journal.insert("version", 1);
            journal.insert("stage", staging);
            journal.insert("state", "moving");
            journal.insert("direction", backward ? "rollback" : "forward");
            journal.insert("syn1", true);
            journal.insert("done", backward ? step + 1 : step);
            journal.insert("intent", step);
            QVERIFY(writeBytes(road.filePath(QStringLiteral(".assembly-replace.json")), QJsonDocument(journal).toJson()));
            QString error, residual;
            QCOMPARE(hnAssemblyReplaceService().recover(dir.path(), &error, &residual), 0);
            QCOMPARE(readBytes(framePath(dir.path(), 0, 0)), original);
            QVERIFY(road.exists(QStringLiteral("Camera1")));
            QVERIFY(road.exists(QStringLiteral("SYN0")));
            QVERIFY(!road.exists(staging));
        }
    }
}

void hnAssemblerTests::replaceCancellationAndChanges()
{
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    hnAssemblyOptions options;
    options.bResume = false;
    options.bReplaceOriginal = false;
    options.qstrInputDirectory = dir.path();
    hnImageAssembler assembler;
    QCOMPARE(assembler.run(options).nCompleted, 2);
    hnAssemblyProject project = completedProject(dir.path());
    hnAssemblyReplaceResult canceled = hnAssemblyReplaceService().replace(project,
        std::function<void(const QString &)>(), []() { return true; });
    QVERIFY(!canceled.bReplaced);
    QVERIFY(QFileInfo(framePath(dir.path(), 1, 0)).exists());
    QVERIFY(writeBytes(dir.path() + QStringLiteral("/RoadImg/SYN0/new.txt"), "changed"));
    hnAssemblyReplaceResult changed = hnAssemblyReplaceService().replace(project);
    QVERIFY(!changed.bReplaced);
    QVERIFY(changed.qstrError.contains(QStringLiteral("变化")));
    QLockFile locked(dir.path() + QStringLiteral("/.image-assembly.lock"));
    QVERIFY(locked.tryLock());
    options.bReplaceOriginal = true;
    QCOMPARE(assembler.run(options).nFailedProjects, 1);
}

void hnAssemblerTests::replaceIndependentProjects()
{
    QTemporaryDir dir;
    QString first = dir.path() + QStringLiteral("/good");
    QString second = dir.path() + QStringLiteral("/bad");
    QVERIFY(prepareReplacement(first));
    QVERIFY(prepareReplacement(second));
    QVERIFY(QFile::remove(framePath(second, 1, 0)));
    // SYN1 可选，不存在也可以提交。
    QVERIFY(QFile::remove(first + QStringLiteral("/RoadImg/SYN1/trigger.txt")));
    QVERIFY(QDir().rmdir(first + QStringLiteral("/RoadImg/SYN1")));
    hnAssemblyOptions options;
    options.bResume = false;
    options.qstrInputDirectory = dir.path();
    hnImageAssembler assembler;
    hnAssemblyResult result = assembler.run(options);
    QCOMPARE(result.nReplacedProjects, 1);
    QCOMPARE(result.nReplaceFailedProjects, 1);
    QCOMPARE(result.nFailedProjects, 1);
    QVERIFY(QFileInfo(first + QStringLiteral("/RoadImg/SYN")).isDir());
    QVERIFY(QFileInfo(second + QStringLiteral("/RoadImg/SYN0")).isDir());
    QCOMPARE(QImage(framePath(first,0,0)).size(), QSize(52,24));
    QCOMPARE(QImage(framePath(second,0,0)).size(), QSize(32,24));
}


void hnAssemblerTests::replaceInvalidOutputs()
{
    for (int fault = 0; fault < 4; fault++)
    {
        QTemporaryDir dir;
        QVERIFY(prepareReplacement(dir.path()));
        hnImageAssembler assembler;
        hnAssemblyOptions options;
    options.bResume = false;
        options.bReplaceOriginal = false;
        options.qstrInputDirectory = dir.path();
        QCOMPARE(assembler.run(options).nCompleted, 2);
        hnAssemblyProject project = completedProject(dir.path());
        QString output = project.qstrOutput + QStringLiteral("/Image_0000/000_120000000.jpg");
        if (fault == 0) { QVERIFY(writeBytes(output, "broken")); }
        if (fault == 1) { QVERIFY(pattern(40,24,10).save(output,"JPG")); }
        if (fault == 2)
        {
            QImage colored(52,24,QImage::Format_RGB32);
            colored.fill(Qt::red);
            QVERIFY(colored.save(output,"JPG"));
        }
        if (fault == 3) { QVERIFY(pattern(52,24,10).save(output,"PNG")); }
        hnAssemblyReplaceResult result = hnAssemblyReplaceService().replace(project);
        QVERIFY(!result.bReplaced);
        QVERIFY(QFileInfo(framePath(dir.path(),1,0)).exists());
    }
}

void hnAssemblerTests::replaceCancelDuringCommit()
{
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    hnAssemblyOptions options;
    options.bResume = false;
    options.bReplaceOriginal = false;
    options.qstrInputDirectory = dir.path();
    hnImageAssembler assembler;
    QCOMPARE(assembler.run(options).nCompleted, 2);
    hnAssemblyProject project = completedProject(dir.path());
    bool canceled = false;
    hnAssemblyReplaceResult result = hnAssemblyReplaceService().replace(project,
        [&](const QString &stage)
        {
            // 此回调在所有改名已提交后触发；取消不能打断清理/完成标记。
            if (stage == QStringLiteral("保存完成标记，原始数据不删除")) { canceled = true; }
        }, [&]() { return canceled; });
    QVERIFY(canceled);
    QVERIFY(result.bReplaced);
    QVERIFY(!result.bCleanupPending);
    QVERIFY(!QFileInfo(framePath(dir.path(),1,0)).exists());
}

void hnAssemblerTests::replaceLockedDirectory()
{
#ifdef Q_OS_WIN
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    hnAssemblyOptions options;
    options.bResume = false;
    options.bReplaceOriginal = false;
    options.qstrInputDirectory = dir.path();
    hnImageAssembler assembler;
    QCOMPARE(assembler.run(options).nCompleted, 2);
    hnAssemblyProject project = completedProject(dir.path());
    QString camera = dir.path() + QStringLiteral("/RoadImg/Camera0");
    HANDLE handle = CreateFileW(reinterpret_cast<LPCWSTR>(camera.utf16()), GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, 0);
    QVERIFY(handle != INVALID_HANDLE_VALUE);
    hnAssemblyReplaceResult result = hnAssemblyReplaceService().replace(project);
    CloseHandle(handle);
    QVERIFY(!result.bReplaced);
    QVERIFY2(result.qstrError.contains(QStringLiteral("Windows 错误")), qPrintable(result.qstrError));
    QCOMPARE(QImage(framePath(dir.path(),0,0)).width(), 32);
    QVERIFY(QFileInfo(framePath(dir.path(),1,0)).exists());
#endif
}

void hnAssemblerTests::replaceRecoveryJournalFailure()
{
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    hnImageAssembler assembler;
    hnAssemblyOptions options;
    options.bResume = false;
    options.bReplaceOriginal = false;
    options.qstrInputDirectory = dir.path();
    QCOMPARE(assembler.run(options).nCompleted, 2);
    hnReplaceFault service;
    // 第 16 次写日志为备份完成后的完成标记；提交已成功，不允许回滚。
    service.failWrite = 16;
    hnAssemblyReplaceResult result = service.replace(completedProject(dir.path()));
    QVERIFY(result.bReplaced);
    QVERIFY(result.bCleanupPending);
    QString error, residual;
    QCOMPARE(hnAssemblyReplaceService().recover(dir.path(), &error, &residual), 1);
    QDir road(dir.path() + QStringLiteral("/RoadImg"));
    QByteArray valid = readBytes(road.filePath(QStringLiteral(".assembly-replace.json")));
    QVERIFY(writeBytes(road.filePath(QStringLiteral(".assembly-replace.json")), "{interrupted"));
    QCOMPARE(hnAssemblyReplaceService().recover(dir.path(), &error, &residual), -1);
    QCOMPARE(QImage(framePath(dir.path(),0,0)).width(), 52);
    QVERIFY(writeBytes(road.filePath(QStringLiteral(".assembly-replace.json")), valid));
    QCOMPARE(hnAssemblyReplaceService().recover(dir.path(), &error, &residual), 1);
}


void hnAssemblerTests::replaceSourceChangesDuringMoves()
{
    for (int mode = 0; mode < 2; mode++)
    {
        QTemporaryDir dir;
        QVERIFY(prepareReplacement(dir.path()));
        hnImageAssembler assembler;
        hnAssemblyOptions options;
    options.bResume = false;
        options.bReplaceOriginal = false;
        options.qstrInputDirectory = dir.path();
        QCOMPARE(assembler.run(options).nCompleted, 2);
        hnReplaceFault service;
        service.mutateOriginal = mode == 0;
        service.cancelDuringMoves = mode == 1;
        hnAssemblyReplaceResult result = service.replace(completedProject(dir.path()),
            std::function<void(const QString &)>(), [&]() { return service.canceled; });
        if (mode == 0)
        {
            QVERIFY(!result.bReplaced);
            QVERIFY(result.qstrError.contains(QStringLiteral("变化")));
            QVERIFY(readBytes(dir.path() + QStringLiteral("/RoadImg/Camera0/LineCamSetting.ini")).endsWith("new acquisition data"));
            QCOMPARE(QImage(framePath(dir.path(),0,0)).width(), 32);
            QVERIFY(QFileInfo(framePath(dir.path(),1,0)).exists());
        }
        else
        {
            QVERIFY(service.canceled);
            QVERIFY(result.bReplaced);
            QVERIFY(!result.bCleanupPending);
            QCOMPARE(QImage(framePath(dir.path(),0,0)).width(), 52);
        }
    }
}

void hnAssemblerTests::replaceSdkCancelBeforeSwap()
{
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    hnImageAssembler assembler;
    connect(&assembler, &hnImageAssembler::progressChanged, &assembler,
        [&](const hnAssemblyProgress &progress)
        {
            if (progress.qstrStage == QStringLiteral("核对写入完成记录")) { assembler.requestCancel(); }
        }, Qt::DirectConnection);
    hnAssemblyOptions options;
    options.bResume = false;
    options.qstrInputDirectory = dir.path();
    hnAssemblyResult result = assembler.run(options);
    QVERIFY(result.bCanceled);
    QCOMPARE(result.nReplacedProjects, 0);
    QCOMPARE(result.nFailedProjects, 0);
    QCOMPARE(QImage(framePath(dir.path(),0,0)).width(), 32);
    QVERIFY(QFileInfo(framePath(dir.path(),1,0)).exists());
}


void hnAssemblerTests::performanceCountersAndOptOut()
{
    QTemporaryDir dir;
    QVERIFY(createProject(dir.path(), 3, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnAssemblyOptions options;
    options.bResume = false;
    options.qstrInputDirectory = dir.path();
    options.bReplaceOriginal = false;
    options.nWriterThreads = 2;
    hnImageAssembler assembler;
    hnAssemblyResult result = assembler.run(options);
    QCOMPARE(result.nCompleted, 3);
    QCOMPARE(result.projectPerformance.size(), 1);
    const hnAssemblyPerformance &performance = result.performance;
    QCOMPARE(performance.nDecodedImages, qint64(6));
    QCOMPARE(performance.nReadCalls, qint64(6));
    QCOMPARE(performance.nRightCacheHits, qint64(2));
    QCOMPARE(performance.nWriterJobs, qint64(3));
    QCOMPARE(performance.nCompleted, 3);
    QVERIFY(performance.nPeakPending <= 2);
    QVERIFY(performance.nPeakPending > 0);
    QVERIFY(performance.nReadBytes > 0);
    QVERIFY(performance.nSourceDecodeNs > 0);
    QVERIFY(performance.nAssembleNs > 0);
    QVERIFY(performance.nWallNs >= performance.nPipelineNs);
    QVERIFY(performance.nWriterTaskNs >= performance.nEncodeNs + performance.nCommitNs);
    QCOMPARE(performance.nValidationNs, qint64(0));
    QCOMPARE(performance.nAssembledBytes, qint64(3 * 52 * 24));
    QDir output(dir.path() + QStringLiteral("/RoadImg/AssemblingImg/Image_0000"));
    QStringList names = output.entryList(QStringList() << QStringLiteral("*.jpg"), QDir::Files);
    QList<QByteArray> encoded;
    qint64 written = 0;
    for (int i = 0; i < names.size(); i++)
    {
        encoded.append(readBytes(output.filePath(names.at(i))));
        written += encoded.last().size();
    }
    QCOMPARE(performance.nWrittenBytes, written);
    QJsonObject json = performance.toJson();
    QCOMPARE(json.value(QStringLiteral("writerThreads")).toInt(), 2);
    QVERIFY(json.value(QStringLiteral("pipelinePairsPerSecond")).toDouble() > 0);
    options.bCollectPerformance = false;
    result = assembler.run(options);
    QCOMPARE(result.nCompleted, 3);
    QVERIFY(!result.performance.bEnabled);
    QVERIFY(result.projectPerformance.isEmpty());
    QCOMPARE(result.performance.nReadBytes, qint64(0));
    for (int i = 0; i < names.size(); i++)
    {
        QCOMPARE(readBytes(output.filePath(names.at(i))), encoded.at(i));
    }
}

void hnAssemblerTests::performanceReplacementAndReport()
{
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    hnAssemblyOptions options;
    options.bResume = false;
    options.qstrInputDirectory = dir.path();
    hnImageAssembler assembler;
    hnAssemblyResult result = assembler.run(options);
    QCOMPARE(result.nReplacedProjects, 1);
    QCOMPARE(result.performance.nValidatedImages, qint64(0));
    QCOMPARE(result.performance.nValidationReadBytes, qint64(0));
    QCOMPARE(result.performance.nValidationDecodeNs, qint64(0));
    QVERIFY(result.performance.nValidationNs > 0);
    QVERIFY(result.performance.nReplaceNs > 0);
    QCOMPARE(result.performance.nCleanupNs, qint64(0));
    hnAssemblyReport reporter;
    QJsonObject report = reporter.toJson(result);
    QCOMPARE(report.value(QStringLiteral("projectPerformance")).toArray().size(), 1);
    QString error;
    QString reportPath = reporter.savePerformance(result, &error);
    QVERIFY2(!reportPath.isEmpty(), qPrintable(error));
    QJsonObject saved = QJsonDocument::fromJson(readBytes(reportPath)).object();
    QCOMPARE(saved.value(QStringLiteral("performance")).toObject(), report.value(QStringLiteral("performance")).toObject());
    QVERIFY(QFile::remove(reportPath));
}

void hnAssemblerTests::performanceFailedAndCanceledTasks()
{
    QTemporaryDir dir;
    QVERIFY(createProject(dir.path(), 2, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    QVERIFY(writeBytes(framePath(dir.path(), 1, 0), "bad image"));
    hnAssemblyOptions options;
    options.bResume = false;
    options.qstrInputDirectory = dir.path();
    options.bReplaceOriginal = false;
    hnImageAssembler assembler;
    hnAssemblyResult result = assembler.run(options);
    QCOMPARE(result.nSkipped, 1);
    QCOMPARE(result.performance.nSkipped, 1);
    QVERIFY(result.performance.nReadCalls > result.performance.nDecodedImages);
    QVERIFY(result.performance.nWallNs > 0);
    assembler.requestCancel();
    result = assembler.run(options);
    QVERIFY(result.bCanceled);
    QCOMPARE(result.performance.nWriterJobs, qint64(0));
    QVERIFY(result.performance.nWallNs > 0);
}


void hnAssemblerTests::replacementProgressStages()
{
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    hnImageAssembler assembler;
    QList<hnAssemblyProgress> feedback;
    connect(&assembler, &hnImageAssembler::progressChanged, &assembler,
        [&](const hnAssemblyProgress &progress) { feedback.append(progress); }, Qt::DirectConnection);
    hnAssemblyOptions options;
    options.bResume = false;
    options.qstrInputDirectory = dir.path();
    QCOMPARE(assembler.run(options).nReplacedProjects, 1);
    bool validationStart = false, validationEnd = false, replaced = false, cleaned = false;
    for (int i = 0; i < feedback.size(); i++)
    {
        const hnAssemblyProgress &progress = feedback.at(i);
        if (progress.qstrStage == QStringLiteral("核对写入完成记录") && progress.nStageTotal == 2)
        {
            validationStart = validationStart || progress.nStageDone == 0;
            validationEnd = validationEnd || progress.nStageDone == 2;
        }
        if (progress.qstrStage == QStringLiteral("安装拼接图片到 Camera0") && progress.nStageTotal == 1 && progress.nStageDone == 1) { replaced = true; }
        if (progress.qstrStage == QStringLiteral("保存完成标记（原始数据保留）") && progress.nStageTotal > 0 && progress.nStageDone == progress.nStageTotal) { cleaned = true; }
    }
    QVERIFY(validationStart);
    QVERIFY(validationEnd);
    QVERIFY(replaced);
    QVERIFY(cleaned);
}

void hnAssemblerTests::cancelDuringValidation()
{
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    QVERIFY(createProject(dir.path(), 4, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnAssemblyOptions options;
    options.bResume = false;
    options.qstrInputDirectory = dir.path();
    options.bReplaceOriginal = false;
    hnImageAssembler assembler;
    QCOMPARE(assembler.run(options).nCompleted, 4);
    bool canceled = false;
    hnAssemblyPerformance performance;
    hnAssemblyReplaceResult result = hnAssemblyReplaceService().replace(completedProject(dir.path()),
        std::function<void(const QString &)>(), [&]() { return canceled; }, &performance,
        [&](const QString &stage, int done, int, const QString &)
        {
            if (stage == QStringLiteral("核对写入完成记录") && done == 1) { canceled = true; }
        });
    QVERIFY(result.bCanceled);
    QVERIFY(!result.bReplaced);
    QCOMPARE(performance.nValidatedImages, qint64(0));
    QVERIFY(QFileInfo(framePath(dir.path(),1,0)).exists());
    QVERIFY(!QFileInfo(dir.path() + QStringLiteral("/RoadImg/.assembly-replace.json")).exists());
}

void hnAssemblerTests::windowShowsCurrentStage()
{
    hnImageStitchingDialog window;
    hnAssemblyProgress progress;
    progress.qstrStage = QStringLiteral("核对写入完成记录");
    progress.nOverallTotal = 100;
    progress.nOverallDone = 100;
    progress.nStageTotal = 100;
    progress.nStageDone = 25;
    QVERIFY(QMetaObject::invokeMethod(&window, "onProgress", Qt::DirectConnection, Q_ARG(hnAssemblyProgress, progress)));
    QProgressBar *stage = window.findChild<QProgressBar *>(QStringLiteral("stageProgress"));
    QVERIFY(stage);
    QCOMPARE(stage->maximum(), 100);
    QCOMPARE(stage->value(), 25);
    QVERIFY(window.findChild<QLabel *>(QStringLiteral("stageStatus"))->text().contains(QStringLiteral("25/100")));
    progress.qstrStage = QStringLiteral("核对原始文件清单");
    progress.nStageDone = 0;
    progress.nStageTotal = 0;
    QVERIFY(QMetaObject::invokeMethod(&window, "onProgress", Qt::DirectConnection, Q_ARG(hnAssemblyProgress, progress)));
    QCOMPARE(stage->maximum(), 0);
    QCOMPARE(stage->minimum(), 0);
}


void hnAssemblerTests::resumePartialAndReplaceFailure()
{
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    QVERIFY(createProject(dir.path(), 8, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnAssemblyOptions options;
    options.qstrInputDirectory = dir.path();
    options.nWriterThreads = 1;
    hnImageAssembler first;
    connect(&first, &hnImageAssembler::progressChanged, &first, [&](const hnAssemblyProgress &p)
    {
        if (p.nCompleted == 1) { first.requestCancel(); }
    }, Qt::DirectConnection);
    hnAssemblyResult partial = first.run(options);
    QVERIFY(partial.bCanceled);
    QVERIFY(partial.nCompleted > 0 && partial.nCompleted < 8);
    hnImageAssembler second;
    hnAssemblyResult resumed = second.run(options);
    QCOMPARE(resumed.nCompleted, 8);
    QCOMPARE(resumed.nResumed, partial.nCompleted);
    QCOMPARE(resumed.performance.nWriterJobs, qint64(8 - partial.nCompleted));
    QCOMPARE(resumed.nReplacedProjects, 1);
    QCOMPARE(second.run(options).nReplacedProjects, 1);
}

void hnAssemblerTests::resumeOnlyDirectoryRetry()
{
#ifdef Q_OS_WIN
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    hnAssemblyOptions options;
    options.qstrInputDirectory = dir.path();
    QString camera = dir.path() + QStringLiteral("/RoadImg/Camera0");
    HANDLE handle = CreateFileW(reinterpret_cast<LPCWSTR>(camera.utf16()), GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, 0);
    QVERIFY(handle != INVALID_HANDLE_VALUE);
    hnImageAssembler assembler;
    hnAssemblyResult failed = assembler.run(options);
    CloseHandle(handle);
    QCOMPARE(failed.nCompleted, 2);
    QCOMPARE(failed.nReplaceFailedProjects, 1);
    hnAssemblyResult retry = assembler.run(options);
    QCOMPARE(retry.nReplacedProjects, 1);
    QCOMPARE(retry.nResumed, 2);
    QCOMPARE(retry.performance.nDecodedImages, qint64(0));
    QCOMPARE(retry.performance.nWriterJobs, qint64(0));
#endif
}

void hnAssemblerTests::resumeMissingChangedAndParameters()
{
    QTemporaryDir dir;
    QVERIFY(createProject(dir.path(), 3, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnAssemblyOptions options;
    options.qstrInputDirectory = dir.path();
    options.bReplaceOriginal = false;
    hnImageAssembler assembler;
    QCOMPARE(assembler.run(options).nCompleted, 3);
    QString output = dir.path() + QStringLiteral("/RoadImg/AssemblingImg/Image_0000/000_120000000.jpg");
    QVERIFY(QFile::remove(output));
    hnAssemblyResult missing = assembler.run(options);
    QCOMPARE(missing.nResumed, 2);
    QCOMPARE(missing.performance.nWriterJobs, qint64(1));
    QVERIFY(writeBytes(output, "modified output"));
    QCOMPARE(assembler.run(options).nResumed, 3);
    options.nJpegQuality = 90;
    hnAssemblyResult changed = assembler.run(options);
    QCOMPARE(changed.nResumed, 3);
    QCOMPARE(changed.performance.nWriterJobs, qint64(0));
    QString input = framePath(dir.path(), 1, 0);
    QVERIFY(writeBytes(input, "modified input"));
    hnAssemblyResult sourceChanged = assembler.run(options);
    QCOMPARE(sourceChanged.nResumed, 3);
    QCOMPARE(sourceChanged.nSkipped, 0);
}

void hnAssemblerTests::resumeSizeMismatchAndOptOut()
{
    QTemporaryDir dir;
    QVERIFY(createProject(dir.path(), 3, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnAssemblyOptions options;
    options.qstrInputDirectory = dir.path();
    options.bReplaceOriginal = false;
    hnImageAssembler assembler;
    QCOMPARE(assembler.run(options).nCompleted, 3);
    QString output = dir.path() + QStringLiteral("/RoadImg/AssemblingImg/Image_0000/000_120000000.jpg");
    QVERIFY(pattern(40,24,5).save(output, "JPG"));
    hnAssemblyResult recovered = assembler.run(options);
    QCOMPARE(recovered.nResumed, 3);
    QCOMPARE(recovered.performance.nWriterJobs, qint64(0));
    options.bResume = false;
    QCOMPARE(assembler.run(options).performance.nWriterJobs, qint64(3));
    options.bResume = true;
    QCOMPARE(assembler.run(options).nResumed, 3);
}

void hnAssemblerTests::resumeMultipleProjects()
{
    QTemporaryDir dir;
    QString a = dir.path() + QStringLiteral("/A"), b = dir.path() + QStringLiteral("/B");
    QVERIFY(prepareReplacement(a));
    QVERIFY(prepareReplacement(b));
    QVERIFY(createProject(a, 3, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    QVERIFY(createProject(b, 3, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnAssemblyOptions options;
    options.qstrInputDirectory = dir.path();
    options.nWriterThreads = 1;
    options.bReplaceOriginal = false;
    hnImageAssembler first;
    connect(&first, &hnImageAssembler::progressChanged, &first, [&](const hnAssemblyProgress &p)
    {
        if (p.nProjectIndex == 2 && p.nProjectDone == 1) { first.requestCancel(); }
    }, Qt::DirectConnection);
    hnAssemblyResult partial = first.run(options);
    QVERIFY(partial.bCanceled);
    QCOMPARE(partial.nCompleted, 4);
    hnImageAssembler next;
    hnAssemblyResult resumed = next.run(options);
    QCOMPARE(resumed.nResumed, 4);
    QCOMPARE(resumed.nCompleted, 6);
    QCOMPARE(resumed.performance.nWriterJobs, qint64(2));
    options.bReplaceOriginal = true;
    hnAssemblyResult final = next.run(options);
    QCOMPARE(final.nResumed, 6);
    QCOMPARE(final.nReplacedProjects, 2);
    QCOMPARE(final.performance.nDecodedImages, qint64(0));
}


void hnAssemblerTests::backupInterruptedMoves()
{
    for (int backward = 0; backward < 2; backward++)
    {
        for (int step = 0; step < 6; step++)
        {
            QTemporaryDir dir;
            QVERIFY(prepareReplacement(dir.path()));
            hnAssemblyOptions options;
            options.qstrInputDirectory = dir.path();
            options.bReplaceOriginal = false;
            hnImageAssembler assembler;
            QCOMPARE(assembler.run(options).nCompleted, 2);
            QByteArray original = readBytes(framePath(dir.path(), 0, 0));
            QDir road(dir.path() + QStringLiteral("/RoadImg"));
            QString staging = QStringLiteral("原始数据");
            QString synTemp = QStringLiteral(".assembly-syn-0123456789abcdef0123456789abcdef");
            QVERIFY(road.mkdir(staging));
            QVERIFY(road.mkpath(synTemp + QStringLiteral("/nested")));
            QVERIFY(QFile::copy(road.filePath(QStringLiteral("SYN0/nested/gps.txt")), road.filePath(synTemp + QStringLiteral("/nested/gps.txt"))));
            QStringList from, to;
            from << "Camera0" << "Camera1" << "SYN0" << "SYN1" << "AssemblingImg" << synTemp;
            to << staging + "/Camera0" << staging + "/Camera1" << staging + "/SYN0" << staging + "/SYN1" << "Camera0" << "SYN";
            int applied = backward ? 6 : step + 1;
            for (int i = 0; i < applied; i++) { QVERIFY(road.rename(from.at(i), to.at(i))); }
            if (backward)
            {
                for (int i = 5; i >= step; i--) { QVERIFY(road.rename(to.at(i), from.at(i))); }
            }
            QJsonObject journal;
            journal.insert("version", 2);
            journal.insert("stage", staging);
            journal.insert("synTemp", synTemp);
            journal.insert("state", "moving");
            journal.insert("direction", backward ? "rollback" : "forward");
            journal.insert("syn1", true);
            journal.insert("done", backward ? step + 1 : step);
            journal.insert("intent", step);
            QVERIFY(writeBytes(road.filePath(QStringLiteral(".assembly-replace.json")), QJsonDocument(journal).toJson()));
            QString error, residual;
            QVERIFY2(hnAssemblyReplaceService().recover(dir.path(), &error, &residual) == 0, qPrintable(error));
            QCOMPARE(readBytes(framePath(dir.path(), 0, 0)), original);
            QVERIFY(road.exists(QStringLiteral("Camera1")));
            QVERIFY(road.exists(QStringLiteral("SYN0")));
            QVERIFY(road.exists(QStringLiteral("SYN1")));
            QVERIFY(road.exists(QStringLiteral("AssemblingImg")));
            QVERIFY(!road.exists(staging));
            QVERIFY(!road.exists(synTemp));
            QVERIFY(!road.exists(QStringLiteral("SYN")));
        }
    }
}

void hnAssemblerTests::backupInterruptedPreparation()
{
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    QDir road(dir.path() + QStringLiteral("/RoadImg"));
    QString synTemp = QStringLiteral(".assembly-syn-0123456789abcdef0123456789abcdef");
    QVERIFY(road.mkdir(QStringLiteral("原始数据")));
    QVERIFY(road.mkdir(synTemp));
    QVERIFY(writeBytes(road.filePath(synTemp + QStringLiteral("/partial.txt")), "incomplete copy"));
    QJsonObject journal;
    journal.insert("version", 2);
    journal.insert("stage", QStringLiteral("原始数据"));
    journal.insert("synTemp", synTemp);
    journal.insert("state", "preparing");
    journal.insert("direction", "forward");
    journal.insert("syn1", true);
    journal.insert("done", 0);
    journal.insert("intent", -1);
    QVERIFY(writeBytes(road.filePath(QStringLiteral(".assembly-replace.json")), QJsonDocument(journal).toJson()));
    QString error, residual;
    QCOMPARE(hnAssemblyReplaceService().recover(dir.path(), &error, &residual), 0);
    QVERIFY(road.exists(QStringLiteral("Camera0")));
    QVERIFY(road.exists(QStringLiteral("SYN0")));
    QVERIFY(!road.exists(synTemp));
    QVERIFY(!road.exists(QStringLiteral("原始数据")));
}

void hnAssemblerTests::backupCancelDuringCopy()
{
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    hnImageAssembler assembler;
    connect(&assembler, &hnImageAssembler::progressChanged, &assembler, [&](const hnAssemblyProgress &p)
    {
        if (p.qstrStage == QStringLiteral("复制 SYN0 到新的 SYN") && p.nStageDone > 0) { assembler.requestCancel(); }
    }, Qt::DirectConnection);
    hnAssemblyOptions options;
    options.qstrInputDirectory = dir.path();
    hnAssemblyResult result = assembler.run(options);
    QVERIFY(result.bCanceled);
    // 若取消在复制结束时到达，目录事务可继续完成；原始数据始终留存。
    QString original = result.nReplacedProjects ? dir.path() + QStringLiteral("/RoadImg/原始数据/Camera0/Image_0000/000_120000000.jpg") : framePath(dir.path(), 0, 0);
    QCOMPARE(QImage(original).width(), 32);
}

void hnAssemblerTests::hostGuardTargets()
{
    QTemporaryDir dir;
    QString project = dir.path() + QStringLiteral("/project");
    QString other = dir.path() + QStringLiteral("/project-other");
    QVERIFY(createProject(project, 2, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    QVERIFY(createProject(other, 2, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnAssemblyHostGuard guard;
    QStringList loaded;
    loaded << project;
    QCOMPARE(guard.conflictingProjects(project, loaded).size(), 1);
    QCOMPARE(guard.conflictingProjects(project + QStringLiteral("/RoadImg"), loaded).size(), 1);
    QCOMPARE(guard.conflictingProjects(dir.path(), loaded).size(), 1);
    QCOMPARE(guard.conflictingProjects(other, loaded).size(), 0);
    loaded.clear();
    loaded << project.toUpper();
    QCOMPARE(guard.conflictingProjects(project, loaded).size(), 1);
}

void hnAssemblerTests::dialogRejectsLoadedProject()
{
    QTemporaryDir dir;
    QVERIFY(createProject(dir.path(), 2, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnImageStitchingDialog dialog;
    dialog.setInputDirectory(dir.path());
    dialog.setLoadedProjectDirectories(QStringList() << dir.path());
    dialog.show();
    QTimer::singleShot(10, []()
    {
        const QWidgetList windows = QApplication::topLevelWidgets();
        for (int i = 0; i < windows.size(); i++)
        {
            QMessageBox* message = qobject_cast<QMessageBox*>(windows.at(i));
            if (message) message->accept();
        }
    });
    QVERIFY(QMetaObject::invokeMethod(&dialog, "start", Qt::DirectConnection));
    QVERIFY(dialog.findChild<QPushButton*>(QStringLiteral("assemblyStart"))->isEnabled());
    QVERIFY(!QDir(dir.path() + QStringLiteral("/RoadImg/AssemblingImg")).exists());
    QVERIFY(QDir(dir.path() + QStringLiteral("/RoadImg/Camera1")).exists());
    dialog.close();
}

void hnAssemblerTests::dialogClosesLoadedProject()
{
    QTemporaryDir dir;
    QVERIFY(prepareReplacement(dir.path()));
    hnImageStitchingDialog dialog;
    dialog.setInputDirectory(dir.path());
    dialog.setLoadedProjectDirectories(QStringList() << dir.path());
    QSignalSpy spy(&dialog, SIGNAL(closeLoadedProjectsRequested()));
    connect(&dialog, &hnImageStitchingDialog::closeLoadedProjectsRequested, &dialog, [&dialog]()
    {
        dialog.setLoadedProjectDirectories(QStringList());
    });
    QTimer::singleShot(10, []()
    {
        const QWidgetList windows = QApplication::topLevelWidgets();
        for (int i = 0; i < windows.size(); i++)
        {
            QMessageBox* message = qobject_cast<QMessageBox*>(windows.at(i));
            if (message) message->button(QMessageBox::Yes)->click();
        }
    });
    QVERIFY(QMetaObject::invokeMethod(&dialog, "start", Qt::DirectConnection));
    QCOMPARE(spy.count(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(dialog.findChild<QPushButton*>(QStringLiteral("assemblyStart"))->isEnabled(), 10000);
    QVERIFY(QDir(dir.path() + QStringLiteral("/RoadImg/原始数据/Camera1")).exists());
}

void hnAssemblerTests::dialogEscapeDuringWork()
{
    QTemporaryDir dir;
    QVERIFY(createProject(dir.path(), 12, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnImageStitchingDialog dialog;
    dialog.setInputDirectory(dir.path());
    dialog.show();
    QVERIFY(QMetaObject::invokeMethod(&dialog, "start", Qt::DirectConnection));
    QTest::keyClick(&dialog, Qt::Key_Escape);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog.isVisible(), 10000);
}

void hnAssemblerTests::modalCloseDuringWork()
{
    QTemporaryDir dir;
    QVERIFY(createProject(dir.path(), 12, "[Cam]\nDiffValue=3\nRightStartX=12\n"));
    hnImageStitchingDialog dialog;
    dialog.setInputDirectory(dir.path());
    QTimer::singleShot(0, [&dialog]()
    {
        QMetaObject::invokeMethod(&dialog, "start", Qt::DirectConnection);
        QTest::keyClick(&dialog, Qt::Key_Escape);
    });
    QCOMPARE(dialog.exec(), int(QDialog::Rejected));
    QVERIFY(!dialog.isVisible());
}

QTEST_MAIN(hnAssemblerTests)
#include "hnAssemblerTests.moc"
