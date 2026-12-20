#!/bin/bash
set -e
cd -- "$(dirname -- "$0")"

if [[ ! -x ./.venv-yolo/bin/python ]]; then
    printf '找不到 .venv-yolo，请先准备 Python 环境。\n'
    exit 1
fi

if [[ ! -f models/yolo26s-pose-hands.pt || ! -f models/yolo26n_hand-gesture_12c_v1.pt ]]; then
    printf '找不到手部关键点或手势识别模型。\n'
    exit 1
fi

printf '手势识别已启动。握拳 START，张掌 STOP，V 字 REVERSE。按 Q 退出。\n'
exec ./.venv-yolo/bin/python gesture_recognition.py "$@"
