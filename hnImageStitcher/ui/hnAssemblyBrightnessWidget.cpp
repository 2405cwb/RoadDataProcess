#include "hnAssemblyBrightnessWidget.h"
#include "hnAssemblyIO.h"
#include "hnAssemblyReplaceService.h"
#include <QTreeWidget>
#include <QHeaderView>
#include <QLabel>
#include <QSlider>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QFileInfo>
#include <QSplitter>
#include <QSignalBlocker>
#include <QDir>
#include <QEvent>
#include <QLockFile>
#include <QMessageBox>
#include <QStyle>
#include <QToolButton>
#include <QSpinBox>
#include <QTimer>
#include <QWheelEvent>
#include <QtConcurrent>

hnAssemblyPreview hnReadAssemblyPreview(hnAssemblyPreview cached, const QString &path,
    int index, int generation, hnAssemblyBrightness brightness)
{
    hnAssemblyPreview preview = cached;
    hnAssemblyIO io;
    if (preview.path != path || preview.generation != generation)
    {
        preview = hnAssemblyPreview();
        preview.path = path;
        preview.generation = generation;
        bool fromBackup = !QDir(QDir(path).filePath(QStringLiteral("RoadImg/Camera1"))).exists() &&
            QDir(QDir(path).filePath(QStringLiteral("RoadImg/原始数据/Camera1"))).exists();
        preview.project = io.inspectProject(path, false, fromBackup);
    }
    preview.output = QImage();
    preview.displayImage = QImage();
    preview.error = preview.project.qstrError;
    preview.brightness = brightness;
    preview.blackFilled = false;
    if (!preview.error.isEmpty()) return preview;
    if (preview.project.frameNumbers.isEmpty())
    {
        preview.error = QStringLiteral("没有可预览的图片");
        return preview;
    }
    index = qBound(0, index, preview.project.frameNumbers.size() - 1);
    if (preview.index != index || preview.left.isNull() || preview.right.isNull())
    {
        preview.index = index;
        preview.left = QImage(); preview.right = QImage(); preview.nextRight = QImage();
        hnAssemblyFrameKey key = preview.project.frameNumbers.at(index);
        hnAssemblyFrame left = preview.project.leftFrames.value(key), right = preview.project.rightFrames.value(key);
        if (left.qstrPath.isEmpty() || right.qstrPath.isEmpty()) preview.error = QStringLiteral("左右图片缺少配对");
        else if (left.bDuplicate || right.bDuplicate) preview.error = QStringLiteral("帧号重复，无法确定配对图片");
        else
        {
            io.readGray(left.qstrPath, &preview.left, &preview.error);
            if (preview.error.isEmpty()) io.readGray(right.qstrPath, &preview.right, &preview.error);
        }
        if (preview.error.isEmpty() && preview.project.nDiff > 0)
        {
            hnAssemblyFrameKey nextKey;
            if (io.nextRightFrameKey(preview.project, key, &nextKey))
            {
                hnAssemblyFrame next = preview.project.rightFrames.value(nextKey);
                QString fillError;
                if (!next.bDuplicate) io.readGray(next.qstrPath, &preview.nextRight, &fillError);
                if (preview.nextRight.size() != preview.right.size()) preview.nextRight = QImage();
            }
        }
    }
    if (!preview.error.isEmpty()) return preview;
    // 先按原始像素参数拼接，再缩放显示，避免预览裁切和补行发生比例误差。
    QImage left = brightness.adjust(preview.left, brightness.leftGain);
    QImage right = brightness.adjust(preview.right, brightness.rightGain);
    QImage next = brightness.adjust(preview.nextRight, brightness.rightGain);
    if (!preview.nextRight.isNull() && next.isNull()) preview.error = QStringLiteral("右侧补帧亮度处理失败");
    hnImageAssembler assembler;
    if (preview.error.isEmpty()) assembler.assemble(left, right, next, preview.project.nDiff,
        preview.project.nRightStart, &preview.output, &preview.blackFilled, &preview.error);
    if (!preview.output.isNull()) preview.displayImage = preview.output.scaled(1600, 900, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return preview;
}

hnAssemblyBrightnessWidget::hnAssemblyBrightnessWidget(QWidget *parent)
    : QWidget(parent), m_projects(new QTreeWidget(this)), m_stitchedPreview(new QLabel(this)),
      m_previewStatus(new QLabel(this)),
      m_leftSlider(new QSlider(Qt::Horizontal, this)), m_rightSlider(new QSlider(Qt::Horizontal, this)),
      m_leftGain(new QDoubleSpinBox(this)), m_rightGain(new QDoubleSpinBox(this)),
      m_applyAll(new QPushButton(QStringLiteral("应用到全部工程"), this)),
      m_save(new QPushButton(QStringLiteral("保存亮度参数"), this)),
      m_previousFrame(new QToolButton(this)), m_nextFrame(new QToolButton(this)),
      m_frameSlider(new QSlider(Qt::Horizontal, this)), m_frameNumber(new QSpinBox(this)),
      m_frameCount(new QLabel(this)), m_previewTimer(new QTimer(this)),
      m_settings(), m_errors(), m_preview(), m_watcher(0), m_requestedFrame(0),
      m_generation(0), m_wheelDelta(0), m_framePositions(), m_processing(false), m_liveImage()
{
    m_projects->setObjectName(QStringLiteral("brightnessProjects"));
    m_projects->setHeaderLabels(QStringList() << QStringLiteral("工程") << QStringLiteral("左 ×") << QStringLiteral("右 ×"));
    m_projects->setRootIsDecorated(false);
    m_projects->setMinimumWidth(220);
    m_projects->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_projects->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_projects->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_leftGain->setObjectName(QStringLiteral("leftGain"));
    m_rightGain->setObjectName(QStringLiteral("rightGain"));
    m_applyAll->setObjectName(QStringLiteral("applyBrightnessAll"));
    m_save->setObjectName(QStringLiteral("saveBrightness"));
    foreach (QDoubleSpinBox *spin, QList<QDoubleSpinBox *>() << m_leftGain << m_rightGain)
    {
        spin->setRange(0.25, 3.0); spin->setDecimals(2); spin->setSingleStep(0.05); spin->setValue(1.0);
        spin->setSuffix(QStringLiteral(" ×")); spin->setFixedWidth(100);
        connect(spin, SIGNAL(valueChanged(double)), this, SLOT(changeGain()));
    }
    foreach (QSlider *slider, QList<QSlider *>() << m_leftSlider << m_rightSlider)
    {
        slider->setRange(25, 300); slider->setValue(100);
        connect(slider, SIGNAL(valueChanged(int)), this, SLOT(changeGain()));
    }
    m_stitchedPreview->setObjectName(QStringLiteral("stitchedPreview"));
    m_stitchedPreview->setAlignment(Qt::AlignCenter); m_stitchedPreview->setMinimumSize(300, 100);
    m_stitchedPreview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    m_stitchedPreview->setStyleSheet(QStringLiteral("background:#202326;border:1px solid #444b50;color:#cbd2d8;"));
    m_stitchedPreview->installEventFilter(this);
    m_stitchedPreview->setFocusPolicy(Qt::StrongFocus);
    m_previousFrame->setObjectName(QStringLiteral("previousFrame"));
    m_nextFrame->setObjectName(QStringLiteral("nextFrame"));
    m_frameSlider->setObjectName(QStringLiteral("frameSlider"));
    m_frameNumber->setObjectName(QStringLiteral("frameNumber"));
    m_previousFrame->setIcon(style()->standardIcon(QStyle::SP_ArrowLeft));
    m_nextFrame->setIcon(style()->standardIcon(QStyle::SP_ArrowRight));
    m_previousFrame->setToolTip(QStringLiteral("上一张")); m_nextFrame->setToolTip(QStringLiteral("下一张"));
    m_previousFrame->setFixedSize(28, 28); m_nextFrame->setFixedSize(28, 28);
    m_frameNumber->setFixedWidth(90); m_frameCount->setMinimumWidth(45);
    m_frameSlider->setRange(0, 0); m_frameNumber->setRange(1, 1);
    m_previewTimer->setSingleShot(true); m_previewTimer->setInterval(60);
    m_leftSlider->setToolTip(QStringLiteral("左相机亮度系数")); m_rightSlider->setToolTip(QStringLiteral("右相机亮度系数"));
    m_previewStatus->setWordWrap(true);
    QWidget *editor = new QWidget(this);
    QGridLayout *grid = new QGridLayout(editor);
    grid->setVerticalSpacing(6);
    grid->setContentsMargins(12, 0, 0, 0);
    grid->addWidget(m_stitchedPreview, 1, 0, 1, 4);
    QHBoxLayout *navigation = new QHBoxLayout();
    navigation->addWidget(m_previousFrame); navigation->addWidget(m_frameSlider, 1);
    navigation->addWidget(m_nextFrame); navigation->addWidget(m_frameNumber); navigation->addWidget(m_frameCount);
    grid->addLayout(navigation, 2, 0, 1, 4);
    grid->addWidget(new QLabel(QStringLiteral("左相机亮度"), this), 3, 0, 1, 2);
    grid->addWidget(new QLabel(QStringLiteral("右相机亮度"), this), 3, 2, 1, 2);
    grid->addWidget(m_leftSlider, 4, 0); grid->addWidget(m_leftGain, 4, 1);
    grid->addWidget(m_rightSlider, 4, 2); grid->addWidget(m_rightGain, 4, 3);
    grid->addWidget(m_previewStatus, 5, 0, 1, 4);
    grid->addWidget(m_applyAll, 6, 0, 1, 2); grid->addWidget(m_save, 6, 2, 1, 2);
    grid->setColumnStretch(0, 1); grid->setColumnStretch(2, 1); grid->setRowStretch(1, 1);
    QSplitter *splitter = new QSplitter(this);
    splitter->addWidget(m_projects); splitter->addWidget(editor);
    splitter->setStretchFactor(0, 0); splitter->setStretchFactor(1, 1);
    splitter->setSizes(QList<int>() << 270 << 700);
    QGridLayout *layout = new QGridLayout(this);
    layout->setContentsMargins(0, 0, 0, 0); layout->addWidget(splitter);
    m_applyAll->setAutoDefault(false); m_save->setAutoDefault(false);
    m_save->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    connect(m_projects, &QTreeWidget::itemSelectionChanged, this, &hnAssemblyBrightnessWidget::selectProject);
    connect(m_applyAll, &QPushButton::clicked, this, &hnAssemblyBrightnessWidget::applyAll);
    connect(m_save, &QPushButton::clicked, this, &hnAssemblyBrightnessWidget::saveSettings);
    connect(m_previousFrame, &QToolButton::clicked, this, &hnAssemblyBrightnessWidget::previousFrame);
    connect(m_nextFrame, &QToolButton::clicked, this, &hnAssemblyBrightnessWidget::nextFrame);
    connect(m_frameSlider, SIGNAL(valueChanged(int)), this, SLOT(changeFrame()));
    connect(m_frameNumber, SIGNAL(valueChanged(int)), this, SLOT(changeFrame()));
    connect(m_previewTimer, &QTimer::timeout, this, &hnAssemblyBrightnessWidget::requestPreview);
    selectProject();
}
QString hnAssemblyBrightnessWidget::currentPath() const
{
    return m_projects->currentItem() ? m_projects->currentItem()->data(0, Qt::UserRole).toString() : QString();
}
QMap<QString, hnAssemblyBrightness> hnAssemblyBrightnessWidget::settings() const { return m_settings; }
bool hnAssemblyBrightnessWidget::hasErrors() const { return !m_errors.isEmpty(); }
void hnAssemblyBrightnessWidget::loadDirectory(const QString &directory)
{
    if (m_processing) return;
    m_projects->clear(); m_settings.clear(); m_errors.clear(); m_framePositions.clear();
    foreach (const QString &path, hnAssemblyIO().findProjects(directory))
    {
        hnAssemblyBrightness value;
        QString error;
        if (!value.load(path, &error)) m_errors.insert(path, error);
        m_settings.insert(path, value);
        QTreeWidgetItem *item = new QTreeWidgetItem(m_projects);
        item->setData(0, Qt::UserRole, path); item->setText(0, QDir(path).dirName()); item->setToolTip(0, path);
    }
    updateRows();
    if (m_projects->topLevelItemCount()) m_projects->setCurrentItem(m_projects->topLevelItem(0));
    else selectProject();
}
void hnAssemblyBrightnessWidget::updateRows()
{
    for (int i = 0; i < m_projects->topLevelItemCount(); ++i)
    {
        QTreeWidgetItem *item = m_projects->topLevelItem(i);
        QString path = item->data(0, Qt::UserRole).toString();
        hnAssemblyBrightness value = m_settings.value(path);
        item->setText(1, QString::number(value.leftGain, 'f', 2)); item->setText(2, QString::number(value.rightGain, 'f', 2));
        item->setToolTip(1, m_errors.value(path));
    }
}
void hnAssemblyBrightnessWidget::selectProject()
{
    if (m_processing) return;
    m_liveImage = QImage();
    m_previewTimer->stop(); ++m_generation; m_wheelDelta = 0;
    QString path = currentPath();
    bool enabled = !path.isEmpty() && !m_errors.contains(path);
    m_leftSlider->setEnabled(enabled); m_rightSlider->setEnabled(enabled);
    m_leftGain->setEnabled(enabled); m_rightGain->setEnabled(enabled);
    m_applyAll->setEnabled(enabled); m_save->setEnabled(enabled);
    hnAssemblyBrightness value = m_settings.value(path);
    QSignalBlocker a(m_leftSlider), b(m_rightSlider), c(m_leftGain), d(m_rightGain);
    m_leftGain->setValue(value.leftGain); m_rightGain->setValue(value.rightGain);
    m_leftSlider->setValue(qRound(value.leftGain * 100)); m_rightSlider->setValue(qRound(value.rightGain * 100));
    m_requestedFrame = m_framePositions.value(path, 0);
    m_preview = hnAssemblyPreview(); refreshPreview(); updateNavigation();
    m_previewStatus->setText(path.isEmpty() ? QStringLiteral("未选择工程") : m_errors.value(path, QStringLiteral("正在读取拼接预览…")));
    if (enabled) m_previewTimer->start();
}
void hnAssemblyBrightnessWidget::requestPreview()
{
    if (m_processing || m_watcher || currentPath().isEmpty() || m_errors.contains(currentPath())) return;
    // 同一帧调整亮度时保留上次画面，避免滑条拖动时反复闪黑。
    if (m_preview.index != m_requestedFrame) { m_preview.output = QImage(); refreshPreview(); }
    m_previewStatus->setText(QStringLiteral("正在读取第 %1 张拼接预览…").arg(m_requestedFrame + 1));
    m_watcher = new QFutureWatcher<hnAssemblyPreview>(this);
    connect(m_watcher, &QFutureWatcher<hnAssemblyPreview>::finished, this, &hnAssemblyBrightnessWidget::previewReady);
    m_watcher->setFuture(QtConcurrent::run(hnReadAssemblyPreview, m_preview, currentPath(), m_requestedFrame, m_generation, m_settings.value(currentPath())));
}
void hnAssemblyBrightnessWidget::previewReady()
{
    hnAssemblyPreview result = m_watcher->result();
    m_watcher->deleteLater(); m_watcher = 0;
    if (m_processing) return;
    if (result.generation != m_generation && !m_liveImage.isNull()) return;
    if (result.path != currentPath() || result.generation != m_generation) { requestPreview(); return; }
    m_preview = result;
    if (!result.project.frameNumbers.isEmpty()) m_requestedFrame = qBound(0, m_requestedFrame, result.project.frameNumbers.size() - 1);
    updateNavigation();
    hnAssemblyBrightness desired = m_settings.value(currentPath());
    if ((result.error.isEmpty() && result.index != m_requestedFrame) || result.brightness.leftGain != desired.leftGain || result.brightness.rightGain != desired.rightGain)
    {
        requestPreview(); return;
    }
    QString info = result.error;
    if (info.isEmpty())
    {
        hnAssemblyFrame frame = result.project.leftFrames.value(result.project.frameNumbers.at(result.index));
        info = QStringLiteral("%1 · DiffValue=%2 · RightStartX=%3%4")
            .arg(QFileInfo(frame.qstrPath).fileName()).arg(result.project.nDiff).arg(result.project.nRightStart)
            .arg(result.blackFilled ? QStringLiteral(" · 右上补黑") : QString());
    }
    m_previewStatus->setText(info);
    refreshPreview();
    emit previewChanged();
}
void hnAssemblyBrightnessWidget::changeGain()
{
    if (m_processing) return;
    m_liveImage = QImage();
    QString path = currentPath(); if (path.isEmpty()) return;
    QSignalBlocker a(m_leftSlider), b(m_rightSlider), c(m_leftGain), d(m_rightGain);
    if (sender() == m_leftSlider) m_leftGain->setValue(m_leftSlider->value() / 100.0);
    if (sender() == m_rightSlider) m_rightGain->setValue(m_rightSlider->value() / 100.0);
    m_leftSlider->setValue(qRound(m_leftGain->value() * 100)); m_rightSlider->setValue(qRound(m_rightGain->value() * 100));
    m_settings[path] = hnAssemblyBrightness(m_leftGain->value(), m_rightGain->value());
    updateRows(); m_previewTimer->start();
}
void hnAssemblyBrightnessWidget::updateNavigation()
{
    int count = m_preview.project.frameNumbers.size();
    QSignalBlocker a(m_frameSlider), b(m_frameNumber);
    m_frameSlider->setRange(0, qMax(0, count - 1)); m_frameSlider->setValue(m_requestedFrame);
    m_frameNumber->setRange(1, qMax(1, count)); m_frameNumber->setValue(m_requestedFrame + 1);
    m_frameCount->setText(QStringLiteral("/ %1").arg(count));
    m_frameSlider->setEnabled(!m_processing && count > 1); m_frameNumber->setEnabled(!m_processing && count > 0);
    m_previousFrame->setEnabled(!m_processing && count > 0 && m_requestedFrame > 0);
    m_nextFrame->setEnabled(!m_processing && count > 0 && m_requestedFrame < count - 1);
}
void hnAssemblyBrightnessWidget::changeFrame()
{
    if (m_processing) return;
    m_liveImage = QImage();
    m_requestedFrame = sender() == m_frameNumber ? m_frameNumber->value() - 1 : m_frameSlider->value();
    m_framePositions[currentPath()] = m_requestedFrame;
    updateNavigation(); m_preview.output = QImage(); refreshPreview(); m_previewTimer->start();
}
void hnAssemblyBrightnessWidget::previousFrame() { if (!m_processing) m_frameSlider->setValue(m_requestedFrame - 1); }
void hnAssemblyBrightnessWidget::nextFrame() { if (!m_processing) m_frameSlider->setValue(m_requestedFrame + 1); }
void hnAssemblyBrightnessWidget::applyAll()
{
    if (m_processing) return;
    if (currentPath().isEmpty()) return;
    hnAssemblyBrightness value = m_settings.value(currentPath());
    for (auto i = m_settings.begin(); i != m_settings.end(); ++i) if (!m_errors.contains(i.key())) i.value() = value;
    updateRows();
}
void hnAssemblyBrightnessWidget::saveSettings()
{
    if (m_processing) return;
    QStringList errors;
    for (auto i = m_settings.constBegin(); i != m_settings.constEnd(); ++i)
    {
        QString error;
        QLockFile lock(QDir(i.key()).filePath(QStringLiteral(".image-assembly.lock")));
        lock.setStaleLockTime(0);
        if (m_errors.contains(i.key())) error = m_errors.value(i.key());
        else if (!hnAssemblyReplaceService().validateLocation(i.key(), &error)) {}
        else if (!lock.tryLock(0)) error = QStringLiteral("工程正在拼接，不能保存参数");
        else i.value().save(i.key(), &error);
        if (!error.isEmpty()) errors.append(QDir(i.key()).dirName() + QStringLiteral("：") + error);
    }
    if (!errors.isEmpty()) QMessageBox::warning(this, QStringLiteral("部分参数未保存"), errors.join(QStringLiteral("\n")));
    else m_previewStatus->setText(QStringLiteral("已保存 %1 个工程的亮度参数").arg(m_settings.size()));
}
void hnAssemblyBrightnessWidget::refreshPreview()
{
    if (!m_liveImage.isNull())
    {
        m_stitchedPreview->setPixmap(QPixmap::fromImage(m_liveImage).scaled(m_stitchedPreview->size() - QSize(4, 4), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        return;
    }
    if (m_preview.output.isNull()) { m_stitchedPreview->clear(); m_stitchedPreview->setText(QStringLiteral("暂无拼接影像")); }
    else m_stitchedPreview->setPixmap(QPixmap::fromImage(m_preview.displayImage).scaled(m_stitchedPreview->size() - QSize(4, 4), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}
bool hnAssemblyBrightnessWidget::eventFilter(QObject *object, QEvent *event)
{
    if (event->type() == QEvent::Resize) refreshPreview();
    if (object == m_stitchedPreview && event->type() == QEvent::Wheel && isEnabled() && !m_processing)
    {
        QWheelEvent *wheel = static_cast<QWheelEvent *>(event);
        m_wheelDelta += wheel->angleDelta().y();
        int steps = m_wheelDelta / 120; m_wheelDelta %= 120;
        if (steps) m_frameSlider->setValue(qBound(m_frameSlider->minimum(), m_requestedFrame - steps, m_frameSlider->maximum()));
        wheel->accept(); return true;
    }
    return QWidget::eventFilter(object, event);
}

void hnAssemblyBrightnessWidget::setProcessing(bool processing)
{
    m_processing = processing;
    if (processing)
    {
        ++m_generation;
        m_previewTimer->stop();
        m_liveImage = QImage();
        m_previewStatus->setText(QStringLiteral("正在拼接，成果自动播放…"));
    }
    bool editable = !processing && !currentPath().isEmpty() && !m_errors.contains(currentPath());
    m_projects->setEnabled(!processing);
    m_leftSlider->setEnabled(editable); m_rightSlider->setEnabled(editable);
    m_leftGain->setEnabled(editable); m_rightGain->setEnabled(editable);
    m_applyAll->setEnabled(editable); m_save->setEnabled(editable);
    updateNavigation();
}

void hnAssemblyBrightnessWidget::showOutput(const QImage &image, const QString &caption)
{
    if (!m_processing || image.isNull()) return;
    m_liveImage = image;
    m_previewStatus->setText(QStringLiteral("拼接成果 · ") + caption);
    refreshPreview();
    emit previewChanged();
}
