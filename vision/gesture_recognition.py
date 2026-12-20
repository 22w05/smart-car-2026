import argparse
import os
from pathlib import Path

import cv2
import numpy as np


MODEL_DIR = Path(__file__).resolve().parent / "models"
POSE_MODEL = MODEL_DIR / "yolo26s-pose-hands.pt"
GESTURE_MODEL = MODEL_DIR / "yolo26n_hand-gesture_12c_v1.pt"

COMMANDS = {"FIST": "START", "PALM": "STOP", "V_SIGN": "REVERSE"}
DETECTED_GESTURES = {"fist": "FIST", "palm": "PALM", "peace": "V_SIGN"}
UNKNOWN = "UNKNOWN"


def joint_angle(a, b, c):
    """计算以 b 为顶点的关节夹角，单位为度。"""
    ba = a - b
    bc = c - b
    length = np.linalg.norm(ba) * np.linalg.norm(bc)
    if length < 1e-6:
        return np.nan
    cosine = np.clip(np.dot(ba, bc) / length, -1.0, 1.0)
    return np.degrees(np.arccos(cosine))


def finger_state(points, first_joint):
    """结合两处关节的夹角和指尖到手腕的距离判断手指状态。"""
    finger = points[first_joint:first_joint + 4, :2]
    wrist = points[0, :2]
    if np.any(points[first_joint:first_joint + 4, 2] < 0.5):
        return UNKNOWN

    pip_angle = joint_angle(finger[0], finger[1], finger[2])
    dip_angle = joint_angle(finger[1], finger[2], finger[3])
    if not np.isfinite([pip_angle, dip_angle]).all():
        return UNKNOWN

    root_distance = np.linalg.norm(finger[0] - wrist)
    if root_distance < 1e-6:
        return UNKNOWN
    extension = np.linalg.norm(finger[3] - wrist) / root_distance
    angle = min(pip_angle, dip_angle)

    if angle >= 150 and extension >= 1.25:
        return "STRAIGHT"
    if angle <= 130 and extension <= 1.25:
        return "BENT"
    return UNKNOWN


def classify_pose(points):
    """按食指、中指、无名指、小指的状态组合识别手势。"""
    if points.shape != (21, 3) or not np.isfinite(points).all():
        return UNKNOWN

    palm_indices = [0, 5, 9, 13, 17]
    if np.any(points[palm_indices, 2] < 0.5):
        return UNKNOWN

    states = [finger_state(points, index) for index in [5, 9, 13, 17]]
    if states == ["STRAIGHT"] * 4:
        return "PALM"

    palm_width = np.linalg.norm(points[5, :2] - points[17, :2])
    if palm_width < 1e-6 or points[4, 2] < 0.5:
        return UNKNOWN

    palm_center = points[palm_indices, :2].mean(axis=0)
    thumb_tucked = np.linalg.norm(points[4, :2] - palm_center) / palm_width <= 1.05
    if not thumb_tucked:
        return UNKNOWN

    if states == ["BENT"] * 4:
        return "FIST"

    if states == ["STRAIGHT", "STRAIGHT", "BENT", "BENT"]:
        tip_gap = np.linalg.norm(points[8, :2] - points[12, :2])
        if tip_gap / palm_width > 0.45:
            return "V_SIGN"

    return UNKNOWN


def box_iou(box, candidates):
    """计算手部框和手势检测框的交并比，用于匹配同一只手。"""
    intersection = np.maximum(
        np.minimum(box[2:], candidates[:, 2:])
        - np.maximum(box[:2], candidates[:, :2]),
        0,
    ).prod(axis=1)
    box_area = np.maximum(box[2:] - box[:2], 0).prod()
    candidate_areas = np.maximum(candidates[:, 2:] - candidates[:, :2], 0).prod(axis=1)
    union = box_area + candidate_areas - intersection
    return intersection / np.maximum(union, 1e-6)


def detect_gesture(pose_result, detector, device):
    """优先采用关节角度，关键点结果不明确时再调用手势检测模型。"""
    if pose_result.keypoints is None or len(pose_result.keypoints) == 0:
        return UNKNOWN, "NO HAND"

    hands = pose_result.keypoints.data.cpu().numpy()
    boxes = pose_result.boxes.xyxy.cpu().numpy()
    areas = np.maximum(boxes[:, 2:] - boxes[:, :2], 0).prod(axis=1)
    gestures = [classify_pose(hand) for hand in hands]

    # 多只手同时出现时，张掌的停止指令优先。
    if "PALM" in gestures:
        return "PALM", "ANGLE"

    primary = int(np.argmax(areas))
    if gestures[primary] != UNKNOWN:
        return gestures[primary], "ANGLE"

    detection = detector.predict(
        pose_result.orig_img, imgsz=800, conf=0.75, device=device, verbose=False,
    )[0]
    if len(detection.boxes) == 0:
        return UNKNOWN, "UNCERTAIN"

    candidates = detection.boxes.xyxy.cpu().numpy()
    scores = detection.boxes.conf.cpu().numpy()
    matching = np.flatnonzero(box_iou(boxes[primary], candidates) >= 0.35)
    if len(matching) == 0:
        return UNKNOWN, "UNCERTAIN"

    best = int(matching[np.argmax(scores[matching])])
    class_id = int(detection.boxes.cls[best].item())
    label = detection.names[class_id]
    gesture = DETECTED_GESTURES.get(label, UNKNOWN)
    return gesture, f"YOLO: {label} {scores[best]:.2f}"


class GestureConfirmation:
    """同一手势连续出现若干帧才产生一次指令。"""

    def __init__(self, required_frames=4):
        self.required_frames = required_frames
        self.candidate = UNKNOWN
        self.count = 0
        self.confirmed = UNKNOWN

    def update(self, gesture):
        if gesture == self.candidate:
            self.count += 1
        else:
            self.candidate = gesture
            self.count = 1

        if self.count >= self.required_frames and gesture != self.confirmed:
            self.confirmed = gesture
            return COMMANDS.get(gesture)
        return None


def send_command(command):
    # 串口协议确定后，在这里统一添加蓝牙串口发送逻辑。
    print(f"COMMAND: {command}", flush=True)


def draw_status(frame, gesture, method, confirmation, last_command):
    lines = [
        f"Gesture: {gesture} ({method})",
        f"Confirm: {min(confirmation.count, confirmation.required_frames)}"
        f"/{confirmation.required_frames}   Stable: {confirmation.confirmed}",
        f"Last command: {last_command}   [Q] Quit",
    ]
    cv2.rectangle(frame, (0, 0), (frame.shape[1], 91), (28, 28, 28), -1)
    for index, line in enumerate(lines):
        cv2.putText(frame, line, (8, 23 + index * 28), cv2.FONT_HERSHEY_SIMPLEX,
                    0.58, (240, 240, 240), 1, cv2.LINE_AA)


def main():
    parser = argparse.ArgumentParser(description="YOLO 实时手势识别")
    parser.add_argument("--source", default="0", help="摄像头编号、图片或视频路径")
    parser.add_argument("--confirm-frames", type=int, default=4, help="连续确认帧数")
    parser.add_argument("--device", default="cpu", help="推理设备")
    parser.add_argument("--no-show", action="store_true", help="只输出终端识别结果")
    args = parser.parse_args()
    if args.confirm_frames < 1:
        parser.error("--confirm-frames 必须大于等于 1")

    os.environ.setdefault("ULTRALYTICS_SAFE_LOAD", "1")
    from ultralytics import YOLO

    pose_model = YOLO(str(POSE_MODEL))
    gesture_model = YOLO(str(GESTURE_MODEL))
    source = int(args.source) if args.source.isdecimal() else args.source
    confirmation = GestureConfirmation(args.confirm_frames)
    last_command = "NONE"
    previous_gesture = None

    results = pose_model.predict(source=source, stream=True, imgsz=640, conf=0.35,
                                 device=args.device, verbose=False, save=False)
    try:
        for result in results:
            gesture, method = detect_gesture(result, gesture_model, args.device)
            if gesture != previous_gesture:
                print(f"Gesture: {gesture} ({method})", flush=True)
                previous_gesture = gesture

            command = confirmation.update(gesture)
            if command is not None:
                send_command(command)
                last_command = command

            if not args.no_show:
                frame = result.plot()
                draw_status(frame, gesture, method, confirmation, last_command)
                cv2.imshow("Gesture Control", frame)
                if cv2.waitKey(1) & 0xFF == ord("q"):
                    break
    except KeyboardInterrupt:
        pass
    finally:
        results.close()
        if not args.no_show:
            cv2.destroyAllWindows()


if __name__ == "__main__":
    main()
