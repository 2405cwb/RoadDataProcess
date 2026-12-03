#pragma once
#include <QtWidgets>
#include "ui_hnDBManagerDlg.h"
#include "hnResultDbOperations.h"

class hnDBManagerDlg : public QDialog
{
    Q_OBJECT
public:
    explicit hnDBManagerDlg(QWidget* parent = NULL);
protected:
    void showEvent(QShowEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    void reject() override;
private slots:
    void updateAction();
    void runAction();
    void copySelectedDatabase();
private:
    void refreshProject();
    void refreshDatabases();
    void setBusy(bool busy, const QString& stage = QString());
    void updateStage(const QString& stage);
    void setResult(const QString& result, bool success);
    void selectDatabase();
    void createDatabase();
    void mergeDatabase();
    QString selectedDatabase() const;
    void setPath(QLineEdit* edit, const QString& path);
    Ui::hnDBManagerDlg m_ui;
    hnResultDbOperations m_operations;
    QString m_directory;
    QString m_current;
    bool m_busy;
    bool m_refreshing;
};
