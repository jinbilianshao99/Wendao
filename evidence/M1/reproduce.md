# 复跑日志
工作目录为包含 CMakeLists.txt 的项目根；下面的 PREFIX 是已安装 Catch2 3.7.1 的根目录，可按快速上手安装。原始包以 SHA 唯一标识，无 Git 提交号。日志中把构建机的私有绝对路径改为可移植占位符，其余测试名称、输出与时长保留。命令可在干净目录直接重建。
```sh
cmake --preset dev -DCMAKE_PREFIX_PATH="$PREFIX"
cmake --build --preset dev --parallel 3
ctest --preset dev --no-tests=error
./build/dev/sim-tests --rng-seed 101 --durations yes
cmake --preset release -DCMAKE_PREFIX_PATH="$PREFIX"
cmake --build --preset release --parallel 3
ctest --preset release --no-tests=error
python3 tests/cli_tests.py ./build/release/sim-cli fixtures
python3 tests/golden_tests.py ./build/release/sim-cli fixtures
./build/release/sim-cli replay fixtures/intro.replay --events
(cd fixtures && sha256sum -c ../evidence/M1/fixture-SHA256.txt)
```
附加 ASan/UBSan 命令（仅 Linux GCC；该沙盒内 LeakSanitizer 与 ptrace 不兼容，故仅验证地址/未定义行为）：
```sh
export ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1
cmake -S . -B build/sanitize -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_PREFIX_PATH="$PREFIX" \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined -no-pie"
cmake --build build/sanitize --parallel 3
ctest --test-dir build/sanitize --output-on-failure --no-tests=error
```
Windows x64 仅交叉编译（Linux 主机需 MinGW-w64 GCC 14 及相应运行库和工具链）。
```sh
cmake -S . -B build/win64 -G Ninja -DCMAKE_SYSTEM_NAME=Windows \
 -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++-posix -DBUILD_TESTING=OFF
cmake --build build/win64
file build/win64/sim-cli.exe
```
诊断：valid() 为领域对账检测而非密码学安全性背书。退码 0/2/3 见领域契约。环境输出在 environment.txt；运行时间仅为本次测试耗时，绝非 M5/11 性能门槛。
