---
name: CMake 发包检查
command: cmake-package
description: 检查 CMake 安装、导出和依赖传递，验证独立下游工程能否从迁移后的安装目录找到、链接并使用 SDK。
---

从下游使用者的角度判断包是否可用。默认审查当前工程的 SDK，不修改源码、不发布制品。只要求静态审查时不执行构建。用户指定其他包或组件时，以其文档和消费示例为准。

## 先确定消费契约

找出文档承诺的包名、版本、组件、命名空间目标、公开头文件、调用示例和外部依赖。区分构建树可用、安装后可用、迁移安装目录后仍可用。桌面应用能启动不等于 SDK 能被消费。

Wuwe 的入口是 `runtime/README.md` 的 Consumer 说明和 `runtime/tests/consumer/CMakeLists.txt`。分别核对独立入口 `find_package(wuwe-runtime 1.0 CONFIG REQUIRED)` 和主包入口 `find_package(wuwe 1.0 CONFIG REQUIRED)`，两者都应提供 `wuwe::wuwe_runtime_core`。沿根目录和 `runtime/CMakeLists.txt` 的安装规则追到 `cmake/wuwe-runtime-config.cmake.in`，再核对实际生成的配置与导出文件。不要把仅安装 `RuntimeDesktop` 组件当作完整 SDK 安装。

## 从消费目标反查安装内容

- 对照 `install(TARGETS ... EXPORT ...)`、`install(EXPORT ...)`、配置与版本文件。核对导入名称、各构建配置的库文件、公开头文件和生成头文件是否真的安装到了声明的位置。
- 根据公开头文件和最终链接需要核查 `PUBLIC`、`PRIVATE`、`INTERFACE`。检查语言标准、编译定义、ABI 和传递依赖，尤其是静态库仍需传给最终链接器的依赖。区分文档要求下游显式查找的依赖和包配置应自行查找的依赖。
- 检查 `BUILD_INTERFACE` 与 `INSTALL_INTERFACE` 是否分离。定位导出属性中指回源码、构建树或原安装前缀的路径，说明哪一步会因此失败。不要仅凭生成文件出现绝对路径就判错；区分可重新解析的外部依赖和写死的本机路径。

## 有执行条件时验证独立消费

1. 按项目现有预设、工具链和权限选择匹配的配置。使用独立构建目录和新的临时安装前缀，不覆盖用户已有安装。Wuwe 需确认 `WUWE_ENABLE_INSTALL=ON` 和 `WUWE_BUILD_RUNTIME=ON`，构建完整安装所需的目标及依赖，再用 `cmake --install` 安装。多配置生成器显式指定一致的配置。
2. 将本次临时安装树移至另一个空位置，使原前缀不再可用。用全新的下游构建目录单独配置 `runtime/tests/consumer`，指向新前缀，保留所需 Qt、SQLite 和编译器配置。不要用 `add_subdirectory`、手填源码包含路径或旧缓存替代安装包。
3. 参照[包发现案例](references/package-discovery.md)，为每个入口单独配置，确认缓存中的包目录与导入目标都来自新前缀。若命中其他安装，不能把成功归于本次包。构建并链接下游，再用 `ctest --test-dir <下游构建目录> --no-tests=error --output-on-failure` 确认实际执行了预期用例。交叉编译或缺少运行依赖时分开报告构建与运行结果。

## 给出可复核的结论

先回答在哪个配置下验证到了哪一步：安装、迁移后查找、编译、链接、运行。报告首个失败步骤、关键诊断、对应 `文件:行号`、对下游的影响、最小修正和复测方法。区分包本身的问题与本机环境缺失。若只能静态检查，给出尚未执行的验证步骤，不把推断写成测试通过。
