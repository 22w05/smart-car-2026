#!/bin/bash
set -e
cd -- "$(dirname -- "$0")"

if [[ ! -x ./.venv-yolo/bin/python || ! -f models/yolo26n-seg.pt ]]; then
    printf '请确认 vision 目录里有 .venv-yolo 环境和 models/yolo26n-seg.pt 权重。\n'
    exit 1
fi

printf '人体连续追踪已启动，终端将输出人体 ID 和中心坐标。按 Q 退出。\n'
exec ./.venv-yolo/bin/python code/person_tracking.py "$@"
