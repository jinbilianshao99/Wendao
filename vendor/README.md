# 锁定的 C/C++ 构建依赖
SQLite 3.49.2 官方 amalgamation（公有领域）：https://www.sqlite.org/2025/sqlite-amalgamation-3490200.zip 。CMake 校验归档 SHA-256 后仅在 build 目录展开；SQLITE_THREADSAFE=0 适用于本引擎的单线程协议循环。
nlohmann/json 3.12.0 头文件来自该版本 nlohmann_json 发行包，MIT 许可见 nlohmann/LICENSE.MIT。
Catch2 3.7.1 官方源码归档（仅当需要测试且没有适用系统安装时展开），BSL-1.0 许可随归档。上游 https://github.com/catchorg/Catch2/releases/tag/v3.7.1 。桌面依赖另见 ui/package-lock.json。
