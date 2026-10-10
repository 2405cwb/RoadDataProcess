#ifndef HNASSEMBLYBRIGHTNESSWIDGET_H
#define HNASSEMBLYBRIGHTNESSWIDGET_H
#include <QWidget>
#include <QFutureWatcher>
#include "hnAssemblyBrightness.h"
#include "hnAssemblyIO.h"
class QTreeWidget;
class QLabel;
class QSlider;
class QDoubleSpinBox;
class QPushButton;
class QToolButton;
class QSpinBox;
class QTimer;

struct hnAssemblyPreview
{
    hnAssemblyPreview() : index(-1), generation(0), blackFilled(false) {}
    QString path;
    QString error;
    hnAssemblyProject project;
    QImage left;
    QImage right;
    QImage nextRight;
    QImage output;
    QImage displayImage;
    hnAssemblyBrightness brightness;
    int index;
    int generation;
    bool blackFilled;
};

// 后台读取和纯内存拼接；不保存图片、不修改工程。
hnAssemblyPreview hnReadAssemblyPreview(hnAssemblyPreview cached, const QString &path,
    int index, int generation, hnAssemblyBrightness brightness);

class hnAssemblyBrightnessWidget : public QWidget
{
    Q_OBJECT
public:
    explicit hnAssemblyBrightnessWidget(QWidget *parent = 0);
    void loadDirectory(const QString &directory);
    QMap<QString, hnAssemblyBrightness> settings() const;
    bool hasErrors() const;
    void setProcessing(bool processing);
    void showOutput(const QImage &image, const QString &caption);
signals:
    void previewChanged();
protected:
    bool eventFilter(QObject *object, QEvent *event) Q_DECL_OVERRIDE;
private slots:
    void selectProject();
    void changeGain();
    void applyAll();
    void saveSettings();
    void previewReady();
    void requestPreview();
    void changeFrame();
    void previousFrame();
    void nextFrame();
private:
    void refreshPreview();
    void updateNavigation();
    void updateRows();
    QString currentPath() const;
    QTreeWidget *m_projects;
    QLabel *m_stitchedPreview;
    QLabel *m_previewStatus;
    QSlider *m_leftSlider;
    QSlider *m_rightSlider;
    QDoubleSpinBox *m_leftGain;
    QDoubleSpinBox *m_rightGain;
    QPushButton *m_applyAll;
    QPushButton *m_save;
    QToolButton *m_previousFrame;
    QToolButton *m_nextFrame;
    QSlider *m_frameSlider;
    QSpinBox *m_frameNumber;
    QLabel *m_frameCount;
    QTimer *m_previewTimer;
    QMap<QString, hnAssemblyBrightness> m_settings;
    QMap<QString, QString> m_errors;
    hnAssemblyPreview m_preview;
    QFutureWatcher<hnAssemblyPreview> *m_watcher;
    int m_requestedFrame;
    int m_generation;
    int m_wheelDelta;
    QMap<QString, int> m_framePositions;
    bool m_processing;
    QImage m_liveImage;
};
#endif
