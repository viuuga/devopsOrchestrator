#include "services/containers/containerparser.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QVariantMap>

QVector<ContainerInfo> ContainerParser::parseContainerList(
    const QByteArray &output, const QString &engine)
{
    QVector<ContainerInfo> list;

    const QLatin1String newline("\n");
    int start = 0;
    while (start < output.size()) {
        int end = output.indexOf(newline, start);
        if (end < 0)
            end = output.size();

        QByteArray line = output.mid(start, end - start).trimmed();
        start = end + 1;
        if (line.isEmpty())
            continue;

        QJsonDocument doc = QJsonDocument::fromJson(line);
        if (doc.isNull() || !doc.isObject())
            continue;

        const QJsonObject obj = doc.object();

        ContainerInfo container;
        container.engine = engine;

        QString id = obj.value(QStringLiteral("ID")).toString();
        if (id.isEmpty())
            id = obj.value(QStringLiteral("Id")).toString();
        if (id.isEmpty())
            id = obj.value(QStringLiteral("ContainerID")).toString();
        container.id = id;

        const QJsonValue namesValue = obj.value(QStringLiteral("Names"));
        QString name;
        if (namesValue.isArray()) {
            const QJsonArray names = namesValue.toArray();
            if (!names.isEmpty() && names.first().isString())
                name = names.first().toString();
        } else if (namesValue.isString()) {
            name = namesValue.toString();
        }
        container.name = name;

        const QJsonValue imageValue = obj.value(QStringLiteral("Image"));
        container.image = imageValue.isString() ? imageValue.toString() : QString();

        const QJsonValue stateValue = obj.value(QStringLiteral("State"));
        container.state = stateValue.isString() ? stateValue.toString() : QString();

        const QJsonValue statusValue = obj.value(QStringLiteral("Status"));
        container.status = statusValue.isString() ? statusValue.toString() : QString();

        if (container.id.isEmpty())
            container.id = container.name;
        if (container.id.isEmpty())
            continue;

        list.append(container);
    }
    return list;
}

QVariantList ContainerParser::parseImageList(const QByteArray &output,
                                             const QString &engine)
{
    QVariantList list;

    auto appendImage = [&](const QJsonObject &obj) {
        QVariantMap map;
        map.insert(QStringLiteral("engine"), engine);

        QString repository = obj.value(QStringLiteral("Repository")).toString();
        if (repository.isEmpty())
            repository = obj.value(QStringLiteral("RepositoryName")).toString();
        QString tag = obj.value(QStringLiteral("Tag")).toString();

        QString name;
        const QJsonValue namesValue = obj.value(QStringLiteral("Names"));
        if (namesValue.isArray()) {
            const QJsonArray namesArray = namesValue.toArray();
            if (!namesArray.isEmpty() && namesArray.first().isString())
                name = namesArray.first().toString();
        } else if (namesValue.isString()) {
            name = namesValue.toString();
        }

        if (name.isEmpty())
            name = obj.value(QStringLiteral("Name")).toString();
        if (name.isEmpty())
            name = obj.value(QStringLiteral("ImageName")).toString();

        if (name.isEmpty() && !repository.isEmpty() && repository != QStringLiteral("<none>")) {
            name = repository;
            if (!tag.isEmpty() && tag != QStringLiteral("<none>"))
                name += QStringLiteral(":") + tag;
        }

        QString id = obj.value(QStringLiteral("ID")).toString();
        if (id.isEmpty())
            id = obj.value(QStringLiteral("Id")).toString();
        if (id.isEmpty())
            id = obj.value(QStringLiteral("ImageID")).toString();

        map.insert(QStringLiteral("name"), name);
        map.insert(QStringLiteral("image"), name);
        map.insert(QStringLiteral("repository"), repository);
        map.insert(QStringLiteral("tag"), tag);
        map.insert(QStringLiteral("id"), id);
        map.insert(QStringLiteral("size"), obj.value(QStringLiteral("Size")).toVariant());

        list.append(map);
    };

    const QByteArray trimmed = output.trimmed();
    if (trimmed.isEmpty())
        return list;

    // Podman `--format json` отдаёт массив.
    if (trimmed.startsWith('[')) {
        QJsonParseError error;
        const QJsonDocument doc = QJsonDocument::fromJson(trimmed, &error);
        if (!doc.isNull() && doc.isArray()) {
            for (const QJsonValue &value : doc.array()) {
                if (value.isObject())
                    appendImage(value.toObject());
            }
            return list;
        }
    }

    // JSON-lines: по одному объекту на строку.
    const QLatin1String newline("\n");
    int start = 0;
    while (start < output.size()) {
        int end = output.indexOf(newline, start);
        if (end < 0)
            end = output.size();
        QByteArray line = output.mid(start, end - start).trimmed();
        start = end + 1;
        if (line.isEmpty())
            continue;
        QJsonDocument doc = QJsonDocument::fromJson(line);
        if (doc.isNull() || !doc.isObject())
            continue;
        appendImage(doc.object());
    }
    return list;
}
