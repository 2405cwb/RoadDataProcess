#pragma once
#include <QtWidgets>
#include "hnDxfInfoPreprocess.h"

class hnDxfCaculateDialog : public QDialog
{
    Q_OBJECT
public:
    explicit hnDxfCaculateDialog(QWidget* parent = NULL);
protected:
    void showEvent(QShowEvent* event) override;
    void reject() override;
    void closeEvent(QCloseEvent* event) override;
private slots:
    void addLane();
    void removeLane();
    void chooseReport();
    void copyReportPath();
    void chooseDirectory();
    void validateInputs();
    void rangeEdited();
    void restoreRange();
    void widthEdited();
    void restoreWidth();
    void startExport();
    void updateStage(const QString& text);
    void openDirectory();
    void openMaterialDirectory();
private:
    void createLanePage(int side);
    void appendLane(int side);
    QStringList selectedFiles(int side) const;
    void setBusy(bool busy);
    QWidget* m_inputs;
    QWidget* m_outputControls;
    QComboBox* m_mode;
    QCheckBox* m_provincial;
    QTabWidget* m_tabs;
    QTableWidget* m_lanes[2];
    QPushButton* m_add[2];
    QPushButton* m_remove[2];
    QLineEdit* m_begin;
    QLineEdit* m_end;
    QLineEdit* m_width;
    QLineEdit* m_directory;
    QListWidget* m_issues;
    QLabel* m_status;
    QLabel* m_materialPreview;
    QPushButton* m_openMaterial[2];
    QPushButton* m_export;
    QPushButton* m_close;
    QPushButton* m_open;
    bool m_busy;
    bool m_manualRange;
    bool m_manualWidth;
    bool m_validating;
    QMap<QString, hnDxfReportInfo> m_reports;
    QMap<QString, QString> m_reportStamps;
};
