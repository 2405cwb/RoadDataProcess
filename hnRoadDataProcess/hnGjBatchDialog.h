#pragma once

#include "hnGjConvertSourceService.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QTableWidget>
#include <QVBoxLayout>

class hnGjBatchDialog : public QDialog
{
public:
	explicit hnGjBatchDialog(QWidget* pParent)
		: QDialog(pParent), m_pCounty(new QLineEdit(this)), m_pTable(new QTableWidget(0, 3, this))
	{
		// 工程信息只读，导出编号可逐行修改。
		setWindowTitle(QStringLiteral("国检导出信息"));
		resize(760, 340);
		auto pLayout = new QVBoxLayout(this);
		auto pForm = new QFormLayout;
		m_pCounty->setPlaceholderText(QStringLiteral("6 位数字"));
		pForm->addRow(QStringLiteral("本批次县级行政区划代码"), m_pCounty);
		pLayout->addLayout(pForm);
		m_pTable->setHorizontalHeaderLabels(QStringList() << QStringLiteral("工程")
			<< QStringLiteral("原区划代码") << QStringLiteral("导出路线编号"));
		m_pTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
		m_pTable->setColumnWidth(2, 170);
		m_pTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
		pLayout->addWidget(m_pTable);
		auto pButtons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
		pLayout->addWidget(pButtons);
		connect(pButtons, &QDialogButtonBox::accepted, this, &hnGjBatchDialog::accept);
		connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	}

	void addProject(int nIndex, const QString& strName, const QString& strCounty, const QString& strRoute)
	{
		// 老工程的组合编号可能已带原区划，拆出可编辑的路线部分。
		const int nRow = m_pTable->rowCount();
		m_pTable->insertRow(nRow);
		m_pTable->setItem(nRow, 0, new QTableWidgetItem(strName));
		m_pTable->setItem(nRow, 1, new QTableWidgetItem(strCounty));
		const bool bComposite = !strCounty.isEmpty() && strRoute.size() > strCounty.size()
			&& strRoute.endsWith(strCounty);
		auto pEdit = new QLineEdit(bComposite ? strRoute.left(strRoute.size() - strCounty.size()) : strRoute);
		m_pTable->setCellWidget(nRow, 2, pEdit);
		m_mapEdits.insert(nIndex, pEdit);
	}

	QString countyCode() const
	{
		// 以本批次输入为准。
		return m_pCounty->text().trimmed();
	}

	QMap<int, QString> routeCodes() const
	{
		// 跳过无效工程后仍按原始序号匹配。
		QMap<int, QString> mapCodes;
		for (auto it = m_mapEdits.constBegin(); it != m_mapEdits.constEnd(); ++it)
			mapCodes.insert(it.key(), it.value()->text().trimmed());
		return mapCodes;
	}

	void accept() override
	{
		// 校验失败保留已输入的内容。
		if (!hnGjNaming::validCounty(countyCode()))
		{
			QMessageBox::warning(this, windowTitle(), QStringLiteral("县级行政区划代码必须为 6 位数字。"));
			m_pCounty->setFocus();
			return;
		}
		for (QLineEdit* pEdit : m_mapEdits)
		{
			if (!hnGjNaming::validRoute(pEdit->text()))
			{
				QMessageBox::warning(this, windowTitle(), QStringLiteral("路线编号不能为空或包含文件名禁用字符。"));
				pEdit->setFocus();
				return;
			}
		}
		QDialog::accept();
	}

private:
	QLineEdit* m_pCounty;
	QTableWidget* m_pTable;
	QMap<int, QLineEdit*> m_mapEdits;
};
