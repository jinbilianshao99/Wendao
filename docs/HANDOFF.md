# v0.10.0 交接
内容 ID `content.m10.sects1`；保持宗门、旧八族群、地方药社三者语义分开。世志从 `include/ascension/worldbook.hpp` 生成，地图只消费引擎授予的已知情报。请保留历史投影及历史存档哈希。发布验收与后续缺口见[报告](milestones/PLAY10/RELEASE.md)。

---

# 当前交接 · v0.9.0
从 [试玩指南](../试玩指南.md) 入门；[规则与验收](milestones/PLAY09/RELEASE.md)。开发者须继续保持遗藏状态权威、NPC 自主、迁移不回填过去、旧档只读。将未来更深探索设计成与已有修炼和 NPC 选择有关的旅程，而非独立奖励按钮。

---

# 当前交接 · v0.8.0
解压新包，先试种子 101 的乡野求助，再试不出手只推进游戏时间。要比较两种做法，可在行动前保存到新的独立槽位。下一轮可从目前这一类有真实物资约束的求助拓展到新题材，不要用读档重新写入过去。新版本可向前读旧普通档，旧版不可读新档。 [说明、已验和未验](milestones/PLAY08/RELEASE.md)。

---

# 当前交接 · v0.7.0
[试玩](../试玩指南.md) · [版本验收与边界](milestones/PLAY07/RELEASE.md)。建议用三条不同行为验证变化：不干预只过时间；运货并履约；留在镇上经营药社。用一份 0.6.1 旧档、一个全新种子各跑一遍，保存、关窗、重开；不要在旧版中覆盖新档。

---

> 最新 v0.6.1：桌面开局与输入恢复修复。范围、重现、验证和适用边界见[修复说明](../修复说明.md)。

# 当前交接 · v0.6.0
启动与旧档：[试玩指南](../试玩指南.md)。先运行全套 CTest，再运行 UI 单测和真实双进程测试；发布证据及剩余项目见[验收报告](milestones/PLAY06/RELEASE.md)。进阶建议是负责人试玩后记录三个独立种子下哪条路线最愿意重玩，再增内容；暂不进入宗门和战区。

---
# M5 交接
从 [项目快速开始](../README.md) 启动，按 [最终报告](milestones/M5/RELEASE.md) 复测。下一步是人工签收/参考机复核，不要把旧阶段的“下一步”当成 M6 授权。

---
以下保留旧阶段历史记录。

# M1 交接 · v0.1.0
1. 源头是获确认的 M0-design-1.0 的隔离副本；其 SHA 见[实施单](milestones/M1/TASK.md)。无远端提交、发布或用户工作树写入。恢复顺序仍为 AGENTS → 总纲/路线/进度/决策 → 本页。
2. 先照[快速上手](M1_QUICKSTART.md)建无测试依赖 CLI，再照 D 节打开 Catch2。用 `fixtures/intro.replay` 查看角色3在小时2寿尽，不能领取本应同刻完成的闭关收益。所有世界重放仅需要建世内容、seed 和投递记录，无墙钟。
3. 变更规则时先查[契约](milestones/M1/KERNEL_CONTRACT.md)。把新测试加入 `tests/`；不能因测试失败而覆盖金样。如果更改规范格式/规则或确定性，先版本化并解释旧世界差异。对照 [R/T 映射](REQUIREMENTS.md)、[日志](../evidence/M1/)和[验收](milestones/M1/ACCEPTANCE.md)。
4. 尚无可加载快照、地图、Windows 原生测试记录、规模/内存预算或人工试玩结论。有真实版本线索的风险列入[审查](milestones/M1/REVIEW.md)。负责人确认 M1 且要求 M2 后，才用该阶段提示开始地图；不得提前通过 M2。

---

> 下文为 M0 交付时的历史记录；当前状态以上文为准。

# M0 交接
版本 M0-design-1.0，资料基线 DevKit v1.0.0。源包不含 .git 或源码，未创建远端分支/commit；本包是独立设计基线，无须也没有覆盖既有工作副本。
- 已完成：需求 R01–R24、T01–T24 的设计契约，模拟时序、数据模型、案例、ADR、路线与验收；可复查证据见[M0报告](M0_ACCEPTANCE.md)。
- 涉及：AGENTS/总纲/原路线/提示词/模板保留，README、PROGRESS、DECISIONS、HANDOFF、CHANGELOG 增补或更新；新增主要设计位于 docs/、样本在 design_samples/，原始包另置 evidence/。
- 风险：1000人百年预算未经 benchmark；市场通胀、NPC 闲置、UI上手及 Windows 原子替换需实际验证，不能靠本次文档解决。当前没有被隐瞒的实装结果。
- 恢复顺序：AGENTS.md → docs/PROJECT_CHARTER.md → docs/ROADMAP.md → docs/PROGRESS.md → docs/DECISIONS.md → 本文件 → docs/REVIEW_M0.md → docs/TEST_PLAN.md。待确认：三组核心决定；无其他必须外采的前置。
- 用户若要求修改，仅修 M0 并更新记录；经用户明确确认并指令开始 M1 后才读取 prompts/milestones/M1.md、01_IMPLEMENT、02_REVIEW、03_ACCEPTANCE，执行 K1–K4。不得把当前交接当授权。

## 首次发行打包
在干净目录中使用 CMake Release 构建 out/l 和 out/w 的 sim-worker，后者使用 MinGW x64 和 -static。ui 内 npm ci、npm run build。取官方 Electron 45.8.1 x64 发行包，核对 SHASUMS256 后 Linux 解压到 runtime/linux-x64，Windows zip 放 out/。仓库根目录执行 bash packaging/build.sh linux 和 bash packaging/build.sh win（NSIS 3.0.4.1，zlib/libpng 许可，makensis 需在 PATH 中）。生成物在 out/release。后续需原生 Windows 桌面验收。
