# 《问道苍生》M1 模拟内核 · v0.1.0
**从这里开始：[五分钟跑通三天模拟](docs/M1_QUICKSTART.md)。** M0 已由负责人确认；本包交付 M1 源码与可复查的验证结果，等待 M1 签收。当前交付是命令行内核，不是带画面的试玩版。

- [本阶段验收报告](docs/milestones/M1/ACCEPTANCE.md) · [审查及修复记录](docs/milestones/M1/REVIEW.md)
- [内核行为、输入和错误码](docs/milestones/M1/KERNEL_CONTRACT.md) · [工具版本/依赖](docs/milestones/M1/DEPENDENCIES.md)
- [进度](docs/PROGRESS.md) · [下一位研发者的交接](docs/HANDOFF.md) · [M0 游戏设计](docs/GAME_DESIGN.md)
- `include/ascension/` 公共领域 API；`src/` 模拟与摘要；`cli/` 命令行；`fixtures/` 四份可复盘的世界输入与冻结预期；`tests/` 内核/黑盒回归；`evidence/M1/` 运行证据；`tools/check_release.py` 从本 ZIP 验证干净构建。

---

> 下文为 M0 交付时的历史记录；当前状态以上文为准。

# 《问道苍生》M0 详细设计 · 待确认
请先读 [M0 评审导读](docs/REVIEW_M0.md)，再读 [游戏设计](docs/GAME_DESIGN.md)、[架构](docs/ARCHITECTURE.md) 与 [验收报告](docs/M0_ACCEPTANCE.md)。本包没有游戏实现，不会自动进入 M1。

# 问道苍生 · AI 自主研发工具包 v1.0.0
本包是研发规范与提示词，不包含游戏源码。解压到新 Git 仓库根目录；已有仓库先比较同名文件，禁止直接覆盖既有决策。
## 快速开始
1. 将 AGENTS.md 放在仓库根目录，保留 prompts、docs、templates。
2. 在 ChatGPT 项目中上传 AGENTS.md、PROJECT_CHARTER.md、ROADMAP.md，发送 prompts/00_START_M0.md。
3. 确认 M0 后，在具有仓库访问权限的 Codex 中发送「开始 M1，遵循 AGENTS.md」。普通聊天没有本地访问权限时，上传相关文件或补丁，实际测试由本地执行。
4. 每次结束更新 docs/PROGRESS.md、docs/HANDOFF.md；新会话发送「恢复项目并继续」。
5. 每阶段通过验收才推进；使用独立审查会话降低自审盲区。
## 指令索引
| 指令 | 对应文件 |
|---|---|
| 开始 M0 | prompts/00_START_M0.md |
| 开始 Mx | prompts/01_IMPLEMENT.md |
| 审查并修复 | prompts/02_REVIEW.md |
| 测试验收 | prompts/03_ACCEPTANCE.md |
| 恢复项目并继续 | prompts/04_RESUME.md |
| 继续至 Mx | prompts/05_AUTONOMOUS.md |
| 优化可玩性 | prompts/06_GAMEPLAY.md |
| 优化 UI | prompts/07_UI.md |
| 修复 Bug | prompts/08_BUGFIX.md |
| 发布版本 | prompts/09_RELEASE.md |
## 约束
简短指令是约定，不是工具自动执行机制。AI 必须能读取仓库才能执行；不能后台持续运行时，应保存检查点。所有性能目标均为建议，M0 确认后生效。
