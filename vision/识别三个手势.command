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

printf '手势识别启动，默认检查串口。握拳转向，松开停止，V 字切换方向标志。按 Q 退出。\n'
exec ./.venv-yolo/bin/python code/gesture_recognition.py "$@"
