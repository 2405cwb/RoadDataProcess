#pragma once
#include <QDialog>
#include <QMap>
#include <QStringList>
#include <QVector>
#include <functional>
namespace hnPro { class hnProject; }
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QTableWidget;
class QCloseEvent;

struct hnGpsMatchResult
{
    bool success = false;
    bool cancelled = false;
    QString triggerModule, triggerPath, gpsModule, gpsPath, backupPath, error;
    QStringList outputs, details, warnings;
    int matchedRows = 0;
    int validGpsRows = 0;
    double firstPile = 0.0;
    double lastPile = 0.0;
    QString summary() const;
    bool inspectOutputs(const QString& root);
};

// 主线程分阶段报告；模态窗口保护工程生命周期，取消在写文件前检查。
struct hnGpsMatchContext
{
    std::function<void(int, const QString&)> progress;
    std::function<bool()> cancelled;
    QString error;
    bool report(int value, const QString& message);
};

// 已有派生文件单独备份，失败时逐文件原子恢复；不触碰原始 GPS/trigger。
class hnGpsMatchBackup
{
public:
    bool prepare(const QString& root, QString& error);
    bool restore(QString& error);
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
    void showDetails();
    void updateProgress(int value, const QString& message);
    void closeOrCancel();
    void openProjectDirectory();
    void copyResults();
    QVector<hnPro::hnProject*> m_projects;
    QVector<hnGpsMatchResult> m_results;
    Runner m_runner;
    QComboBox* m_equipment;
    QTableWidget* m_table;
    QPlainTextEdit* m_details;
    QLabel* m_status;
    QProgressBar* m_progress;
    QPushButton* m_start;
    QPushButton* m_close;
    bool m_busy = false;
    bool m_cancelled = false;
    QString m_lastStage;
    int m_completed = 0;
    int m_total = 0;
};
