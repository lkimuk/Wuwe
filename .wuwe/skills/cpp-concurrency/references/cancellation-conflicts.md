### C-01 · Why did one Stop click have no effect?

**Historical failure.** The desktop polled revision 2. A tool committed its result at revision 4. Stop sent revision 2, the Host correctly rejected the stale write, and the desktop refreshed without retrying. The task completed normally. The lost state was the user's intent, not the revision check.

**Fix** (`1158f1c`, `host_backend::cancel` in `runtime/src/runtime_backend.cpp`). Only an explicit `conflict` warrants rereading the same run. If it finished, preserve the result and drain events. Retry only on an advancing revision, with at most three writes including the first. Surface unconfirmed cancellation on read failure, a stalled revision or `unavailable`. Never bypass revision checks or replay a write with an ambiguous outcome.

**Verify.** In `cancellation_retries_only_revision_conflicts` in `runtime/tests/runtime_backend_tests.cpp`, force two conflicts, then assert success on attempt three and exactly one callback. Let completion win and assert no terminal overwrite. For a desktop reproduction, gate the tool write between polls with a semaphore and click Stop once before the next model response returns.
