### C-03 · Worker 已返回，为什么还不能接管？

**历史时序**：A 写入挂起状态后退出，B 尝试恢复却一直拿不到租约。只有查询 A 触发 `reap()` 后，B 才能成功。检查 `pending_` 以及 `std::async` 可能保留的闭包：任一处仍有强引用，租约都可能活得比任务久。

**修正**（`ba6ee9d`，`runtime/src/runtime_agent_host_service.cpp` 的 `run_with_lease`）：`pending_` 只留 `weak_ptr`。仅把租约移入捕获列表还不够；在异步函数开始时再移到栈上，让正常返回、挂起和异常退出都能释放它：

```cpp
[lease = std::move(lease), work = std::move(work)]() mutable {
  const auto ownership = std::move(lease);
  work();  // 包含最后一次持久化写入
}
```

**验证**：参照 `runtime/tests/runtime_agent_host_service_tests.cpp` 的 `peer_resumes_without_owner_polling`。分别使用共享内存 Store 和同一 SQLite 文件的两个连接。只从 Store 观察挂起，不查询或销毁 A。B 应能在限时内恢复，之后 A 不能取消 B 的工作。挂起状态可先于线程退出被看到，首次短暂拒绝不能单独证明泄漏。
