#pragma once
#include <QDialog>
#include "hnGpsEmergencyRecoveryTool.h"
#include <QMap>
#include <QStringList>
#include <QVector>
#include <functional>
namespace hnPro { class hnProject; }
class QCheckBox;
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QTableWidget;
class QCloseEvent;

struct hnGpsMatchAttempt
{
    QString gpsPath, note;
    bool hasEmergencyCandidate = false;
};

struct hnGpsMatchRound
{
    QString source, triggerPath, syncError;
    QVector<hnGpsMatchAttempt> attempts;
};

struct hnGpsMatchResult
{
    bool success = false;
    bool cancelled = false;
    bool emergencyUsed = false;
    QSharedPointer<hnGpsEmergencyPlan> emergencyPlan;
    QString triggerModule, triggerPath, gpsModule, gpsPath, backupPath, error;
    QString projectRoot, lengthCheck, lengthScope;
    QStringList outputs, warnings;
    // 异常候选须手动确认，不能自动发布或冒充校验通过。
    QStringList exceptionRows;
    QString exceptionNote;
    bool exceptionPartial = false;
    void offerExceptionTrack(const QStringList& rows, double dProjectDmi, bool bPartial, const QString& qstrReason,
        const QString& qstrSync, const QString& qstrGps);
    bool writeExceptionTrack(QString& qstrBackup, QString& qstrError) const;
    QVector<hnGpsMatchRound> rounds;
    int matchedRows = 0;
    int validGpsRows = 0;
    double firstPile = 0.0;
    double lastPile = 0.0;
    QString summary(bool includeProcess = true) const;
    QString processText() const;
    bool inspectOutputs(const QString& root);
};

// 主线程分阶段报告；模态窗口保护工程生命周期，取消在写文件前检查。
struct hnGpsMatchContext
{
    std::function<void(int, const QString&)> progress;
    std::function<bool()> cancelled;
    QString error;
    QString triggerPath, outputRoot;
    QStringList warnings, partialTrack;
    bool emergencyApproved = false;
    bool emergencyUsed = false;
    QSharedPointer<hnGpsEmergencyPlan> approvedPlan, emergencyPlan;
    double synchronizedGpsLength = 0.0;
    int outsideGpsRows = 0;
    bool report(int value, const QString& message);
};

// 已有派生文件单独备份，失败时逐文件原子恢复；不触碰原始 GPS/trigger。
class hnGpsMatchBackup
{
public:
    bool prepare(const QString& root, QString& error);
    bool restore(QString& error);
    // 确认写入异常轨迹时，只备份并回退受影响的成果文件。
    bool prepareFiles(const QString& root, const QStringList& names, QString& error);
    bool restoreFiles(const QStringList& names, QString& error);
    QString path() const { return m_backupPath; }
private:
    QString m_root, m_backupPath;
    QMap<QString, bool> m_existed;
};

class hnGpsMatchingDialog : public QDialog
{
public:
    typedef std::function<hnGpsMatchResult(hnPro::hnProject*, int, hnGpsMatchContext*)> Runner;
    hnGpsMatchingDialog(const QVector<hnPro::hnProject*>& projects, int equipment,
        const Runner& runner, QWidget* parent = nullptr);
protected:
    void closeEvent(QCloseEvent* event) override;
    void reject() override;
private:
    void startMatching();
    void resetDetails(); // 切换工程或批次结束时按匹配结果决定是否展开。
    void showDetails();
    void refreshResult(int row);
    void updateProgress(int value, const QString& message);
    void closeOrCancel();
    void openProjectDirectory();
    void copyResults();
    void exportExceptionTrack();
    QVector<hnPro::hnProject*> m_projects;
    QVector<hnGpsMatchResult> m_results;
    Runner m_runner;
    QComboBox* m_equipment;
    QTableWidget* m_table;
    QPlainTextEdit* m_details;
    QCheckBox* m_showProcess;
    QLabel* m_status;
    QProgressBar* m_progress;
    QPushButton* m_start;
    QPushButton* m_close;
    QPushButton* m_pExceptionExport;
    bool m_busy = false;
    bool m_cancelled = false;
    QString m_lastStage;
    int m_completed = 0;
    int m_total = 0;
};
