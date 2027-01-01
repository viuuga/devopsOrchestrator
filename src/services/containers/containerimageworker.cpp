#include "services/containers/containerimageworker.h"

#include <QFileInfo>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>

#include "services/containers/containerparser.h"
#include "services/containers/containerprocess.h"

ContainerImageWorker::ContainerImageWorker(QObject *parent)
    : QObject(parent)
{
}

void ContainerImageWorker::refreshAvailability()
{
    m_dockerAvailable = ContainerProcess::commandSucceeds(
        QStringLiteral("docker"), QStringList() << QStringLiteral("--version"), 5000);
    m_podmanAvailable = ContainerProcess::commandSucceeds(
        QStringLiteral("podman"), QStringList() << QStringLiteral("--version"), 5000);
}

void ContainerImageWorker::listImages()
{
    refreshAvailability();
    QVariantList all;

    auto collect = [&](const QString &engine, const QStringList &args) -> bool {
        QByteArray out;
        if (!ContainerProcess::runSync(engine, args, 15000, &out, nullptr))
            return false;
        const QVariantList images = ContainerParser::parseImageList(out, engine);
        for (const QVariant &image : images)
            all.append(image);
        return true;
    };

    if (m_dockerAvailable) {
        collect(QStringLiteral("docker"),
                QStringList() << QStringLiteral("images")
                              << QStringLiteral("--format")
                              << QStringLiteral("{{json .}}"));
    }
    if (m_podmanAvailable) {
        const bool podmanOk = collect(QStringLiteral("podman"),
                QStringList() << QStringLiteral("images")
                              << QStringLiteral("--format")
                              << QStringLiteral("json"));
        // На случай сборок podman без `--format json` — fallback на {{json .}}.
        if (!podmanOk) {
            collect(QStringLiteral("podman"),
                    QStringList() << QStringLiteral("images")
                                  << QStringLiteral("--format")
                                  << QStringLiteral("{{json .}}"));
        }
    }

    emit imagesListed(all);
}

void ContainerImageWorker::pullImage(const QString &engine, const QString &image)
{
    if (!ContainerProcess::isSupportedEngine(engine)) {
        emit imagePulled(false, tr("Неизвестный движок контейнеров: %1").arg(engine));
        return;
    }
    if (image.trimmed().isEmpty()) {
        emit imagePulled(false, tr("Укажите образ (например, nginx:latest или docker.io/library/nginx)."));
        return;
    }

    QByteArray err;
    const bool ok = ContainerProcess::runSync(engine, QStringList() << QStringLiteral("pull") << image.trimmed(),
                            300000, nullptr, &err);
    if (ok) {
        emit imagePulled(true, tr("Образ %1 загружен через %2.").arg(image.trimmed(), engine));
    } else {
        emit imagePulled(false, ContainerProcess::decoded(err).isEmpty()
                                    ? tr("Не удалось загрузить образ %1.").arg(image.trimmed())
                                    : ContainerProcess::decoded(err));
    }
}

void ContainerImageWorker::createContainer(const QString &engine,
                                      const QString &image,
                                      const QString &name,
                                      const QString &dockerfilePath,
                                      const QString &buildContext)
{
    if (!ContainerProcess::isSupportedEngine(engine)) {
        emit containerCreated(false, tr("Неизвестный движок контейнеров: %1").arg(engine));
        return;
    }
    if (image.trimmed().isEmpty()) {
        emit containerCreated(false, tr("Укажите образ для создания контейнера."));
        return;
    }

    QString imageToCreate = image.trimmed();
    const QString containerName = name.trimmed().isEmpty()
        ? imageToCreate.section(QLatin1Char('/'), -1).section(QLatin1Char(':'), 0, 0)
        : name.trimmed();

    // Необязательная модификация через Dockerfile.
    if (!dockerfilePath.trimmed().isEmpty()) {
        const QString dockerfile = dockerfilePath.trimmed();
        QString context = buildContext.trimmed();
        if (context.isEmpty())
            context = QFileInfo(dockerfile).path();

        const QString buildTag = containerName + QStringLiteral("-image");
        QByteArray err;
        const bool built = ContainerProcess::runSync(engine,
                                   QStringList() << QStringLiteral("build")
                                                 << QStringLiteral("-t") << buildTag
                                                 << QStringLiteral("-f") << dockerfile
                                                 << context,
                                   600000, nullptr, &err);
        if (!built) {
            emit containerCreated(false, ContainerProcess::decoded(err).isEmpty()
                                           ? tr("Не удалось собрать образ из Dockerfile.")
                                           : ContainerProcess::decoded(err));
            return;
        }
        imageToCreate = buildTag;
    }

    QByteArray err;
    const bool ok = ContainerProcess::runSync(engine,
                            QStringList() << QStringLiteral("create")
                                          << QStringLiteral("--name") << containerName
                                          << imageToCreate,
                            120000, nullptr, &err);
    if (ok) {
        emit containerCreated(true, tr("Контейнер %1 создан из образа %2.")
                                      .arg(containerName, imageToCreate));
    } else {
        emit containerCreated(false, ContainerProcess::decoded(err).isEmpty()
                                         ? tr("Не удалось создать контейнер %1.").arg(containerName)
                                         : ContainerProcess::decoded(err));
    }
}
