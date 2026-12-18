# 《问道苍生》M1 验收报告 · v0.1.0
**结论：M1 两项功能关口均已在 Linux x86‑64 自动化通过，提交负责人签收。** 交付是可从源码构建的模拟内核与命令行，不是图形试玩版。M2 没有启动。

## 三天内可看到什么
运行 `sim-cli replay fixtures/intro.replay --events`。第 0 小时，角色 1 预留 4 枚灵钱，同时角色 3 开始为期 2 小时的闭关。第 1 小时转账到账，重发命令没有再扣一次。第 2 小时角色 3 寿尽、7 枚转为遗产，同刻闭关被取消，不发收益。第 3 小时角色 2 的闭关正常完成，角色 1 的 99 枚付款请求因余额不足被拒绝。72 小时后生者余额为 8、9，遗产为 7，总灵钱仍为 24。回放有 10 个事件、4 条接受回执（含重发）和 1 条拒绝回执。可读输出在 [intro.jsonl](../../../evidence/M1/intro.jsonl)，逐字段事实在 [规范世界](../../../evidence/M1/intro.canonical)。

## 关口、验证与证据
|检查|实测结果|可复查证据|
|---|---|---|
|R01/T01 无玩家推进与读取隔离|种子 101，72 小时。静默、100 次查询 + 2 次暂停、以及仅一条非法付款三组，规范字节相同（含账本与全部 RNG）；静默世界亦寿终 1 人。另以 50 个边界累计 50 读+50 暂停交叉验证。|fixtures/{silent,observer,rejected}.replay；tests/kernel_tests.cpp；[黑盒日志](../../../evidence/M1/blackbox.txt)|
|R02/T02 拒绝原子性、死亡优先|金额不足只发诊断，未生成行动/事件，余额、账本、RNG 未变。寿终与完成同 tick，只死亡一次、取消一次；提前一小时完成的对照不丢失。重发失败原回执，异载荷同号冲突，新号随机动作仍与空对照一致。|tests/cli_tests.py、tests/kernel_tests.cpp；[审查报告](REVIEW.md)|
|K1/K2 领域约束|PCG32 已知 42/54 六字向量 + 恢复流、SHA‑256 标准向量；十种子 × 72 小时置换到达顺序；账审、生死、同号和队列边界等。|19 个 Catch2 用例、1918 项断言：[Debug明细](../../../evidence/M1/catch-debug.txt)|
|K3 固定回放|独立黑盒 8/8 项，30 次 CLI 进程启动。另对 4 个冻结夹具在不同目录/时区/换行下重建并比对；覆盖 17 个非法文件/参数、零小时和 uint64 最大种子。独立 hashlib 复核世界 SHA。|[金样](../../../fixtures/expected-v1.json)、[冻结测试](../../../evidence/M1/golden.txt)|
|K4 构建与发布基线|Linux Debug、Release、ASan+UBSan 各 21/21 CTest，0 失败、0 跳过（19 个内核用例 + 2 个 CLI 测试套件，不能将内层断言再相加）。Windows x64 MinGW 交叉构建产出 PE32+，只编译和链接。|[Debug](../../../evidence/M1/ctest-dev.txt)、[Release](../../../evidence/M1/ctest-release.txt)、[sanitizers](../../../evidence/M1/ctest-asan.txt)、[Windows交叉链接](../../../evidence/M1/win64-link.txt)|
|源包自检|包内清单和逐文件 SHA，可从空目录解包、重建、安装，然后对 4 个回放各启动两次 CLI；最终 ZIP 的外部校验和与干净复验结果见随包交付说明。|tools/check_release.py、[复现说明](../../../evidence/M1/reproduce.md)|

**世界 SHA-256（不是 ZIP 的 SHA）**：静默/观察/拒绝 `c011d985917e1256aa7434b71c71fd7a53a9c3d5a116cd717fb06e6cc9b9d37d`；含有效行动的 intro 为 `565bd4efb2108a9c51d6fdb3d614c57d72f7469408014c78a401f653a81cda18`。同样的权威世界可以有不同的只读统计或拒绝诊断，这是有意的。冻结基线不得以“更新哈希即可通过”替代规则审查。

运行在 Debian 13 x86‑64，GCC 14.2.0、CMake 3.31.10、Catch2 3.7.1。最终 CTest 总时长 Debug 0.66 秒、Release 0.52 秒、ASan+UBSan 1.76 秒（测试耗时，不是模拟吞吐承诺）。上述三轮均退码 0，四个夹具文件与预期文件 SHA 检查均通过。补充防错：默认 LSan 首次失败因沙盒 ptrace 限制；不把关闭泄漏扫描后的结果称为“无泄漏”。

## 未测/未做（不降门槛）
Windows 原生执行、MSVC、真实目标机性能、人工试玩、世界百年/千人跑分、存读档与迁移、IPC/UI、完整 NPC AI、地图、正式修炼/经济仍是 NOT RUN 或未到阶段。内核不联网，能从历史输入重建世界，但不能把规范文本当作存档加载。规模性能未测；不以 72 小时三人演示外推百年门槛。源包不包含构建缓存或依赖二进制，没有改动远端。

## 负责人如何签收
1. 按[快速上手](../../M1_QUICKSTART.md)运行 `intro.replay --events` 并复查上述生死/转账。
2. 比较 `silent`、`observer`、`rejected` 三个摘要，再改动 intro 的实际付款金额；新轨迹应可重复、与旧轨迹不同。
3. 合格则确认 M1；如要更改同小时优先级、请求幂等或时间定义，请先指明希望的行为并版本化轨迹。未收到下一阶段授权前不做 M2。
