#pragma once

#include <QByteArray>
#include <QString>
#include <QVariantList>
#include <QVector>

#include "data/containerinfo.h"

// Чистые парсеры вывода docker/podman. Выделены из ContainerWorker,
// чтобы логика разбора JSON тестировалась отдельно от запуска процессов.
namespace ContainerParser {

// `docker/podman ps --format {{json .}}`, по одному объекту на строку.
QVector<ContainerInfo> parseContainerList(const QByteArray &output,
                                          const QString &engine);

// `docker/podman images ...`, JSON-lines (docker) или JSON-массив (podman).
QVariantList parseImageList(const QByteArray &output, const QString &engine);

} // namespace ContainerParser
