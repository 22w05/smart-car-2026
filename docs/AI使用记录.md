# AI 使用记录

使用 AI 协助项目时，按任务新增一行。人工验证写实际核对、运行或联调结果，并关联 PR 或提交。

| 日期 | 成员 | 模块 | AI 工具 | 用途与采用结果 | 人工验证 | 关联 PR 或提交 |
| --- | --- | --- | --- | --- | --- | --- |
| 2026-12-12 | @22w05 | repo | Codex | 协助拟定模块目录、分支流程和提交规范，按确认的方案写入仓库 | 成员确认建仓方案 | [`641c716`](https://github.com/22w05/smart-car-2026/commit/641c716cdb6581b48c1f1f209ac62a7275eca5f3) |
| 2026-12-18 | 待成员填写 | hardware | Codex | 根据尺寸图和评分说明整理结构、电气需求及 SolidWorks 建模流程，生成需求分析 PDF 并检查渲染和文本 | 待成员确认设计指标和实物适配 | [`667ff7d`](https://github.com/22w05/smart-car-2026/commit/667ff7d) |
| 2026-12-18 | @22w05 | repo | Codex | 对比四条远程分支的 Markdown，汇总本地各方向的进展和 AI 使用记录 | 待成员复核汇总内容 | `docs(repo): 汇总各方向项目进展和 AI 使用记录` |
| 2026-12-20 | 待成员填写 | hardware | Codex | 核对主控、电机驱动及降压芯片手册，检索开源参考电路，整理驱动板连接表、初步选型和 PCB 布局方案 | 待硬件组员核对实际电机、电池及机械安装，并绘制原理图和 PCB | 待提交 |
| 2026-12-20 | @22w05 | vision | Codex | 使用 YOLO26s 手部关键点计算关节夹角、伸展比例及拇指位置，加入轻量手势模型辅助识别握拳、张掌及 V 字；优化倾斜 V 字检测、滑动窗口确认和防重复切换 | 样图与组合视频通过，V 字正面旋转 ±30° 的样本可以识别，背向 V 字仍待优化 | [`5cca8d2`](https://github.com/22w05/smart-car-2026/commit/5cca8d2)、[`9b3541b`](https://github.com/22w05/smart-car-2026/commit/9b3541b) |
| 2026-12-20 | @22w05 | vision | Codex | 实现人体连续检测、中心位置和归一化偏差提取，复用 YOLO26n-seg 与 ByteTrack 生成追踪 ID 及轨迹 | 单人和四人样图平移视频、无人帧与追踪画面绘制通过；真实遮挡场景待验证 | [`9b3541b`](https://github.com/22w05/smart-car-2026/commit/9b3541b) |
| 2026-12-20 | @22w05 | vision/control | Codex | 实现 pyserial 单字节指令发送和握拳转向、松拳停止、V 字选向状态机；排查 HC-04 连接与透传，并改用 USB TTL 联调 | 串口回环通过；用户确认单独发送 `0x07`、`0x03` 时机器狗正确左转和停止，HC-04 回环未通过，完整实时手势联调待复测 | [`9b3541b`](https://github.com/22w05/smart-car-2026/commit/9b3541b) |
| 2026-12-20 | @22w05 | vision/repo | Codex | 修正 `vision/code/` 到 `vision/models/` 的相对路径、更新启动脚本；核对并补充本地及四个远程分支的 Markdown | 两个启动脚本由仓库之外的目录执行样图及视频验证通过；远程已有文档内容均已保留 | [`9b3541b`](https://github.com/22w05/smart-car-2026/commit/9b3541b)；本次文档汇总 |
| 2026-12-21 | @22w05 | vision | Codex | 根据自采视频切分 21 段并抽取 290 帧，使用 YOLO26n-seg 生成实例分割预标注，复查并校订部分轮廓，制作 CVAT 和 YOLO 数据集 | 用户确认预标注方案；21 段视频可读，512 个人体轮廓通过 Ultralytics 标签解析，困难遮挡帧留待复核 | [`5d525d9`](https://github.com/22w05/smart-car-2026/commit/5d525d9)、[`b94176e`](https://github.com/22w05/smart-car-2026/commit/b94176e) |
| 2026-12-21 | @22w05 | vision | Codex | 使用 226 张训练图和 54 张验证图微调 YOLO26n-seg；整理自训练权重、训练证据与视觉考核分工说明 | MPS 完成 10 epoch，验证掩膜 mAP50-95 为 0.916；新模型已在 CPU 加载并输出人体掩膜。同视频预标注验证指标仅用于内部评估 | [`5d525d9`](https://github.com/22w05/smart-car-2026/commit/5d525d9) |
| 2026-12-21 | @22w05 | vision/control | Codex | 恢复手势串口直连，根据 USB VID:PID 自动识别 CH340；核对控制分支的 USART2 配置 | 用户实物端口打开已确认；静态检查、自动识别逻辑与 `07 03 08 03` 回环通过，115200 版本待联调 | [`1283291`](https://github.com/22w05/smart-car-2026/commit/1283291) |
| 2026-12-21 | @22w05 | vision/repo | Codex | 合并最新视觉工程和训练资料至 main，汇总各方向六份 Markdown，补全模型、数据及训练结果链接 | 核对远程各分支文档、最新代码及本次合并内容；现场演示待成员复核 | `docs(repo): 同步各方向文档与视觉联调记录` |
| 2026-12-21 | @22w05 | control/hardware/repo | Codex | 合并完整控制分支，上传现有硬件需求分析 PDF，核对新版 USART2 帧协议并更新项目文档 | Git 工程目录和 PDF 文件哈希核对一致；新协议实物联调待完成 | [`b1fb8b3`](https://github.com/22w05/smart-car-2026/commit/b1fb8b3)、[`667ff7d`](https://github.com/22w05/smart-car-2026/commit/667ff7d) |
