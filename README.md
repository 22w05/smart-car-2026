# 智能车队招新项目

视觉与控制方向共同完成 STM32 曼波机器狗的手势交互，硬件方向负责缩微车模驱动板和机械结构设计。

## 目录

| 目录 | 内容 |
| --- | --- |
| [`vision/`](vision/) | 手势识别、人体检测与追踪程序、四份模型及人体分割训练资料 |
| [`control/`](control/) | STM32 工程和串口协议 |
| [`hardware/pcb/`](hardware/pcb/) | 立创 EDA 工程、原理图、PCB 和 BOM |
| [`hardware/solidworks/`](hardware/solidworks/) | SolidWorks 零件和装配体 |

项目要点和进展见 [project_agent.md](project_agent.md)，AI 协作见 [AI 使用记录](docs/AI使用记录.md)。

## 视觉工程运行

视觉工程已汇总至 `main`，后续开发在 [vision 分支](https://github.com/22w05/smart-car-2026/tree/vision) 进行。源码位于 `vision/code/`，三个预训练模型及自训练人体分割模型位于 `vision/models/`。在本地 Python 虚拟环境中安装 `ultralytics`、`opencv-python`、`numpy`、`pyserial` 和 `lap`。已在 macOS 的 Python 3.14.3 环境验证。

从 `vision/` 目录启动（Windows 可先激活自己的 Python 虚拟环境，使用 `python` 执行对应脚本）：

```bash
./.venv-yolo/bin/python code/gesture_recognition.py
./.venv-yolo/bin/python code/person_tracking.py
```

Mac 上也可双击 `识别三个手势.command` 或 `人体连续追踪.command`。手势程序默认自动查找并打开 CH340 USB TTL 串口（9600），连接成功后开始识别并发送控制指令。握拳时按当前方向转向，松开停止，V 字切换下次转向的方向。可通过 `--port` 指定本机设备名（如 `COM3`）。

视觉方向的评分项目、四个模型的分工和串口联调说明见 [视觉方向考核与使用说明](vision/README.md)，数据、标注与自训练结果见 [人体实例分割训练说明](vision/人体分割训练/标注说明.md)。

## 控制和硬件

最新控制工程已合入 [control/](control/)，后续开发在 [control 分支](https://github.com/22w05/smart-car-2026/tree/control) 进行。顶层新版固件 USART2 使用 115200 8N1 和四字节指令帧；视觉程序当前使用此前实物验证的 9600 单字节协议。新版联调需要完成帧格式、停止指令及心跳适配，详见 [视觉联调说明](vision/README.md)。

硬件方向的资料见 [缩微车模结构与电气需求分析](hardware/缩微车模结构与电气需求分析.pdf) 和 [驱动板原理图与 PCB 设计方案](hardware/pcb/驱动板原理图与PCB设计方案.md)。

## 分支协作

`main` 保存稳定版本，`vision`、`control`、`hardware` 分别用来开发各方向的工程。三名成员各用自己的 GitHub 账号提交，并及时推送到对应分支。

阶段成果通过 PR 合入 `main`，由一名队友复核，选择 **Create a merge commit** 保留原始提交。阶段联调通过后，在 `main` 的对应提交上打版本标签并推送，例如 `v0.1.0`。

## Commit 规范

格式为 `<类型>(<模块>): <具体改动>`。每次提交聚焦一项改动，模块用 `vision`、`control`、`hardware` 或 `repo`。

| 类型 | 用途 |
| --- | --- |
| `feat` | 新功能 |
| `fix` | 问题修复 |
| `docs` | 文档与记录 |
| `refactor` | 重构 |
| `chore` | 工程配置和维护 |

- `feat(vision): 增加握拳手势识别`
- `fix(control): 修正串口停止指令解析`
- `docs(hardware): 更新驱动板元器件清单`
