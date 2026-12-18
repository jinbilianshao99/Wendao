# M0 设计验收报告（设计自检，不代替用户验收）
输入 DevKit v1.0.0（SHA‑256 和原件见[导读](REVIEW_M0.md)），独立解压工作副本，原件保留；非 Git 仓库，git rev-parse 返回128，无项目源码可构建。
|DevKit 指令|本次证据|结论|
|---|---|---|
|核心循环、选择与机会成本|[GDD](GAME_DESIGN.md)、[独立连锁](systems/07_CAUSALITY.md)|候审|
|各系统输入、状态、输出、失败交互与例子|[十份系统规格](systems/INDEX.md)、[实体/外键](DATA_MODEL.md)|候审|
|架构、IPC、存档与替代|[架构](ARCHITECTURE.md)、[IO](systems/08_IO.md)、[ADR](decisions/INDEX.md)|候审|
|参考机、性能与可玩性、终局阈值|[测试计划](TEST_PLAN.md)|设计目标；运行 NOT RUN|
|稳定需求、阶段、用例、交接|[追踪](REQUIREMENTS.md)、[路线](IMPLEMENTATION_ROADMAP.md)、[交接](HANDOFF.md)|静态交叉核对|
**实查范围**：输入ZIP安全解包、文件与来源摘要；设计树 Markdown 本地链接、R/T的唯一和覆盖、JSON解析、示例物品及配方引用、流水按资产与源汇的余额/因果结构、结果 ZIP 完整性。命令/计数详见 evidence/STATIC_CHECKS.txt，辅助复核方法在 evidence/verify_design.py（非游戏实现）。不把一次手算或静态验证等同模拟执行。
**未执行：**CLI、引擎、UI、存档迁移、跨平台运行、稳定性、分布/性能、用户盲测；无实现，全部 NOT RUN。产品/架构/阈值待用户批准，M0 设计提交≠里程碑已签收；M1 未启动。
