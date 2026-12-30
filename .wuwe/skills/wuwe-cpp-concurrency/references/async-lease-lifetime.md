### C-03 · Why is a lease still held after the worker returns?

**Historical failure.** Host A suspended a run and its worker exited. Host B could not resume until polling A called `reap()`. Check both `pending_` and the callable that `std::async` may retain in its shared state. A strong owner in either place can keep the lease alive beyond the last write.

**Fix** (`ba6ee9d`, `run_with_lease` in `runtime/src/runtime_agent_host_service.cpp`). Keep only a `weak_ptr` in `pending_`. Moving the lease into the capture alone is insufficient. Move it again onto the worker stack so normal return, suspension and exceptions release it:

```cpp
[lease = std::move(lease), work = std::move(work)]() mutable {
  const auto ownership = std::move(lease);
  work();  // Includes the last durable write.
}
```

**Verify.** See `peer_resumes_without_owner_polling` in `runtime/tests/runtime_agent_host_service_tests.cpp`. Use a shared in-memory store and then two connections to one SQLite file. Observe suspension through the store only. Without polling or destroying A, B must resume within a deadline; A must no longer be able to cancel B's work. Suspension can become visible just before exit, so one transient refusal is not proof of a leak.
