# 问道苍生 v0.10.0 · 山河列宗

[下载安装包](https://github.com/jinbilianshao99/Wendao/releases/tag/v0.10.0) · [试玩指南](试玩指南.md) · [世界志](docs/WORLDBOOK.md)

- Linux x86_64 图形桌面在下载目录运行 `bash Wendao-0.10.0-Linux-x64.run`，然后从应用菜单启动。安装到 `~/.local/share/Wendao-0.10.0`，卸载时移走该目录和 `~/.local/share/applications/wendao.desktop`。
- Windows x64 双击 `Wendao-0.10.0-Windows-x64-Setup.exe`，安装后从开始菜单启动。可在系统应用列表卸载。安装包未签名。
- 两端均按当前用户安装，包含 Electron 和引擎。首次进入选择「新建旅程」。存档位于 Electron 用户数据目录的 `wendao-cangsheng-desktop/worldslots`，请单独备份。

从源码运行需要 CMake、C++20 编译器、Node.js 和 npm。在 Linux 仓库根目录执行

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target sim-worker -j4
cd ui
npm ci
npm run build
npm start
```

下方是历次完整试玩压缩包的记录。其中预装的运行时和引擎不随 Git 源码分发。

---
# 问道苍生 v0.10.0 · 山河列宗

单机离线修仙。在沉璧川，河水会改道，一本旧河籍却能沿用几百年。住在药津的人不一定学医；你可以接商单挣路费，追着一纸宗门招帖赶路，或不拜任何山门。

**Linux x86_64 快速开始：** 完整解压到新目录，运行 `bash 开始试玩.sh`。先新建旅程；或读取以前的槽位，本版读取旧原档不会覆盖旧代文件。
- [第一次游玩与三宗入门](试玩指南.md)
- [沉璧川世志：四籍三宗](docs/WORLDBOOK.md)
- [v0.10.0 实现、验证与范围](docs/milestones/PLAY10/RELEASE.md)
- 下文为历史版记录；旧版首屏入口不等于新版首屏。

---

# 问道苍生 v0.9.0 · 寻境悟道
Linux x86_64：完整解压到一个新目录，在其中运行 `bash 开始试玩.sh`，无需联网或安装 npm。种子 **101** 新建旅程，从 **寻境** 开始。勘探后是在遗址中参悟，还是取材用于炼丹、交易，由你决定；当地修士也可能先到。
[试玩指南](试玩指南.md) · [规则、工程验收与已知边界](docs/milestones/PLAY09/RELEASE.md)。下方保留旧版变更记录。

---

# 问道苍生 v0.8.0 · 山野闻踪
单机、离线、没有必做主线。**Linux x86_64 快速开始：** 完整解压到新目录，进入包含 `开始试玩.sh` 的目录，运行 `bash 开始试玩.sh`。无需 npm，无需下载 Electron。先新建旅程，或者读取已有存档。[如何玩](试玩指南.md) · [本轮规则与验收边界](docs/milestones/PLAY08/RELEASE.md)。

---

# 问道苍生 v0.7.0 · 行商与山门
**Linux x86_64 完整解压，在包含本文件的目录运行：**
```bash
bash 开始试玩.sh
```
无需安装 npm、无需联网。先在标题区点击「新建旅程」；如有旧档，按原槽位读取。旧目录可以保留，不必覆盖它。本包包含桌面、引擎、配套运行时、源码与测试。
- [五分钟上手与版本兼容](试玩指南.md)
- [本次范围、验证与已知缺口](docs/milestones/PLAY07/RELEASE.md)
- 本版扩充两条可不参与的路线：沿邻境运送实货、手作药筛；或在白露药镇加入药社并参与互助。旧版送信、药行、切磋和修炼仍可独立游玩。以下章节为历次发行记录。

---

# 问道苍生 · 山行试炼 v0.6.1

**首次来玩：** 从完整解压目录运行 `bash 开始试玩.sh`，再点「新建旅程」，或选原存档槽点「读取」。界面无法操作请看[修复说明](修复说明.md)。
**准备试玩？** Linux x86_64 图形桌面：完整解压，在本目录运行 `bash 开始试玩.sh`。包内 Linux Electron、界面与模拟器配套；不需要安装 npm 包。桌面要求、Windows 和旧档说明见 [试玩指南](试玩指南.md)。

从白露药镇任选三条路：替本地修士送信，边走边修；采药炼丹，跨区比价；或邀约成年修士切磋，见好便收。世界时间与 NPC 会随行动推进。目标只记手账、不派强制主线。

- **本版**：[试玩指南](试玩指南.md) · [执行与验收报告](docs/milestones/PLAY06/RELEASE.md) · [研发交接](docs/HANDOFF.md)。
- 替换 UI 源码后，在 `ui/` 运行 `npm ci && npm run build && npm start`。单纯用源码包内的预建界面只需 `npm ci && npm start`。不启用任何联网游戏服务。
- 原有能力保留，本次不是 M7 全量验收：无大型宗门经营、战争、完整炼器、夺宝击杀、联网。想从 M5 升级，请先另建存档槽。

---

以下是 **历史 M5 开发基线**（旧版本的验证数字不代表本版）。

# 问道苍生 · M5 可玩切片（0.5.0）
单机、确定性、高自由度的修仙世界原型。你能见到 NPC 在没有玩家指令时迁行、谋生、采药、修炼；可以参与，也可以单纯观望。这里不是预先写好的任务链。M6 战斗、M7 完整生产市场和 M8 宗门政治未开发，本包不把原型称作正式成品。

## 第一次运行（桌面）
1. 将整个 ZIP 解压到你有写权限的普通目录，不要在压缩包内运行。安装支持的 Node.js/npm（详见 [桌面说明](ui/README.md)）。首次获取 Electron 运行时需要联网；没有随包附送数百 MB 的 Electron 或 node_modules。
2. 进入 `ui` 文件夹运行 `npm ci`。本包包含已构建的前端；若改过源码，再运行 `npm run build`。
3. 将适用于本机的 `sim-worker`（Linux x64）或 `sim-worker.exe`（Windows x64）放在 `ui/bin/`。若该处已有对应文件，直接用。Linux 若解压工具不保留权限，执行 `chmod +x bin/sim-worker`。源码编译见下节。
4. 在 `ui` 执行 `npm start`；新建角色、选择种子。到地图查看当前地区药材，采药会占用时间并减少野外库存；查看自己修为，安排吐纳或休息。点当地人物交谈、求教，或去邻区。观察 24 小时再复查人与物资。保存后推进一段时间，再读档核对之前的时辰。档案位为 1–32 位英文字母、数字或下划线。冒险尝试前先另存一档。
5. 遇到失败请看原因：无药可等次日再生，封路应改道，修为/引物/冷却不符合条件则不会暗扣材料。存档损坏不会自动覆盖原件，可显式选择“上一代”。不要删除正在运行的存档目录。

## 独立编译、测试
需要 CMake ≥3.20、C++20/C 编译器、Python 3.8+（测试才需要）。源代码内已锁定 SQLite、JSON、Catch2；编译引擎不需要网络，无需系统 SQLite 开发包。推荐 64 位 Release 构建。
```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```
Linux 单配置生成器产物通常是 `build/sim-worker`；Windows Visual Studio 通常是 `build/Release/sim-worker.exe`，复制到 `ui/bin/`。不需要测试时可在配置命令加 `-DBUILD_TESTING=OFF`。随包 Linux x64 二进制实际引用至 GLIBC_2.38、GLIBCXX_3.4.32。系统提示找不到对应版本时请在本机从源码重建，不要替换系统 libc。编译改动不会自动替换 `ui/bin` 里的旧程序。
```sh
# 示例：不启动 GUI，用同一内核让一个世界自主运行十年
./build/sim-worker --bench 101 10
# 回归：M1 的原 CLI、冻结种子与旧重放仍保留，不代替 M5 桌面
./build/sim-cli --help
```
百年命令每年输出一行 JSON；程序正常到第100行后结束。仅需打开桌面，不要手工运行 stdio worker 并向其输入普通文本。

## 读这个包
- [最终执行与验收报告](docs/milestones/M5/RELEASE.md)：交付范围、具体证据、未验收项和优先级。
- [IPC、存档与数据恢复](docs/milestones/M5/PROTOCOL.md) · [客户端、依赖与启动故障](ui/README.md)
- [测试指标和门槛](docs/TEST_PLAN.md) · [原始项目总纲](docs/PROJECT_CHARTER.md) · [当前进度](docs/PROGRESS.md)
- `include/ascension` 和 `src`：领域/模拟，`worker`：独立引擎进程，`ui`：Electron + React + TypeScript + PixiJS，`evidence`：真实验证记录。
- 若只看 M1 遗留入口，见 [M1 发布说明](docs/M1_RELEASE_README.md)。M5 设计取舍见 [决策记录](docs/milestones/M5/DECISIONS.md)。
