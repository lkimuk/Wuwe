### C-02 · 记录已取消，谁通知了执行器？

**历史时序**：Host A 持有执行器的 `stop_source`，Host B 连接同一 SQLite 文件。B 按正确 revision 把记录改成 `cancelled`，却无法通知 A。A 再取消时看到终态就返回，执行器仍可能产生副作用。版本匹配只能证明记录未变，不能证明调用者拥有执行权。

**修正**（`c58c0f7`，`runtime/src/runtime_agent_host_service.cpp` 的 `cancel_run`）：对 `created` 或 `running` 的任务，写入前确认本地 Worker 的租约仍有效，否则返回 `unavailable`。所有者写入成功后复制停止源，释放 Host 锁再调用 `request_stop()`，避免同步回调重入死锁。没有执行中工作的挂起任务可以按版本取消；已有可靠跨进程转发的系统也不必照搬本地拒绝策略。

**验证**：参照 `runtime/tests/runtime_agent_host_service_tests.cpp` 的 `domain_execution_has_one_owner`。让执行器通过 `stop_callback` 唤醒信号量。B 查询应仍见 `running`，取消应被拒绝；A 用原版本取消应成功。必须在 A 析构前限时观察到停止信号，否则析构时的自动停止会掩盖故障。收到信号不代表线程已经退出。
