#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

// Работа со скриптами и файловой системой ВНУТРИ контейнера: проверка наличия,
// копирование с хоста, запуск с потоковыми логами и интерактивный просмотр /
// редактирование файлов. Выделено из ContainerWorker. QProcess — только в
// фоновом потоке через CommandRunner.
class ContainerScriptWorker : public QObject
{
    Q_OBJECT

public:
    explicit ContainerScriptWorker(QObject *parent = nullptr);

    // Проверить, есть ли скрипт по пути внутри контейнера.
    Q_INVOKABLE void scriptExistsInContainer(const QString &requestId,
                                             const QString &engine,
                                             const QString &identifier,
                                             const QString &containerPath);

    // Скопировать скрипт с хоста в контейнер по пути containerPath.
    Q_INVOKABLE void copyScriptToContainer(const QString &engine,
                                           const QString &identifier,
                                           const QString &hostPath,
                                           const QString &containerPath);

    // Запустить скрипт ВНУТРИ контейнера по пути containerPath с потоковым выводом логов.
    Q_INVOKABLE void runContainerScript(const QString &engine,
                                        const QString &identifier,
                                        const QString &containerPath);

    // -------- Интерактивная работа с файлами внутри контейнера --------
    Q_INVOKABLE void listDirectory(const QString &engine,
                                   const QString &identifier,
                                   const QString &path);
    Q_INVOKABLE void readFileInContainer(const QString &engine,
                                         const QString &identifier,
                                         const QString &filePath);
    Q_INVOKABLE void writeFileInContainer(const QString &engine,
                                          const QString &identifier,
                                          const QString &filePath,
                                          const QString &content);
    Q_INVOKABLE void createDirectoryInContainer(const QString &engine,
                                                const QString &identifier,
                                                const QString &dirPath);
    Q_INVOKABLE void deleteEntryInContainer(const QString &engine,
                                            const QString &identifier,
                                            const QString &path);

signals:
    void scriptExistenceChecked(const QString &requestId, bool exists,
                                const QString &message);
    void scriptCopied(bool success, const QString &message);
    void containerScriptStarted(const QString &containerPath);
    void containerScriptOutput(const QString &stream, const QString &chunk);
    void containerScriptFinished(bool success, const QString &message,
                                 const QString &output);

    void directoryListed(bool success, const QString &path,
                         const QVariantList &entries, const QString &error);
    void fileRead(bool success, const QString &filePath,
                  const QString &content, const QString &error);
    void fileWritten(bool success, const QString &filePath,
                     const QString &error);
    void entryCreated(bool success, const QString &path,
                      const QString &error);
    void entryDeleted(bool success, const QString &path,
                      const QString &error);
};
