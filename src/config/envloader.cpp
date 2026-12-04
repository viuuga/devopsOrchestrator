#include "envloader.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QStringList>
#include <QTextStream>

namespace {

constexpr int maximumParentDepth = 4;

QStringList searchRoots()
{
    QStringList roots;
    roots << QDir::currentPath();

    if (QCoreApplication::instance())
        roots << QCoreApplication::applicationDirPath();

    roots << QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
             + QStringLiteral("/DevOpsOrchestrator");

    return roots;
}

QString expandHome(const QString &value)
{
    if (value == QLatin1String("~"))
        return QDir::homePath();

    if (value.startsWith(QLatin1String("~/")))
        return QDir::homePath() + value.mid(1);

    return value;
}

bool isValidKey(const QString &key)
{
    if (key.isEmpty())
        return false;

    const QChar first = key.at(0);
    if (!first.isLetter() && first != QLatin1Char('_'))
        return false;

    for (const QChar character : key) {
        if (!character.isLetterOrNumber() && character != QLatin1Char('_'))
            return false;
    }

    return true;
}

} // namespace

QString EnvLoader::findEnvFile()
{
    const QString explicitPath = qEnvironmentVariable("DEVOPS_ENV_FILE");
    if (!explicitPath.isEmpty()) {
        const QFileInfo info(expandHome(explicitPath));
        if (info.exists() && info.isFile())
            return info.absoluteFilePath();
    }

    QStringList visited;
    for (const QString &root : searchRoots()) {
        QDir directory(root);

        for (int depth = 0; depth <= maximumParentDepth; ++depth) {
            const QString candidate = directory.absoluteFilePath(QStringLiteral(".env"));
            if (!visited.contains(candidate)) {
                visited.append(candidate);

                const QFileInfo info(candidate);
                if (info.exists() && info.isFile())
                    return info.absoluteFilePath();
            }

            if (!directory.cdUp())
                break;
        }
    }

    return QString();
}

bool EnvLoader::loadFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    QTextStream stream(&file);

    while (!stream.atEnd()) {
        QString line = stream.readLine();

        if (line.startsWith(QChar(0xFEFF)))
            line.remove(0, 1);

        line = line.trimmed();

        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;

        if (line.startsWith(QLatin1String("export ")))
            line = line.mid(7).trimmed();

        const int separator = line.indexOf(QLatin1Char('='));
        if (separator <= 0)
            continue;

        const QString key = line.left(separator).trimmed();
        if (!isValidKey(key))
            continue;

        QString value = line.mid(separator + 1).trimmed();

        if (value.size() >= 2) {
            const QChar first = value.at(0);
            const QChar last = value.at(value.size() - 1);

            if ((first == QLatin1Char('"') && last == QLatin1Char('"'))
                || (first == QLatin1Char('\'') && last == QLatin1Char('\''))) {
                value = value.mid(1, value.size() - 2);
            }
        }

        value = expandHome(value);

        const QByteArray encodedKey = key.toUtf8();
        if (qEnvironmentVariableIsEmpty(encodedKey.constData()))
            qputenv(encodedKey.constData(), value.toUtf8());
    }

    return true;
}

QString EnvLoader::loadDefault()
{
    const QString path = findEnvFile();
    if (path.isEmpty())
        return QString();

    if (!loadFile(path))
        return QString();

    return path;
}
