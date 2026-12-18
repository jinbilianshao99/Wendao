# 源码谱系和构建方法
- M0：负责人确认的《问道苍生-M0-详细设计基线-v1.0.zip》，SHA-256 `b9b660bb8aa84ae39d32cf5c1cd614844aab6b260afcc183d39b2c956bb415c1`。
- M1：《问道苍生-M1-模拟内核-v0.1.0.zip》，SHA-256 `4655b985c505f4dafb9e4dffaf322d385ac5f1389f0971890500794ecf82191b`。M5 从该实际归档解包，仅在新树迭代，M0/M1 原件未被改写。
- M1 发布证据保留于 evidence/M1，M0 原始工具包保留于 evidence/。旧基准结果不代表新功能通过。当前代码以源码 ZIP 中 MANIFEST.sha256 为准，不包含 node_modules、交叉工具链或构建缓存。
- Linux x64：CMake/Ninja、C++20 GCC、Release。Windows x64：LLVM-MinGW 交叉 Release、静态 C++ 运行库，编译/链接及 PE 导入检查，不等于 Windows 11 原生执行验证。Windows 原机可用 MSVC 重建，步骤见根 README。
- 公开依赖依各自许可提供；桌面浏览器内核运行时未预装在源包内。无网络发布、无远端推送。
