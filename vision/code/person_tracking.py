import argparse
import os
from collections import deque
from pathlib import Path

import cv2
import numpy as np


MODEL_PATH = Path(__file__).resolve().parent.parent / "models" / "yolo26n-seg.pt"
TRAIL_LENGTH = 60


def extract_positions(result):
    """提取这一帧中所有人员的 ID、中心点及水平归一化偏差。"""
    _, width = result.orig_shape
    positions = []
    if result.boxes is None:
        return positions

    for box in result.boxes:
        # xywh 的前两个值就是外接矩形的中心坐标，单位为像素。
        cx, cy, _, _ = box.xywh[0].tolist()
        person_id = int(box.id.item()) if box.id is not None else None
        error_x = (cx - width / 2) / (width / 2)
        positions.append((person_id, cx, cy, error_x))
    return positions


def update_trajectories(positions, trajectories):
    """按追踪 ID 保存最近 60 个中心点，目标离开画面后清除旧轨迹。"""
    active_ids = set()
    for person_id, cx, cy, _ in positions:
        if person_id is None:
            continue
        active_ids.add(person_id)
        if person_id not in trajectories:
            trajectories[person_id] = deque(maxlen=TRAIL_LENGTH)
        trajectories[person_id].append((round(cx), round(cy)))

    for person_id in list(trajectories):
        if person_id not in active_ids:
            del trajectories[person_id]


def draw_positions(frame, positions, trajectories):
    """在分割图上叠加人体中心、追踪轨迹和画面中线。"""
    height, width = frame.shape[:2]
    cv2.line(frame, (width // 2, 0), (width // 2, height - 1), (210, 210, 210), 1)

    for person_id, cx, cy, error_x in positions:
        center = (round(cx), round(cy))
        if person_id in trajectories and len(trajectories[person_id]) > 1:
            points = np.array(trajectories[person_id], dtype=np.int32)
            cv2.polylines(frame, [points], False, (0, 255, 255), 2, cv2.LINE_AA)
        cv2.circle(frame, center, 5, (0, 255, 255), -1)

        label = f"({center[0]}, {center[1]}) ex={error_x:+.2f}"
        text_width = cv2.getTextSize(label, cv2.FONT_HERSHEY_SIMPLEX, 0.5, 1)[0][0]
        text_x = max(0, min(center[0] + 8, width - text_width - 3))
        text_origin = (text_x, max(center[1] - 8, 15))
        cv2.putText(frame, label, text_origin, cv2.FONT_HERSHEY_SIMPLEX,
                    0.5, (0, 0, 0), 3, cv2.LINE_AA)
        cv2.putText(frame, label, text_origin, cv2.FONT_HERSHEY_SIMPLEX,
                    0.5, (0, 255, 255), 1, cv2.LINE_AA)

    cv2.putText(frame, f"People: {len(positions)}  [Q] Quit", (8, 24),
                cv2.FONT_HERSHEY_SIMPLEX, 0.65, (0, 0, 0), 3, cv2.LINE_AA)
    cv2.putText(frame, f"People: {len(positions)}  [Q] Quit", (8, 24),
                cv2.FONT_HERSHEY_SIMPLEX, 0.65, (255, 255, 255), 1, cv2.LINE_AA)


def print_positions(frame_number, positions):
    """逐帧输出位置，后续可将这些数据交给上层控制程序。"""
    if not positions:
        print(f"frame={frame_number} NO PERSON", flush=True)
        return

    for person_id, cx, cy, error_x in positions:
        track_id = person_id if person_id is not None else "pending"
        print(f"frame={frame_number} id={track_id} center=({cx:.1f}, {cy:.1f}) "
              f"error_x={error_x:+.3f}", flush=True)


def main():
    parser = argparse.ArgumentParser(description="YOLO 人体连续位置提取与追踪")
    parser.add_argument("--source", default="0", help="摄像头编号或视频文件路径")
    parser.add_argument("--device", default="cpu", help="推理设备")
    parser.add_argument("--no-show", action="store_true", help="只输出终端位置数据")
    args = parser.parse_args()

    os.environ.setdefault("ULTRALYTICS_SAFE_LOAD", "1")
    from ultralytics import YOLO

    model = YOLO(str(MODEL_PATH))
    source = int(args.source) if args.source.isdecimal() else args.source
    cap = cv2.VideoCapture(source)
    if not cap.isOpened():
        cap.release()
        raise SystemExit(f"无法打开视频源：{args.source}")

    trajectories = {}
    frame_number = 0
    try:
        while True:
            ret, frame = cap.read()
            if not ret:
                break
            frame_number += 1

            # 只检测 COCO 的 person 类（编号 0），并保留上一帧的追踪状态。
            result = model.track(
                frame, persist=True, classes=[0], tracker="bytetrack.yaml",
                imgsz=640, conf=0.25, device=args.device, verbose=False,
            )[0]

            positions = extract_positions(result)
            update_trajectories(positions, trajectories)
            print_positions(frame_number, positions)

            if not args.no_show:
                display = result.plot()
                draw_positions(display, positions, trajectories)
                cv2.imshow("Person Tracking", display)
                if cv2.waitKey(1) & 0xFF == ord("q"):
                    break
    except KeyboardInterrupt:
        pass
    finally:
        cap.release()
        if not args.no_show:
            cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
