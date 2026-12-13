#!/bin/bash
set -e

cd -- "$(dirname -- "$0")"

model="models/yolo26s-pose-hands.pt"
if [[ ! -x ./.venv-yolo/bin/yolo || ! -f "$model" ]]; then
    printf '请确认 vision 目录里有 .venv-yolo 环境和 %s 权重。\n' "$model" >&2
    exit 1
fi

printf '正在使用 %s。\n' "$model"
printf '%s\n' '请把手放进摄像头画面。回到终端按 Ctrl+C 结束。'
export ULTRALYTICS_SAFE_LOAD=1
exec ./.venv-yolo/bin/yolo pose predict "model=$model" source=0 show=True save=False device=cpu verbose=False "$@"
