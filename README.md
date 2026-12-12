# 智能车队招新项目

视觉与控制方向共同完成 STM32 曼波机器狗的手势交互，硬件方向负责缩微车模驱动板和机械结构设计。

## 目录

| 目录 | 内容 |
| --- | --- |
| [`vision/`](vision/) | 手势识别的 Python 源码和模型 |
| [`control/`](control/) | STM32 工程和串口协议 |
| [`hardware/pcb/`](hardware/pcb/) | 立创 EDA 工程、原理图、PCB 和 BOM |
| [`hardware/solidworks/`](hardware/solidworks/) | SolidWorks 零件和装配体 |

项目要点和进展见 [project_agent.md](project_agent.md)，AI 协作见 [AI 使用记录](docs/AI使用记录.md)。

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
