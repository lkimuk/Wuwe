### C-01 · 一次 Stop 为什么没生效？

**历史时序**：桌面轮询读到 revision 2 → 工具提交结果，revision 变为 4 → 用户点一次 Stop → Host 按预期拒绝旧版本写入 → 桌面只刷新状态，不再发送取消。最终任务正常完成。冲突检查是正确的，丢失的是用户意图。

**修正**（`1158f1c`，`runtime/src/runtime_backend.cpp` 的 `host_backend::cancel`）：只有收到明确的 `conflict`，才重新读取同一个 run。若已终止，保留结果并读完事件；若版本确实前进，用新版本重试，含首次最多写三次。读取失败、版本未前进或 `unavailable` 时停止，向用户显示取消未确认。不要绕过版本检查，也不要在写入结果未知时盲目重发。

**验证**：在 `runtime/tests/runtime_backend_tests.cpp` 的 `cancellation_retries_only_revision_conflicts` 中，让前两次写入发生冲突，断言第三次成功且回调恰好一次。再让完成先赢，断言不覆盖终态。若复现真实桌面路径，用信号量把工具写入固定在两次轮询之间，并在下一轮模型返回前只点一次 Stop。
