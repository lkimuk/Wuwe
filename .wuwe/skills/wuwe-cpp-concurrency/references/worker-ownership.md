### C-02 · The record says cancelled. Who notified the executor?

**Historical failure.** Host A held the executor's `stop_source`. Host B opened the same SQLite file and wrote `cancelled` with the correct revision but could not notify A. A's subsequent cancellation returned early on the terminal state. Side effects could continue. A matching revision proves freshness, not ownership.

**Fix** (`c58c0f7`, `cancel_run` in `runtime/src/runtime_agent_host_service.cpp`). For `created` or `running`, require a live local worker lease before writing; otherwise return `unavailable`. After a successful write, copy the stop source and unlock the Host before `request_stop()` because callbacks can re-enter synchronously. Suspended work without an executor can be cancelled by revision. Systems with reliable remote cancellation need not reject peers locally.

**Verify.** See `domain_execution_has_one_owner` in `runtime/tests/runtime_agent_host_service_tests.cpp`. Have a `stop_callback` release a semaphore. B must still read `running` and fail to cancel. A must succeed with the original revision. Observe the signal within a deadline before A's destructor can mask a missing stop. A stop signal does not prove thread exit.
