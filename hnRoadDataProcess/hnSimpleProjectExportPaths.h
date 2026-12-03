#pragma once
#include <QDir>
#include <QFileInfo>
#include <QStringList>
#include <qt_windows.h>

// 简易工程目录保护：以真实路径比较，避免大小写、相对路径和目录联接绕过检查。
class hnSimpleProjectExportPaths
{
public:
    QString normalizedPath(const QString& path) const
    {
        QFileInfo info(QDir::cleanPath(QDir::fromNativeSeparators(path)));
        // Qt 5.8 的 canonicalFilePath 不会解析 Windows 目录联接，使用系统实际路径。
        const QString absolute = QDir::toNativeSeparators(info.absoluteFilePath());
        HANDLE handle = CreateFileW(reinterpret_cast<LPCWSTR>(absolute.utf16()), 0,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        if (handle == INVALID_HANDLE_VALUE)
        {
            return QString();
        }
        wchar_t buffer[32768];
        const DWORD length = GetFinalPathNameByHandleW(handle, buffer, 32768, 0);
        CloseHandle(handle);
        if (length == 0 || length >= 32768)
        {
            return QString();
        }
        QString resolved = QString::fromWCharArray(buffer, static_cast<int>(length));
        if (resolved.startsWith(QStringLiteral("\\\\?\\UNC\\"), Qt::CaseInsensitive))
        {
            resolved = QStringLiteral("\\\\") + resolved.mid(8);
        }
        else if (resolved.startsWith(QStringLiteral("\\\\?\\")))
        {
            resolved = resolved.mid(4);
        }
        return QDir::cleanPath(QDir::fromNativeSeparators(resolved));
    }

    bool validate(const QStringList& sources, const QString& outputDirectory, QString& error) const
    {
        error.clear();
        if (outputDirectory.trimmed().isEmpty() || !QDir(outputDirectory).exists())
        {
            error = QStringLiteral("请选择一个存在的输出目录。");
            return false;
        }
        const QString output = normalizedPath(outputDirectory);
        if (output.isEmpty())
        {
            error = QStringLiteral("无法解析输出目录，请检查目录访问权限。");
            return false;
        }
        for (int index = 0; index < sources.size(); ++index)
        {
            if (sources.at(index).isEmpty())
            {
                continue;
            }
            const QString source = normalizedPath(sources.at(index));
            if (source.isEmpty())
            {
                error = QStringLiteral("无法解析源工程目录：%1").arg(sources.at(index));
                return false;
            }
            const QString parent = normalizedPath(QFileInfo(source).absolutePath());
            const QString prefix = source.endsWith(QLatin1Char('/')) ? source : source + QLatin1Char('/');
            if (output.compare(parent, Qt::CaseInsensitive) == 0 ||
                output.compare(source, Qt::CaseInsensitive) == 0 ||
                output.startsWith(prefix, Qt::CaseInsensitive))
            {
                error = QStringLiteral("不能选择当前工程的上级目录、工程目录或其内部目录。\n"
                    "请另选独立的输出目录，防止导出文件与源工程冲突。\n\n工程目录：%1\n所选目录：%2")
                    .arg(QDir::toNativeSeparators(source), QDir::toNativeSeparators(output));
                return false;
            }
        }
        return true;
    }
};
