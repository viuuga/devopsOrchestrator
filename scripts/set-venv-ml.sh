#!/bin/bash
# setup_venv.sh — создаёт venv в заданной папке, обновляет pip, ставит пакеты, выводит команду активации

set -euo pipefail

# 1. Проверка аргумента
if [[ $# -ne 1 ]]; then
    echo "Usage: $0 /absolute/path/to/project_dir"
    exit 1
fi

TARGET_DIR="$1"

if [[ ! "$TARGET_DIR" = /* ]]; then
    echo "Error: path must be absolute"
    exit 1
fi

if [[ ! -d "$TARGET_DIR" ]]; then
    echo "Error: directory '$TARGET_DIR' does not exist"
    exit 1
fi

VENV_DIR="$TARGET_DIR/venv"

# 2. Проверка python3
if ! command -v python3 &>/dev/null; then
    echo "Error: python3 not found in PATH"
    exit 1
fi

# 3. Создание venv
echo "Creating venv at $VENV_DIR ..."
python3 -m venv "$VENV_DIR"

# 4. Обновление pip
echo "Upgrading pip ..."
"$VENV_DIR/bin/pip" install --upgrade pip

# 5. Установка пакетов
PACKAGES=(
    numpy
    pandas
    scikit-learn
    matplotlib
    scipy
    xgboost
    catboost
    lightgbm
    optuna
    torch
)

echo "Installing packages: ${PACKAGES[*]} ..."
"$VENV_DIR/bin/pip" install "${PACKAGES[@]}"

# 6. Сохранить requirements.txt
"$VENV_DIR/bin/pip" freeze > "$TARGET_DIR/requirements.txt"
echo "Saved requirements.txt to $TARGET_DIR/requirements.txt"

# 7. Вывод команды активации (готовая к копированию)
echo "source $VENV_DIR/bin/activate.fish"