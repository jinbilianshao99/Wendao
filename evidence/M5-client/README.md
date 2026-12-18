# M5 桌面客户端验证

**测试环境：** 独立云端 Linux x86-64，Node 24.24.0、npm 11.21.3、Electron 45.8.1，最终直接恢复 SQLite 快照的 C++ 模拟引擎 SHA-256 见 checksums.txt。此处证据针对该引擎版本、当前客户端包与种子 101，不替代参考硬件或其他系统验收。终版包含 SQLite 直接恢复和小修后的边界支持。地图绘制复用画布后，在 720×600 与 1920×1080 两种真实渲染视口重新执行了桌面键盘测试。无须外部服务。Electron 正常开启 Chromium 沙箱，未使用关闭沙箱选项。

| 试验 | 实际结果 | 边界 |
|---|---|---|
| npm run build | 退出 0；TS strict + esbuild | 包含可直接加载的 dist |
| npm test | 6/6 通过 | 分帧、白名单、异常输入，及真实编译 bundle 的两项合成 DOM 用例 |
| npm run smoke -- ./bin/sim-worker | 通过；17 项已提交操作，另测拒绝与写保护 | 真实 C++/stdio/SQLite；不是测试替身 |
| 实际 Electron 窗口 | 通过；Renderer→隔离 preload→主进程→worker→SQLite→UI | Linux Ozone 无头，实际地图引擎为 **Pixi Canvas 2D**，未验证硬件 WebGL |
| 键盘专项 | 通过：Tab/方向键选相邻未知区域，Enter 出发、手记、保存与确认，开启低动态 | 程序化输入事件，无真人参与；不据此宣称 T20 |
| 断连、重启 | 通过：杀掉 worker→刷新→禁止写→显式读档；整个客户端链接重建→读档→新行动，不回放旧事务 | 核对姓名、时刻、地点、药材、修为、疲劳 |
| 两代存档 | 通过：保存 #1@9，另存 #2@44，明确选择上一代后回到 #1@9 | 读写真实 SQLite generation 文件 |

## 复跑与输出

先按 ui/README.md 构建，安装 UI 依赖，把正确平台的 worker 指定到 ui/bin/，执行 npm run build、npm test、npm run smoke -- ./bin/sim-worker。在有图形的桌面执行 npm run smoke:desktop；本次云端实际使用：

```sh
ASC_UI_SCREENSHOT=./desktop-linux.png ./node_modules/.bin/electron --ozone-platform=headless --disable-gpu tests/electron-smoke.cjs
```

三种测试源在 ui/tests/，实际紧凑输出为 ui-tests.txt、worker-client-smoke.json、electron-smoke.txt。截图由真正的 Electron webContents 在上述操作结束后抓取，测试将视口设置为 1340×940 并开启整页截屏；不是概念图。自动化首次按 Tab 选区、真实按键激活经调试后已通过。无 GPU 时尝试 Pixi Canvas 2D，然后才退为静态 SVG；键盘列表独立存在。

**未跑**：原生 Windows 桌面、目标硬件 GPU、屏幕阅读器人工检查、5 位新人 15 分钟盲测。软件渲染不等价于 GPU 参考机性能。云端的虚拟 Xorg 无法建立受限本地套接字；实际通过路径是原生 Electron Ozone 无头，不使用普通网页或替代渲染器冒充。

## 云端 1080p 实测（补充诊断，不代替参考机认证）

最终直接恢复 SQLite 快照版核心（SHA-256 见 checksums.txt）、种子101、Electron 45.8.1、实际 Pixi Canvas 2D。Chromium DevTools 把实际渲染器视口设为 1920×1080/1×。无头软件渲染，不代替参考 GPU 实测。复跑：在 ui/ 中执行 `./node_modules/.bin/electron --ozone-platform=headless --disable-gpu ../evidence/M5-client/measure-ui.cjs`。终版样本见 ui-performance.json。地图同一次挂载仅创建一个 Pixi Application；可见拓扑变化才重建边和节点，单纯选择时仅重绘相关标记。每次 `app.render()` 完成后 Canvas 更新绘制版本及选中 ID。测试强制同一个画布，观察到新选中项和变更版本后才计入样本。

| 指标 | 样本 | 终版 p95 |
|---|---|---:|
| “观望 1 日”点击 → 回执文字被写入页面 | 预热5次、采集30次 | 38.6 ms |
| 地图选择变化 → 下一帧确认该选区已在原 Pixi Canvas 重绘 | 预热5次、采集40次 | 23.6 ms |
| 地图操作期间 rAF 间隔 | 44 次 | 33.3 ms |
| 不操作时 rAF 间隔 | 90 次 | 16.8 ms |

地图选择仅观察，不推进世界；测试末尾仍为 35×24=840。回执时间不含物理显示器扫描输出；rAF 和地图选择到重绘均不是 GPU 每帧命令耗时。旧写法每次选择重建画布，原始候选报告地图切换 p95 **39.3 ms**（超过 33 ms 参考线），数据保留于 ui-performance-before-map-reuse.json；更早的引擎样本独立保留于 ui-performance-pre-direct-restore.json。旧口径检查新画布，新口径检查原画布已重绘目标选择，两者都是用户操作到画面更新的近似观测，但不是严格逐帧计算相同的 GPU 或对照实验。未跑两平台目标机、十种子三轮门槛或真人盲测。
