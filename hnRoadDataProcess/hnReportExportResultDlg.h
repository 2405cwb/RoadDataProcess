#pragma once

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDesktopWidget>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStringList>
#include <QTextCursor>
#include <QUrl>
#include <QVBoxLayout>

// 出表提示单独使用可调大小的对话框，默认展开全部明细。
class hnReportExportResultDlg : public QDialog
{
public:
    // 输出目录可打开，错误条目保留换行供查看和复制。
    hnReportExportResultDlg(const QString& qstrDirectory, const QStringList& qstrErrors, bool bInterrupted, QWidget* pParent)
        : QDialog(pParent), m_qstrDirectory(qstrDirectory), m_pDetails(new QPlainTextEdit(this))
    {
        setWindowTitle(QStringLiteral("报表导出结果"));
        setWindowFlags(windowFlags() | Qt::WindowMinMaxButtonsHint);
        QRect screenArea = QApplication::desktop()->availableGeometry();
        if (pParent)
        {
            screenArea = QApplication::desktop()->availableGeometry(pParent);
        }
        setMinimumSize(qMin(640, screenArea.width() - 40), qMin(360, screenArea.height() - 60));
        resize(qMin(920, screenArea.width() - 40), qMin(600, screenArea.height() - 60));

        QVBoxLayout* pLayout = new QVBoxLayout(this);
        pLayout->setContentsMargins(20, 16, 20, 16);
        pLayout->setSpacing(12);
        QString qstrSummary = QStringLiteral("报表已处理，共 %1 项提示").arg(qstrErrors.size());
        if (bInterrupted)
        {
            qstrSummary = QStringLiteral("报表导出中断");
        }
        QLabel* pSummary = new QLabel(qstrSummary, this);
        QFont heading = pSummary->font();
        heading.setBold(true);
        pSummary->setFont(heading);
        pLayout->addWidget(pSummary);

        QLabel* pDirectory = new QLabel(QStringLiteral("输出目录：%1").arg(QDir::toNativeSeparators(qstrDirectory)), this);
        pDirectory->setTextFormat(Qt::PlainText);
        pDirectory->setTextInteractionFlags(Qt::TextSelectableByMouse);
        pDirectory->setWordWrap(true);
        pLayout->addWidget(pDirectory);

        // 显示纯文本，避免项目名等内容被解析成富文本；始终从首条提示开始。
        m_pDetails->setReadOnly(true);
        m_pDetails->setPlainText(qstrErrors.join(QStringLiteral("\n\n")));
        m_pDetails->setLineWrapMode(QPlainTextEdit::WidgetWidth);
        m_pDetails->moveCursor(QTextCursor::Start);
        m_pDetails->setAccessibleName(QStringLiteral("报表导出明细"));
        pLayout->addWidget(m_pDetails, 1);

        QDialogButtonBox* pButtons = new QDialogButtonBox(this);
        QPushButton* pCopy = pButtons->addButton(QStringLiteral("复制明细"), QDialogButtonBox::ActionRole);
        QPushButton* pOpen = pButtons->addButton(QStringLiteral("打开输出目录"), QDialogButtonBox::ActionRole);
        QPushButton* pClose = pButtons->addButton(QStringLiteral("关闭"), QDialogButtonBox::RejectRole);
        connect(pCopy, &QPushButton::clicked, this, &hnReportExportResultDlg::copyDetails);
        connect(pOpen, &QPushButton::clicked, this, &hnReportExportResultDlg::openDirectory);
        connect(pButtons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        pClose->setDefault(true);
        pLayout->addWidget(pButtons);
    }

private:
    // 一次复制完整文本，便于定位或转发多项报表提示。
    void copyDetails()
    {
        QApplication::clipboard()->setText(m_pDetails->toPlainText());
    }

    // 打开本次输出目录，保留结果窗口以便继续核对。
    void openDirectory()
    {
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_qstrDirectory));
    }

    QString m_qstrDirectory;
    QPlainTextEdit* m_pDetails;
};
