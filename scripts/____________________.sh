#!/bin/bash

start_daemon() {
    local name="$1"
    if systemctl is-active --quiet "$name" 2>/dev/null; then
        echo "$name уже запущен"
        return 0
    fi
    echo "Запуск $name..."
    if sudo systemctl start "$name"; then
        echo "$name запущен"
    else
        echo "Ошибка: не удалось запустить $name" >&2
        return 1
    fi
}

start_daemon docker
start_daemon podman

podman start subhub-db

