# M1｜五分钟观察三天：命令行快速上手

这不是图形游戏。M1 是能用脚本重跑的 C++20 单机模拟内核。最短演示中有三名角色：一人付款，一人闭关，另一人在闭关应完成的同一小时寿终。先看它是否按规则运行，再试着改变一条命令、比较结果。没有地图、UI、AI 云服务或存档数据库。不要在原始包上覆盖保存实验记录。

## A. 先能运行，不安装测试依赖

在**解压后含 CMakeLists.txt、cli/ 和 fixtures/ 的目录**打开终端。准备支持 C++20 的编译器、CMake **3.20+**、Ninja。Linux 可用 GCC；Windows 推荐在已配置编译器的“x64 Native Tools Command Prompt for VS 2022”中运行。在依赖未安装的 Linux 上，Debian/Ubuntu 可安装 `build-essential cmake ninja-build`，Manjaro 可安装 `base-devel cmake ninja`；先检查发行版提供的 CMake 版本。无须登录，也无须下载在线游戏数据。

```sh
cmake --version
ninja --version
cmake -S . -B build/minimal -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/minimal --parallel 2
```

Linux：
```sh
./build/minimal/sim-cli --version
./build/minimal/sim-cli replay fixtures/intro.replay --events
```

Windows（x64 开发者终端，原生运行待验证）：
```bat
build\minimal\sim-cli.exe --version
build\minimal\sim-cli.exe replay fixtures\intro.replay --events
```

版本应为 `0.1.0`（摘要中的 `rules` 指规则版本，二者不同）。输出为 JSON Lines：每行一个对象。首次运行重点看这三处：

- 查 `Paid`，比较其 `parent` 与先前 `PayStarted` 的事件 ID：是同一笔交易。重复投递可重现相同成功回执，并不意味着重复扣钱。
- 查 `Died`、`CancelledByDeath`：第三名角色寿终，待完成操作随之取消；它不应又产生 `RetreatCompleted`。不要把其他角色的完成事件误认作它的。
- 最后一行 `summary` 的 `nextTick:"72"` 表示已完成 0–71 共 72 个小时边界。示例中 `events=10`、`acceptedReceipts=4`（含重复）、`rejectedReceipts=1`。正常拒单不等于程序出错。

只想看到摘要？去掉 `--events`。看规范快照字节？改为 `--canonical`；不要同时使用两者。安装到自己的目录而不动系统：`cmake --install build/minimal --prefix ./stage`，此后用 `stage/bin/sim-cli`（Windows 加 `.exe`）。夹具不会随 CLI 安装，仍从解压目录提供。

## B. 再做两次对照实验

在 Linux 或 macOS 风格 shell 的项目根目录运行（Windows 换为上面的 exe 路径）：
```sh
./build/minimal/sim-cli run --seed 101 --hours 72
./build/minimal/sim-cli replay fixtures/silent.replay
./build/minimal/sim-cli replay fixtures/observer.replay
./build/minimal/sim-cli replay fixtures/rejected.replay
./build/minimal/sim-cli replay fixtures/intro.replay
```

1. 对前三个回放 `silent/observer/rejected`，只比较末行的 **sha256**：静默、100 次观察加两次暂停、余额不足的一次被拒付款，状态都应相同；三个完整 JSON 的查询数/回执数**应当不同**。静默与无命令的 `run` 也应一致。
2. `intro` 中含真实交易，摘要应与静默版本不同。把它复制为你自己的文件，将两行同一笔命令的 `1 pay 2 4` 都改为 `1 pay 2 3`（两次投递保持同一载荷）；同一副本重复跑两次应该相同，不同输入不保证相同。检查 `--events` 中对应的转账金额。

规则 m1.1 本次 Linux Release 对照值（不是 ZIP 文件的校验和）：

| 输入 | 世界摘要 SHA‑256 |
|---|---|
| seed 101 / 72h / silent、observer、rejected | `c011d985917e1256aa7434b71c71fd7a53a9c3d5a116cd717fb06e6cc9b9d37d` |
| 原样 intro.replay | `565bd4efb2108a9c51d6fdb3d614c57d72f7469408014c78a401f653a81cda18` |

## C. 写一条自己的记录

纯文本，不加 UTF‑8 BOM（建议 LF）；`#` 后是注释。下面为一个完整文件，自行保存为 `my.replay`：

```text
ASCENSION-REPLAY 1
seed 101
at 0 0 1 1 1 pay 2 3
end 4
```

`at` 后依次为 **投递小时、命令期待的小时、客户端编号、客户端序号、行动者编号、动作及参数**。这里是：客户端 1 在 0 时发第 1 条命令，让角色 1 向角色 2 支付 3。用 `./build/minimal/sim-cli replay my.replay --events`（Windows 用相应的 exe 路径）查开始预留与次时结算：应得到小时 0 的 PayStarted、小时 1 的 Paid，角色 1 和 2 的最终余额分别为 9 和 8。不要把同一序号复用于另一条独立命令。脚本中的 `end 4` 是模拟到时间边界 4，不是现实等待 4 小时。若进程报告找不到文件，先检查终端当前目录；不要把 JSON Lines 的输出当作 replay 输入。

## D. 验证工程（开发者）

完整套件使用 Catch2 **3.7+（3.x）** 和 Python **3.8+**；开发/Release 预设都开测试。只跑演示用 A 路径，不必为了演示配置 Catch2。CMake 找不到 Catch2 时，安装相应 CMake 开发包（许多发行版的老版本仅有 Catch2 v2，不兼容）；可在解压后的 Catch2 3.7.1 源码根运行：

```sh
cmake -S . -B build-install -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCATCH_BUILD_TESTING=OFF
cmake --build build-install --parallel 2
cmake --install build-install --prefix /absolute/writable/catch2-prefix
```

返回**问道苍生工程根**，将示例路径替换为自己的绝对安装前缀（Windows 可用 `C:/deps/catch2`）：

```sh
cmake --preset dev -DCMAKE_PREFIX_PATH=/absolute/writable/catch2-prefix
cmake --build --preset dev --parallel 2
ctest --preset dev --output-on-failure
```

若是 Windows 多配置或第三方预编译包，确保依赖与工程使用相同架构、运行库、编译器和 Debug/Release 配置。只想跑 Release 的开发测试则改用 `release` 预设三次。不要把 `BUILD_TESTING=OFF` 的构建当成测试通过。构建目录已被别的机器使用或换了生成器？新建另一个目录，而不是复用旧 CMakeCache。

**错误区别：**错误输入文件/参数在 stderr 给出原因并返回 2；内核内部错误为 3；业务拒绝按规则写回执，整个回放可正常返回 0。文件为空或首行不对时报记录格式错误，先确认没有 BOM。Windows x64 的交叉链接成功并非 Windows 运行证明；没有 Windows 真机或 MSVC 实测时，请在验收表中保留 NOT RUN。

## E. 核验收到的源包（不是在原树里运行测试）

从解压后的项目根目录运行 `tools/check_release.py`，指定**可信来源**的 M1 ZIP（该步骤会构建包中的 CMake 工程并运行其 CLI）。文件校验可用发行说明中公布的 ZIP SHA‑256，替换下列示例的占位符：

```sh
python3 tools/check_release.py "/path/to/M1-source.zip" --sha256 <ZIP的64位SHA256>
```

实际使用时把整个 `<…>` 替换为十六进制摘要，或不加 `--sha256` 仅打印摘要。脚本在新临时目录解包、编译、安装，4 个自带记录各用独立进程运行两遍，核对冻结摘要，然后自动清理。不带 `--full` 只做无测试依赖的发布冒烟；准备好 Catch2 后追加 `--full --cmake-prefix /absolute/writable/catch2-prefix`，才会额外构建和运行 CTest。Windows 若命令为 `py -3`，以它代替 `python3`。
