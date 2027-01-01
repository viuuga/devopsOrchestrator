#include "services/scripts/scriptfilestore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

namespace {

void setError(QString *error, const QString &message)
{
    if (error)
        *error = message;
}

} // namespace

QString ScriptFileStore::sanitizeBaseName(QString name)
{
    static const QRegularExpression invalidChars(QStringLiteral("[^A-Za-z0-9_.-]"));
    QString baseName = name.trimmed();
    baseName.replace(invalidChars, QStringLiteral("_"));
    if (baseName == QLatin1String(".") || baseName == QLatin1String(".."))
        baseName = QStringLiteral("script");
    if (baseName.endsWith(QLatin1String(".sh"), Qt::CaseInsensitive))
        baseName.chop(3);
    if (baseName.isEmpty())
        baseName = QStringLiteral("script");
    return baseName;
}

QString ScriptFileStore::createExecutableScript(const QString &directory,
                                                const QString &name,
                                                const QString &body,
                                                QString *error) const
{
    if (error)
        error->clear();

    if (directory.isEmpty()) {
        setError(error, QStringLiteral("Не задан каталог скриптов."));
        return QString();
    }

    if (!QDir().mkpath(directory)) {
        setError(error, QStringLiteral("Не удалось создать каталог скриптов: %1")
                            .arg(directory));
        return QString();
    }

    const QString baseName = sanitizeBaseName(name);

    QString filePath = directory + QLatin1Char('/') + baseName
        + QLatin1String(".sh");
    int suffix = 1;
    while (QFileInfo::exists(filePath)) {
        filePath = directory + QLatin1Char('/') + baseName + QLatin1Char('_')
            + QString::number(suffix++) + QLatin1String(".sh");
    }

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setError(error, QStringLiteral("Не удалось записать файл скрипта: %1")
                            .arg(file.errorString()));
        return QString();
    }

    const QByteArray encoded = body.toUtf8();
    const qint64 written = file.write(encoded);
    const QString writeError = file.errorString();
    file.close();
    if (written != encoded.size()) {
        setError(error, QStringLiteral("Не удалось записать файл скрипта: %1")
                            .arg(writeError));
        QFile::remove(filePath);
        return QString();
    }

    QFile::setPermissions(filePath,
                          QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner
                              | QFile::ReadGroup | QFile::ExeGroup
                              | QFile::ReadOther | QFile::ExeOther);

    return filePath;
}

bool ScriptFileStore::write(const QString &filePath, const QString &body,
                            QString *error) const
{
    if (error)
        error->clear();

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setError(error, QStringLiteral("Не удалось записать файл скрипта: %1")
                            .arg(file.errorString()));
        return false;
    }

    const QByteArray encoded = body.toUtf8();
    const qint64 written = file.write(encoded);
    const QString writeError = file.errorString();
    file.close();
    if (written != encoded.size()) {
        setError(error, QStringLiteral("Не удалось записать файл скрипта: %1")
                            .arg(writeError));
        return false;
    }

    return true;
}

QString ScriptFileStore::read(const QString &filePath) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(file.readAll());
}
