# 项目要点与进展

- 视觉端用笔记本摄像头识别手势，通过 USB 串口给 STM32 发送指令，控制曼波机器狗转向和停止。视觉与控制方向在 `control/` 维护共用串口协议。
- 硬件方向负责独立的缩微车模任务，驱动板项目放 `hardware/pcb/`，机械零件和装配体放 `hardware/solidworks/`。
- STM32 外设和 HAL 驱动层的配置通过 CubeMX 修改，提交 `.ioc` 和相应生成结果。团队共用工程沿用各自现有的 VS Code 环境。
- 2026-12-12 建立仓库目录和协作约定，模块工程由各方向后续导入。
- 2026-12-12 视觉方向采用 Ultralytics YOLO。`vision/.venv-yolo` 的 Python 3.14.3 已通过 YOLO26n-seg 本地样图 CPU 推理，输出 4 个人体实例掩膜。首次运行 `source=0` 遇到 macOS 摄像头授权提示，后续复测已确认实时画面。遇到同样提示时，在系统设置的「隐私与安全 → 摄像头」检查运行命令的终端是否有权限。
- 2026-12-12 基础手势选用 `vision/models/yolo11n-pose-hands.pt`。现有环境使用 `ULTRALYTICS_SAFE_LOAD=1` 通过样图 CPU 推理，6 只手各输出 21 个关键点。后续根据关键点判断握拳、张掌并生成控制指令。[手部权重来源](https://github.com/chrismuntean/YOLO11n-pose-hands/blob/bda894403f378d2a298d2f88ae9d5ed6d4e9f8e3/runs/pose/train/weights/best.pt)
- 2026-12-13 新增 `vision/检查手部关键点.command`，可在访达双击，或从已有摄像头权限的 macOS 终端运行。启动脚本已通过本地样图检测；Codex 执行环境的摄像头访问被 macOS 拒绝，实时画面需在终端确认。
- 2026-12-13 用户反馈 YOLO11n 手部关键点定位偏差，启动脚本默认切换到 `vision/models/yolo26s-pose-hands.pt`。新模型在同一 Python 环境通过握拳、张掌样图推理，每只手输出 21 个关键点，待用原摄像头场景复测。原 YOLO11n 权重保留供对照。[YOLO26s 手部权重来源](https://github.com/vbalab/YOLO26s-pose-hands/blob/e96b7ec64d616ad22662d0978e860c87073f5ef8/yolo26s-pose-hands.pt)
- 2026-12-18 Mac 已安装 CVAT Community 2.86.0，部署目录 `~/cvat`，使用独立 Colima `cvat` 虚拟机（4 核、6 GiB 内存）。已验证 `http://localhost:8080` 前后端和本地管理员账户，18 个容器正常运行。视频标注可导出 Ultralytics YOLO Segmentation 格式供人体分割模型微调。
- 2026-12-19 整理 `vision` 分支的模型和启动脚本。当前版本保留 YOLO26s 手部关键点权重、YOLO26n-seg 人体分割权重及检查脚本，移除旧 YOLO11n 手部权重。已核对文件存在及启动脚本语法。
