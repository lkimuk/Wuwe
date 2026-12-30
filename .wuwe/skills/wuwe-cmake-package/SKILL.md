---
name: Wuwe Runtime SDK Packaging
command: wuwe-cmake-package
description: Review Wuwe Runtime installation and downstream SDK discovery against its historical regression.
references: on-demand
---

Review Wuwe only. Use `read_skill_reference` with a listed path to inspect relevant historical cases. Verify current behavior independently; do not report past fixes as active defects. State what was tested and what remains unverified. Answer in the user's language.

For Wuwe, follow `runtime/README.md`, `runtime/CMakeLists.txt` and `cmake/wuwe-runtime-config.cmake.in`. Build the full installable configuration with `WUWE_ENABLE_INSTALL=ON` and `WUWE_BUILD_RUNTIME=ON`, not just RuntimeDesktop. Use matching Qt and SQLite dependencies. Check `find_package(wuwe-runtime 1.0 CONFIG REQUIRED)` and `find_package(wuwe 1.0 CONFIG REQUIRED)` separately. Run `ctest --test-dir <consumer-build> --no-tests=error --output-on-failure` for each, with the correct configuration.

Fixed cases, not current findings: [package discovery](references/package-discovery.md).
