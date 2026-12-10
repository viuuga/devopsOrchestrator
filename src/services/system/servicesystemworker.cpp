#include "services/system/servicesystemworker.h"

#include <QTimer>

#include "services/process/commandrunner.h"
#include "services/system/serviceaction.h"
#include "services/system/systemctl.h"
#include "services/system/systempoller.h"
#include "services/system/systemstatewriter.h"

namespace {

constexpr int defaultPollIntervalMs = 10000;

} // namespace

ServiceSystemWorker::ServiceSystemWorker(const AppConfig &config, QObject *parent)
    : QObject(parent)
    , m_config(config)
{
}

ServiceSystemWorker::~ServiceSystemWorker()
{
    shutdown();
}

void ServiceSystemWorker::initialize()
{
    if (m_pollTimer)
        return;

    // Все QObject-помощники создаются здесь, а не в конструкторе: initialize()
    // выполняется уже в фоновом потоке. Иначе QProcess/QTimer получили бы
    // affinity интерфейсного потока и не могли бы работать из worker-потока.
    m_pollTimer = new QTimer(this);
    m_writer = new SystemStateWriter(m_config, this);
    m_poller = new ServicePoller(this);
    m_actionRunner = new ServiceAction(this);

    connect(m_writer, &SystemStateWriter::statusChanged,
            this, &ServiceSystemWorker::databaseStatusChanged);
    connect(m_poller, &ServicePoller::pollCompleted,
            this, &ServiceSystemWorker::onPollCompleted);
    connect(m_poller, &ServicePoller::refreshingChanged,
            this, &ServiceSystemWorker::refreshingChanged);
    connect(m_actionRunner, &ServiceAction::completed,
            this, &ServiceSystemWorker::onActionCompleted);
    connect(m_pollTimer, &QTimer::timeout,
            this, &ServiceSystemWorker::requestRefresh);

    m_pollIntervalMs = m_config.systemPollIntervalMs > 0
                           ? m_config.systemPollIntervalMs
                           : defaultPollIntervalMs;
    m_pollTimer->setInterval(m_pollIntervalMs);

    // Первичное подключение к БД и проверка схемы. Результат придёт в
    // databaseStatusChanged через SystemStateWriter.
    m_writer->initialize();

    m_pollTimer->start();
    requestRefresh();

    // Действие могло быть поставлено в очередь до того, как фоновый поток
    // успел создать обработчик.
    if (!m_actionQueue.isEmpty())
        startNextAction();
}

void ServiceSystemWorker::shutdown()
{
    if (m_pollTimer)
        m_pollTimer->stop();
    if (m_poller)
        m_poller->stop();
    if (m_actionRunner)
        m_actionRunner->stop();
    if (m_writer)
        m_writer->close();

    m_polling = false;
    m_actionRunning = false;
    m_actionQueue.clear();
    m_hasPendingAction = false;
}

void ServiceSystemWorker::requestRefresh()
{
    // До ввода пароля sudo фоновый опрос невозможен: команды запускаются
    // через sudo -n и завершатся ошибкой. После авторизации интерфейс
    // попросит обновление ещё раз.
    if (!CommandRunner::credentialsReady())
        return;

    m_pollRequested = true;

    if (m_polling)
        return;

    startPoll();
}

void ServiceSystemWorker::requestAction(const QString &unitName,
                                        const QString &action)
{
    if (unitName.isEmpty() || action.isEmpty())
        return;

    if (!CommandRunner::credentialsReady()) {
        emit actionFinished(unitName, action, false, tr("Требуется пароль sudo."));
        return;
    }

    if ((m_actionRunning || m_hasPendingAction)
        && m_currentAction.unitName == unitName
        && m_currentAction.action == action) {
        return;
    }

    for (const ActionRequest &request : m_actionQueue) {
        if (request.unitName == unitName && request.action == action)
            return;
    }

    m_actionQueue.enqueue({unitName, action});
    updateActionState();

    if (!m_actionRunning && !m_hasPendingAction)
        startNextAction();
}

void ServiceSystemWorker::startNextAction()
{
    if (!m_actionRunner)
        return;

    if (m_actionRunning || m_hasPendingAction)
        return;

    if (m_actionQueue.isEmpty()) {
        updateActionState();
        return;
    }

    m_currentAction = m_actionQueue.dequeue();
    m_actionRunning = true;
    m_actionRunner->run(m_currentAction.action, m_currentAction.unitName);
    updateActionState();
}

void ServiceSystemWorker::onActionCompleted(bool success, QString message)
{
    if (!m_actionRunning)
        return;

    m_actionRunning = false;

    m_pendingActionSuccess = success;
    m_pendingActionMessage = std::move(message);
    m_hasPendingAction = true;

    updateActionState();

    // Сразу читаем состояние системы и пишем его в БД, не дожидаясь таймера.
    requestRefresh();
}

void ServiceSystemWorker::updateActionState()
{
    const bool busy = m_actionRunning || m_hasPendingAction
                      || !m_actionQueue.isEmpty();

    QString current;
    if (m_actionRunning || m_hasPendingAction) {
        current = m_currentAction.action + QLatin1Char(' ')
                  + m_currentAction.unitName;
    } else if (!m_actionQueue.isEmpty()) {
        const ActionRequest &next = m_actionQueue.head();
        current = next.action + QLatin1Char(' ') + next.unitName;
    }

    emit actionStateChanged(busy, current);
}

void ServiceSystemWorker::startPoll()
{
    if (m_polling || !m_poller)
        return;

    if (!CommandRunner::credentialsReady())
        return;

    m_pollRequested = false;

    if (!Systemctl::isAvailable()) {
        reportError(tr("systemctl не найден. Управление службами доступно "
                       "только в системах с systemd."));
        completePendingAction(false);
        return;
    }

    m_polling = true;
    m_poller->startPoll();
}

void ServiceSystemWorker::onPollCompleted(QVector<ServiceState> entries,
                                          bool success, QString error)
{
    m_polling = false;
    if (m_pollTimer)
        m_pollTimer->start();

    bool written = false;
    QString failureReason;

    if (success) {
        written = m_writer->write(entries);

        // Сигнал об обновлении отправляется только после успешной записи
        // в БД: интерфейс не должен видеть состояние раньше базы.
        if (written) {
            m_lastError.clear();
            emit databaseUpdated();
        } else {
            failureReason = m_writer->errorString();
            if (failureReason.isEmpty())
                failureReason = error;
            reportError(failureReason);
        }
    } else {
        failureReason = error;
        reportError(failureReason);
    }

    // Если во время опроса завершилось ручное действие, результаты текущего
    // опроса могли быть прочитаны до его применения. Не сохраняем устаревшее
    // состояние и сразу опрашиваем систему снова.
    if (success && m_hasPendingAction && m_pollRequested) {
        QTimer::singleShot(0, this, &ServiceSystemWorker::startPoll);
        return;
    }

    completePendingAction(written, failureReason);

    // Внеплановый запрос, пришедший во время опроса, выполняем после
    // обработки результата. Для успешного опроса данные уже записаны,
    // поэтому дополнительный опрос лишь уточняет состояние.
    if (m_pollRequested)
        QTimer::singleShot(0, this, &ServiceSystemWorker::startPoll);
}

void ServiceSystemWorker::completePendingAction(bool databaseWritten,
                                                const QString &failureReason)
{
    if (!m_hasPendingAction)
        return;

    const ActionRequest request = m_currentAction;
    bool success = m_pendingActionSuccess;
    QString message = std::move(m_pendingActionMessage);

    if (success && !databaseWritten) {
        QString reason = failureReason;
        if (reason.isEmpty())
            reason = tr("нет подтверждённого состояния из PostgreSQL");

        message = message.isEmpty()
            ? tr("Команда выполнена, но состояние не удалось обновить: %1")
                  .arg(reason)
            : tr("%1 Состояние не удалось обновить: %2").arg(message, reason);
        success = false;
    }

    m_hasPendingAction = false;
    m_currentAction = ActionRequest();

    emit actionFinished(request.unitName, request.action, success, message);
    updateActionState();
    startNextAction();
}

void ServiceSystemWorker::reportError(const QString &message)
{
    if (message.isEmpty() || message == m_lastError)
        return;

    m_lastError = message;
    emit errorOccurred(message);
}
