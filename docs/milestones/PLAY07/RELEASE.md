# 行商与山门 · 0.7.0 试玩验收与实施报告

**发行形态：** Linux x86_64 图形桌面离线可玩；打包源码、锁定依赖的清单、两平台引擎与 Linux Electron。Windows x64 的此次引擎仅交叉编译链接，非完整 Windows 离线安装包。没有部署服务器或强制联网。完整解压后运行 `bash 开始试玩.sh`，旅程不会从邀请画面自动开始。

## 可验证的三条路
|实验|做法|真实代价/效果|
|---|---|---|
|第一笔承运|白露药镇的「驿路」接单，读目的地，行至邻站再交付|封存两份实货，锁定买方六枚货款与两枚运费；实到后卖方收六、玩家实际钱包加二，不能多领。可退，七天逾期退货退款。不是开界面送资源。|
|从散修到匠人|取得两份灵砂与一株药草，锻制药筛，再在有货的药池采药|灵砂来自地区灵脉；耗两份砂和一草、三时辰造一把，耐久三次。每次耗一时与一份耐久，从真实药池取两草，有药就能给药社、炼药或出售。|
|自愿参与白露济草社|入社、捐一株、在无草时领取；回头查账，或退出|每次操作耗一时。社库容量十二株；七日请领间隔不因退社重置。草从实际人物、药池到库存与领用者，相遇可建立社会记忆。远在外地不显示镇内实时底账。|

**不出手也有结果。** 两固定站点按库存、有限资金和NPC供给决定生产/运输，药社值日者采或捐、符合条件的成员领取。货车是独立的在途账目与路况结算，不模拟对应一名 NPC 的商队物理位置。游戏时间随有耗时的操作推进，不按现实墙钟。

## 技术边界与存档
新规则在单线程 C++ 世界生效，React 只发有参数约束的命令。日界顺序固定，个人运单过期可在当天非整日时辰精确触发，进度、托管账目、耐久与社团记录都是可恢复的权威状态。新内容标识 `content.m7.caravan1`、投影格式 4，SQLite 容器仍为 v2。先验证旧来源/密封/投影，才迁入 M5 或 0.6.1 并投入新经济规则。旧档原时辰之前无新药社/货运活动。新档不承诺能被旧程序打开，建议另槽保存。

核心改动：`src/play_freight.cpp`、`src/play_guild.cpp`、`src/play_market.cpp`、`src/slice.cpp`、`include/ascension/slice.hpp`、`worker/{main.cpp,store.cpp,restore.hpp}`、`ui/desktop/{protocol.cjs,worker.cjs}`、`ui/src/{livelihood.tsx,index.tsx,theme.css,types.ts}` 及对应测试。未新增运行时库。

## 实测
- 原生 CMake/Release 编译，CTest 58/58 通过、无跳过。[测试明细](../../../evidence/PLAY07/ctest.txt)。Linux x64/Windows x64 两份 worker 已分别完成构建，Windows 未原生运行。
- 在三个真实窗口尺寸（720×600、1100×760、1280×800）做了重新排版及交互检查：[窄窗驿路](../../../evidence/PLAY07/驿路-720.png) · [药社宽窗](../../../evidence/PLAY07/药社-1280.png)。
- 独立进程协议七组：旧档迁移、运单、制器、药社、到期、确定性以及不操作的一年均通过。[完整观察记录](../../../evidence/PLAY07/independent-gate.json)。两份由 0.6.1 引擎实际写出的含药市/驿书或切磋的档和一份 M5 档都能读，旧文件校验未改动，新增操作和命令日志重放一致。
- [真实窗口输入](../../../evidence/PLAY07/real-input.txt)：执行随包中文启动脚本，通过 Electron 输入管线的鼠标坐标、Tab 和 Enter，而非直接调用页面按钮处理器，完成入世、采草、入社、捐领、邻镇承运、存档与刷新。seed101 一次有效交付后 24→26 灵钱。另回归了断开、自救和旧代读取。[0.6.1 输入回归](../../../evidence/PLAY07/legacy-input.txt)。Linux headless Ozone，不等于人工验证真实 XFCE/GPU/触控设备。
- [前端13项](../../../evidence/PLAY07/ui-unit.txt)，包含旧入口、可点击操作、禁用原因、IPC 参数约束和读档；[真实桌面适配层/worker 通信](../../../evidence/PLAY07/live-worker.txt)。
- 货运/炼器专项 76 条；seed101/307/907 各360日，共1086条模拟检查。seed101：NPC炼50把筛，送51批砂、48批筛，实际用筛140次。逐日检查双方银钱（含托管）合计64。[多种子月末账本](../../../evidence/PLAY07/freight-3years.txt)。药社专项54条，seed101 28日捐16领4存12，分段与整段哈希一致。[药社计数](../../../evidence/PLAY07/guild-scenarios.txt)。
- seed101、初始1000人在云端 Linux 原生两次跑100个游戏年，每一年的完整记录逐字节一致，100份年报的已实现守恒检查均无异常。[首轮耗时与末年](../../../evidence/PLAY07/century-metrics.json) · [复跑与序列哈希](../../../evidence/PLAY07/century-repeat.json)。不是对所有种子、全部玩法平衡或真实机器帧率的保证。

## 可复测
- 全部源码在包内。在有 C++20、CMake、Python 的开发机根目录：`cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`，`cmake --build build`，`ctest --test-dir build --output-on-failure`。货运日表：`./build/play-freight-tests --year`；百年：`./ui/bin/sim-worker --bench 101 100`。
- 开发前端：`cd ui && npm ci && npm run build && npm test`。只试玩不需要 npm。在已装 Node 的 Linux 云桌面可在项目根目录运行 `node ui/tests/play07-coordinate-input.cjs "$PWD" hot` 作坐标输入回归。
- 验证解压文件：`python3 tools/play07_archive_check.py` 或 `sha256sum -c MANIFEST.sha256`。

## 明确未覆盖
不是完整 M7/M8：目前是一条双站商路与一个自愿地方药社；尚无泛化市镇订单簿、跨地区动态商会、完整锻造配方树、宗门外交/投票/领地战争等系统。Windows 原生界面、Linux 真 GPU/人类长时间试玩、多平台帧率和每一可能组合尚未验收。
