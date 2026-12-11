#!/bin/bash

set -euo pipefail

# Абсолютные пути
PROJECT_DIR="/home/viuuga/projects/myProjects/subhub"
SCRIPT_DIR="/home/viuuga/Рабочий стол/subhub utilities"

echo "=== Начинаем пересоздание базы данных ==="

# 1. Очистка директорий
echo "[1/5] Очистка директорий"

rm -rf "$PROJECT_DIR/uploads"
sudo rm -rf "$PROJECT_DIR/postgres-data/pgdata"

# 2-4. Podman команды
echo "[2/5] Остановка контейнера subhub-db"
sudo -u viuuga podman stop subhub-db 2>/dev/null || echo "Контейнер не запущен"

echo "[3/5] Удаление контейнера subhub-db..."
sudo -u viuuga podman rm subhub-db 2>/dev/null || echo "Контейнер не существует"

echo "[4/5] Удаление образа postgres..."
IMAGE_ID=$(sudo -u viuuga podman images --format "{{.ID}}" --filter "reference=postgres" 2>/dev/null)
if [ -n "$IMAGE_ID" ]; then
    echo "Найден образ postgres с ID: $IMAGE_ID, удаляем..."
    sudo -u viuuga podman rmi "$IMAGE_ID"
else
    echo "Образ postgres не найден"
fi

# 5. Запуск базы данных
echo "[5/5] Запуск базы данных..."
cd "$PROJECT_DIR"
./dev-tools/run-database.sh

# 6. Миграции
echo "=== Выполнение миграций ==="
sleep 5
cd "$PROJECT_DIR"
./gradlew flywayMigrate

echo "=== Готово! ==="