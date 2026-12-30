### P-01 · Why is an installed Config package invisible?

**Historical failure.** `find_package(wuwe)` exposed the Runtime target, but `find_package(wuwe-runtime CONFIG REQUIRED)` failed. Explicitly setting `wuwe-runtime_DIR=<prefix>/lib/cmake/wuwe` allowed compilation and linking. The filename was correct; a prefix search for `wuwe-runtime` did not match the directory `wuwe`.

**Fix** (`c83ee88`, `runtime/CMakeLists.txt`). Preserve the original config and exports used by the main package. Install a forwarding config and version file under `${CMAKE_INSTALL_LIBDIR}/cmake/wuwe-runtime/`. Resolve the relative path when the consumer loads the file:

```cmake
include("${CMAKE_CURRENT_LIST_DIR}/../wuwe/wuwe-runtime-config.cmake")
```

**Verify.** Move a complete installation and configure `runtime/tests/consumer` in two fresh build trees. The default finds only the standalone package; `-DWUWE_CONSUMER_USE_MAIN_PACKAGE=ON` finds Qt then the main package. Both link only `wuwe::wuwe_runtime_core`. Do not preseed either `_DIR`. Check `wuwe_DIR` and, in standalone mode, `wuwe-runtime_DIR` and the imported libraries against the new prefix. Build and run CTest in both trees.

**Distinguish.** If only versioned discovery fails, inspect version metadata and compatibility. A diagnostic from inside the config about missing Qt or SQLite points to a dependency. An explicit `_DIR` is a diagnostic control, not a passing prefix test.
