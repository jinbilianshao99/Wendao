# 工具与依赖
核心和 CLI 只用 C++20 标准库；不通过 CMake 联网取包，不依赖 SQLite、Electron、网络服务或图形运行时。摘要实现按 SHA‑256 规范；PCG32 用于确定性模拟，不用于密码学。源码包不捆绑第三方测试框架、编译器、平台运行库或游戏引擎。手工构建/分发时自行选择适合目标平台的标准库运行时。
|组件|本轮 Linux 验证版本|许可/用途|
|---|---|---|
|GCC / libstdc++|14.2.0|GPL-3.0-or-later；涉及 GCC 运行时库例外；编译和 C++ 标准运行库|
|CMake|3.31.10；工程最低3.20|BSD-3-Clause；生成/测试|
|Ninja|见 evidence/M1/environment.txt|Apache-2.0；构建执行器|
|Catch2|3.7.1，Debian 3.7.1-0.5|BSL-1.0；仅 sim-tests（不进入 sim-cli）。测试需 v3.7+ 的 v3 CMake 包，不兼容 Catch2 v2|
|Python|见 evidence/M1/environment.txt；脚本最低3.8|PSF-2.0；测试/校验脚本只用标准库|
没有给本项目另行指定发布许可证；这里的名称仅记录开发工具、不是给项目或 M0 资料重新授权。验证重现建议优先使用表中版本；最低版本是接口要求，不宣称已覆盖所有工具链版本。
