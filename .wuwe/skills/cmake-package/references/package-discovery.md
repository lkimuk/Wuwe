### P-01 · 配置文件已经安装，为什么找不到包？

**历史现象**：`find_package(wuwe)` 能导入 Runtime 目标，`find_package(wuwe-runtime CONFIG REQUIRED)` 却失败。临时显式指定 `wuwe-runtime_DIR=<前缀>/lib/cmake/wuwe` 后能编译链接。文件名正确，但标准前缀搜索不会把 `wuwe` 当作以 `wuwe-runtime` 开头的目录。

**修正**（`c83ee88`，`runtime/CMakeLists.txt`）：保留主包依赖的旧配置与导出位置，在 `${CMAKE_INSTALL_LIBDIR}/cmake/wuwe-runtime/` 安装同名配置入口及版本文件。转发文件在下游加载时解析相对路径：

```cmake
include("${CMAKE_CURRENT_LIST_DIR}/../wuwe/wuwe-runtime-config.cmake")
```

**验证**：移动完整安装树后，在两个新构建目录分别配置 `runtime/tests/consumer`。默认模式只查独立包；`-DWUWE_CONSUMER_USE_MAIN_PACKAGE=ON` 先查 Qt 再查主包。两者都只链接 `wuwe::wuwe_runtime_core`。不要预设包的 `_DIR`；检查缓存中的 `wuwe_DIR` 和独立模式的 `wuwe-runtime_DIR`，确认导入库来自新前缀，再编译并运行 CTest。

**排除误判**：若无版本查找成功而带版本失败，先查版本文件和兼容策略。若日志已进入配置并报告缺少 Qt 或 SQLite，先查依赖。手填 `_DIR` 成功只用于定位，不算前缀发现通过。
