import argparse
import os
from collections import deque
from pathlib import Path

import cv2
import numpy as np
import serial
from serial.tools import list_ports


MODEL_DIR = Path(__file__).resolve().parent.parent / "models"
POSE_MODEL = MODEL_DIR / "yolo26s-pose-hands.pt"
GESTURE_MODEL = MODEL_DIR / "yolo26n_hand-gesture_12c_v1.pt"

COMMANDS = {"FIST": "START", "PALM": "STOP", "V_SIGN": "REVERSE"}
DETECTED_GESTURES = {"fist": "FIST", "palm": "PALM", "peace": "V_SIGN"}
MOTION_BYTES = {"FORWARD": 0x05, "BACKWARD": 0x06, "STOP": 0x03,
                "LEFT": 0x07, "RIGHT": 0x08}
CH340_USB_ID = (0x1A86, 0x7523)
UNKNOWN = "UNKNOWN"
V_CONFIDENCE = 0.65
GESTURE_CONFIDENCE = 0.75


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
    """结合手部关键点和直接手势检测，同时返回是否存在手部。"""
    primary_box = None
    pose_gesture = UNKNOWN
    if pose_result.keypoints is not None and len(pose_result.keypoints) > 0:
        hands = pose_result.keypoints.data.cpu().numpy()
        boxes = pose_result.boxes.xyxy.cpu().numpy()
        areas = np.maximum(boxes[:, 2:] - boxes[:, :2], 0).prod(axis=1)
        gestures = [classify_pose(hand) for hand in hands]

        # 多只手同时出现时，张掌的停止指令优先。
        if "PALM" in gestures:
            return "PALM", "ANGLE", True

        primary = int(np.argmax(areas))
        primary_box = boxes[primary]
        pose_gesture = gestures[primary]
        if pose_gesture == "V_SIGN":
            return "V_SIGN", "ANGLE", True

    # 倾斜的手有时无法提取关键点，仍使用直接手势模型继续检查 V 字。
    detection = detector.predict(
        pose_result.orig_img, imgsz=800, conf=0.45, device=device, verbose=False,
    )[0]
    hand_present = primary_box is not None or len(detection.boxes) > 0
    if len(detection.boxes) > 0:
        candidates = detection.boxes.xyxy.cpu().numpy()
        scores = detection.boxes.conf.cpu().numpy()
        if primary_box is None:
            matching = np.arange(len(candidates))
        else:
            matching = np.flatnonzero(box_iou(primary_box, candidates) >= 0.35)

        if len(matching) > 0:
            best = int(matching[np.argmax(scores[matching])])
            class_id = int(detection.boxes.cls[best].item())
            label = detection.names[class_id]
            confidence = float(scores[best])
            method = f"YOLO: {label} {confidence:.2f}"

            # V 字的直接识别可以修正不稳定的关节结果。
            if label == "peace" and confidence >= V_CONFIDENCE:
                return "V_SIGN", method, True
            if pose_gesture == "FIST":
                # 清楚检测到相互矛盾的手势时，避免 V 字关键点误差触发转向。
                if confidence >= GESTURE_CONFIDENCE and label in ("middle_finger", "like"):
                    return UNKNOWN, method, True
                if confidence >= GESTURE_CONFIDENCE and label == "palm":
                    return "PALM", method, True
                return "FIST", "ANGLE", True

            gesture = DETECTED_GESTURES.get(label, UNKNOWN)
            if confidence >= GESTURE_CONFIDENCE and gesture != "V_SIGN":
                if gesture == "PALM" or (gesture == "FIST" and primary_box is not None):
                    return gesture, method, True
            return UNKNOWN, method, True

    if pose_gesture == "FIST":
        return "FIST", "ANGLE", True
    return UNKNOWN, "UNCERTAIN" if hand_present else "NO HAND", hand_present


class GestureConfirmation:
    """握拳与张掌连续确认，V 字使用滑动窗口并防止重复切换。"""

    def __init__(self, required_frames=4):
        self.required_frames = required_frames
        self.candidate = UNKNOWN
        self.count = 0
        self.confirmed = UNKNOWN
        self.non_fist_count = 0
        self.v_votes = deque(maxlen=required_frames + 2)
        self.v_latched = False
        self.no_hand_count = 0

    def update(self, gesture, hand_present=True):
        # 持续没有识别到握拳时，即使其他手势在变化，也应解除转向状态。
        self.non_fist_count = 0 if gesture == "FIST" else self.non_fist_count + 1
        self.v_votes.append(gesture == "V_SIGN")
        self.no_hand_count = 0 if hand_present else self.no_hand_count + 1
        if self.no_hand_count >= self.required_frames * 2:
            self.v_latched = False
            self.v_votes.clear()

        if gesture == self.candidate:
            self.count += 1
        else:
            self.candidate = gesture
            self.count = 1

        # 默认最近 6 帧中有 4 帧为 V 字，即可切换方向一次。
        if (gesture == "V_SIGN" and not self.v_latched
                and sum(self.v_votes) >= self.required_frames):
            self.confirmed = "V_SIGN"
            self.v_latched = True
            return "REVERSE"

        if self.count >= self.required_frames and gesture != self.confirmed:
            self.confirmed = gesture
            if gesture in ("FIST", "PALM"):
                self.v_latched = False
                self.v_votes.clear()
                return COMMANDS[gesture]

        if self.confirmed == "FIST" and self.non_fist_count >= self.required_frames:
            self.confirmed = UNKNOWN
        return None


def send_command(connection, action):
    """向 STM32 发送单个十六进制命令字节。"""
    code = MOTION_BYTES[action]
    written = connection.write(bytes([code]))
    if written != 1:
        raise serial.SerialTimeoutException(f"发送 {action} 失败")
    connection.flush()

    label = f"{action} 0x{code:02X}"
    print(f"TX: {label}", flush=True)
    return label


class RobotController:
    """将手势指令转换成机器狗的转向状态和串口命令。"""

    def __init__(self, connection, direction="LEFT"):
        self.connection = connection
        self.direction = direction
        self.turning = False
        self.last_command = "NONE"

    def handle_command(self, command):
        print(f"COMMAND: {command}", flush=True)

        if command == "START":
            self.last_command = send_command(self.connection, self.direction)
            self.turning = True
        elif command == "STOP":
            self.last_command = send_command(self.connection, "STOP")
            self.turning = False
        elif command == "REVERSE":
            # V 字只切换方向标志，下一次确认握拳时才发送对应的转向字节。
            self.direction = "RIGHT" if self.direction == "LEFT" else "LEFT"
            print(f"Next turn: {self.direction} 0x{MOTION_BYTES[self.direction]:02X}",
                  flush=True)

    def update(self, confirmed_gesture, command):
        if self.turning and confirmed_gesture != "FIST" and command != "STOP":
            self.handle_command("STOP")
        if command is not None:
            self.handle_command(command)


def draw_status(frame, gesture, method, confirmation, controller):
    mode = "TURN ACTIVE" if controller.turning else "STOPPED"
    if gesture == "V_SIGN":
        progress = f"V votes: {sum(confirmation.v_votes)}/{confirmation.required_frames}"
    else:
        progress = (f"Confirm: {min(confirmation.count, confirmation.required_frames)}"
                    f"/{confirmation.required_frames}")
    lines = [
        f"Gesture: {gesture} ({method})",
        f"{progress}   Stable: {confirmation.confirmed}",
        f"Turn: {controller.direction} 0x{MOTION_BYTES[controller.direction]:02X}"
        f"   {mode}   [SERIAL]",
        f"Last command: {controller.last_command}   [Q] Quit",
    ]
    cv2.rectangle(frame, (0, 0), (frame.shape[1], 119), (28, 28, 28), -1)
    for index, line in enumerate(lines):
        cv2.putText(frame, line, (8, 23 + index * 28), cv2.FONT_HERSHEY_SIMPLEX,
                    0.58, (240, 240, 240), 1, cv2.LINE_AA)


def run_recognition(args, pose_model, gesture_model, controller):
    source = int(args.source) if args.source.isdecimal() else args.source
    confirmation = GestureConfirmation(args.confirm_frames)
    previous_gesture = None

    results = pose_model.predict(source=source, stream=True, imgsz=640, conf=0.35,
                                 device=args.device, verbose=False, save=False)
    try:
        for result in results:
            gesture, method, hand_present = detect_gesture(result, gesture_model, args.device)
            if gesture != previous_gesture:
                print(f"Gesture: {gesture} ({method})", flush=True)
                previous_gesture = gesture

            command = confirmation.update(gesture, hand_present)
            controller.update(confirmation.confirmed, command)

            if not args.no_show:
                frame = result.plot()
                draw_status(frame, gesture, method, confirmation, controller)
                cv2.imshow("Gesture Control", frame)
                if cv2.waitKey(1) & 0xFF == ord("q"):
                    break
    except KeyboardInterrupt:
        pass
    finally:
        try:
            # 退出程序时，如果之前启动过转向，主动发送停止指令。
            if controller.turning:
                controller.handle_command("STOP")
        finally:
            results.close()
            if not args.no_show:
                cv2.destroyAllWindows()


def resolve_serial_port(port):
    """根据 USB 厂商及设备编号查找当前 CH340，或使用指定串口。"""
    if port is not None:
        return port

    ports = list(list_ports.comports())
    matches = [item.device for item in ports if (item.vid, item.pid) == CH340_USB_ID]
    if len(matches) == 1:
        return matches[0]

    if len(matches) > 1:
        raise SystemExit(f"检测到多个 CH340 串口：{'、'.join(matches)}。请使用 --port 指定目标设备。")

    available = "、".join(item.device for item in ports) or "无"
    raise SystemExit(f"未检测到 CH340 USB TTL。当前可见串口：{available}。请连接设备或使用 --port 指定串口。")


def main():
    parser = argparse.ArgumentParser(description="YOLO 实时手势识别与串口控制")
    parser.add_argument("--source", default="0", help="摄像头编号、图片或视频路径")
    parser.add_argument("--confirm-frames", type=int, default=4, help="连续确认帧数")
    parser.add_argument("--device", default="cpu", help="推理设备")
    parser.add_argument("--no-show", action="store_true", help="只输出终端识别结果")
    parser.add_argument("--port", nargs="?", help="串口设备路径（默认自动查找 CH340 USB TTL）")
    parser.add_argument("--baudrate", type=int, default=9600, help="串口波特率")
    parser.add_argument("--direction", choices=["left", "right"], default="left",
                        help="握拳首次启动时的转向方向")
    args = parser.parse_args()
    if args.confirm_frames < 1:
        parser.error("--confirm-frames 必须大于等于 1")

    port = resolve_serial_port(args.port)
    print(f"正在检查串口：{port} ({args.baudrate} bps)", flush=True)
    try:
        connection = serial.serial_for_url(
            port, baudrate=args.baudrate, timeout=1, write_timeout=1,
        )
    except (serial.SerialException, ValueError) as exc:
        available = "、".join(port.device for port in list_ports.comports()) or "无"
        raise SystemExit(
            f"串口连接失败：{exc}\n"
            f"当前可见串口：{available}\n"
            "请连接 USB TTL 或使用 --port 指定正确设备。"
        ) from exc

    try:
        with connection:
            print(f"串口已打开：{port} ({args.baudrate} bps)", flush=True)

            os.environ.setdefault("ULTRALYTICS_SAFE_LOAD", "1")
            from ultralytics import YOLO

            pose_model = YOLO(str(POSE_MODEL))
            gesture_model = YOLO(str(GESTURE_MODEL))
            controller = RobotController(connection, args.direction.upper())
            run_recognition(args, pose_model, gesture_model, controller)
    except serial.SerialException as exc:
        raise SystemExit(f"串口通信失败：{exc}") from exc


if __name__ == "__main__":
    main()
