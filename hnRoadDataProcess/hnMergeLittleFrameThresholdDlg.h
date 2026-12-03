#pragma once

#include <QDialog>
#include "ui_hnMergeLittleFrameThresholdDlg.h"

class hnMergeLittleFrameThresholdDlg : public QDialog
{
	Q_OBJECT

public:
	hnMergeLittleFrameThresholdDlg(QWidget *parent = Q_NULLPTR);
	~hnMergeLittleFrameThresholdDlg();

	int hDisThreshold();

	int vDisThreshold();

	int importMergeFlag();

    int importMapFlag();
    // 每次打开读取上次接受的设置；自动化模式输入厘米，返回算法使用的像素间距。
    void configure(int frameType, double scaleX, double scaleY, bool has3d, bool lineCamera, const QString& projectSummary);
    bool mergeAllTypes() const;
    bool mergeSameImage() const;
    void setPreviewBusy(bool busy);
    void setPreviewResult(int sourceCount, int validCount, int mergedCount);
    void setPreviewError(const QString& error);

signals:
    void previewRequested();

private slots:
    void updateOptions();
    void applyStrictPreset();
    void applyNormalPreset();
    void applyLoosePreset();
    void saveAndAccept();


private:

	// 水平方向距离阈值
	int m_hDisThreshold;

	// 垂直方向距离阈值
	int m_vDisThreshold;

	// 导入病害时是否合并病害
	bool m_isMerge;

	// 导入病害时是否映射病害
	bool m_isMap;
	int m_frameType;
	double m_scaleX;
	double m_scaleY;
	bool m_previewBusy;

public:
	Ui::hnMergeLittleFrameThresholdDlg ui;
};
