# 独立复验手册（源码包）
以下程序只连接指定的 worker，自己生成临时 SQLite 测试档，不需要联网或安装 Python 第三方依赖。Python 3.8+。Linux 示例（替换程序所在路径）：
~~~sh
python3 tools/m5_ipc_acceptance.py ./build/sim-worker --report ipc.json
python3 tools/m5_century_matrix.py ./build/sim-worker ./matrix --runs 3 --warmup
python3 tools/m5_request_timing.py ./build/sim-worker ./request-times.json --century
python3 tools/m5_archive_audit.py game-source.zip --full --with-worker --cmake-prefix /path/to/catch2 --sha256 外部公布的摘要
~~~
若包内采用其他目录，请按实际位置调用。四个 Python 脚本需在同一目录。每次百年验证用新输出目录；--years 1 --seeds 101 --runs 1 只是冒烟，不是百年验证。--keep 新目录 保留重建树。--full 要求 Ninja、CMake 和 C/C++20 工具链；可使用预装 Catch2 3.7+ 或包内固定版本源码；不加它时不运行 CTest。--with-worker 额外测安装的 worker。退出码非 0 表示协议断言不成立或环境/构建失败；不要删断言或改阈值使其变绿。

## 怎么看结果
- 黑盒：通过真实 stdin/stdout 大端 4 字节帧驱动新进程；逐项显示 PASS/FAIL 与摘要。720 小时后保存、终止并新建进程，读后再推进至 1440 小时，与未中断同输入摘要对照。另测提交前写入失败、缺内容、未来版本、合成 v1 迁移、上一代选择、握手、幂等、只读权限、恢复、首局动作。旧样本为人工合成，不是历史用户存档。失败注入不等于在真实断电或 Windows 文件系统上验证。
- 百年：无玩家命令，32区/初始人口1000（含主角）/8个宗门标识/24种物资标识，不意味着后续经济和宗门玩法已完成。标准 10 种子每次新开 worker；比较同种子每年权威摘要及暴露的计数，核对人头账、境界计数及行为槽汇总。可见指标不等于所有内部不变量获证。Linux 每 15ms 采 /proc 峰值 RSS 高水位；不是参考机；输出年度时间、RSS、出生、死亡与活动。三遍耗时取各自中位数；最大占用按实测记录。没做 LOD 开关比较，就没有等价结论。
- 请求耗时：4 次预热后各 40 次；从发送 IPC 请求到收到结果的时间。Python IPC 路径不测 Electron 绘制。--century 在新世界运行 100 年后保存、终止并重载，比对摘要；某一机器/存档的耗时并非全平台承诺。
- 归档：用外部 SHA-256 检查指定 ZIP 后再验证路径与 CRC；全新解压和 Release/Ninja 构建、安装、CTest、4 个固定 M1 CLI 各跑两次，最后对安装的 M5 worker 做 IPC 验收。历史构建和缓存不当作归档测试。归档后的独立复验以该 ZIP SHA-256 标识。
- 真人：见 M5_FIRST_PLAYTEST.zh.md。未测请保留空表；沙盒自动操作不能替代五名真人。
