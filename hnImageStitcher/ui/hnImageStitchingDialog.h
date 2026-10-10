#ifndef HNIMAGESTITCHINGDIALOG_H
#define HNIMAGESTITCHINGDIALOG_H

#include <QDialog>
#include <QElapsedTimer>
#include "hnImageAssembler.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QProgressBar;
class QPlainTextEdit;
class QSpinBox;
class QTimer;
class hnAssemblyThread;
class hnAssemblyBrightnessWidget;

// 复用 ImageStitcher 的处理与进度界面，嵌入二三维软件的模态窗口。
class hnImageStitchingDialog : public QDialog
{
    Q_OBJECT
public:
    explicit hnImageStitchingDialog(QWidget *pParent = 0);
    void setInputDirectory(const QString& qstrDirectory);
    void setLoadedProjectDirectories(const QStringList& directories);

signals:
    void closeLoadedProjectsRequested();

protected:
    void closeEvent(QCloseEvent *pEvent) Q_DECL_OVERRIDE;
    void reject() Q_DECL_OVERRIDE;
    void done(int result) Q_DECL_OVERRIDE;

private slots:
    void selectDirectory();
    void loadBrightnessProjects();
    void start();
    void rebuild();
    void cancel();
    void saveLog();
    void onProgress(const hnAssemblyProgress &progress);
    void onFinished();
    void refreshProgress();

private:
    void startTask(bool rebuild);
    QLineEdit *m_pPath;
    QPushButton *m_pSelect;
    QPushButton *m_pStart;
    QPushButton *m_pRebuild;
    QPushButton *m_pCancel;
    QPushButton *m_pSaveLog;
    QPushButton *m_pClose;
    QSpinBox *m_pThreads;
    QSpinBox *m_pQuality;
    QLabel *m_pStatus;
    QLabel *m_pCounts;
    QProgressBar *m_pOverallProgress;
    QProgressBar *m_pProjectProgress;
    QPlainTextEdit *m_pLog;
    QTimer *m_pHeartbeat;
    hnAssemblyProgress m_lastProgress;
    QElapsedTimer m_taskTimer;
    QElapsedTimer m_stageTimer;
    hnAssemblyThread *m_pThread;
    bool m_bCloseRequested;
    QStringList m_loadedProjectDirectories;
    hnAssemblyBrightnessWidget *m_brightness;
    QString m_brightnessDirectory;
};

#endif
