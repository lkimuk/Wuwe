### Python Performance Engineering

Python performance policy for profiling, benchmarking, memory use, algorithmic optimization, startup time, and native/vectorized escapes.

Module `python.performance.performance_engineering` · 1.0.0 · adapted from `skills/domain/python/performance/performance_engineering.skill.yaml` (Apache-2.0).

Prerequisites included here: `python.core.pythonic_baseline`.

#### Do not add complex optimization without evidence

`python.performance.no_unmeasured_complex_optimization` · **hard**

- **when**: `language == "python" and python_performance_requested == true`
- **must_not**: Do not introduce complex caching, concurrency, native extensions, vectorized rewrites, or low-level memory tricks without a measured or clearly stated bottleneck and correctness plan.
- **target**: `performance`
- **action**: `forbid`
- **rationale**: Unmeasured optimization often adds risk without improving the real bottleneck.

#### Measure before and after

`python.performance.measure_before_after` · **soft**

- **when**: `language == "python" and python_performance_requested == true`
- **should**: Define the metric, measure a baseline, identify the bottleneck, apply the smallest meaningful change, measure again, and report tradeoffs.
- **target**: `performance_method`
- **action**: `recommend`
- **rationale**: Performance work needs evidence.

#### Fix algorithms before micro-optimizing

`python.performance.fix_algorithms_before_micro_optimizing` · **soft**

- **when**: `language == "python" and python_performance_requested == true`
- **should**: Check data structure choice, N+1 I/O, unnecessary materialization, repeated parsing, sorting/search strategy, caching opportunities, and streaming before micro-optimizing expressions.
- **target**: `performance`
- **action**: `recommend`
- **rationale**: Algorithmic and I/O fixes usually dominate Python micro-optimizations.

#### Use built-ins and standard modules

`python.performance.use_builtins_and_stdlib` · **soft**

- **when**: `language == "python" and python_performance_requested == true`
- **should**: Prefer efficient built-ins and standard-library tools such as any, all, sorted with key functions, deque, Counter, heapq, bisect, itertools, and functools caches when they fit the problem.
- **target**: `performance`
- **action**: `recommend`
- **rationale**: Built-ins often move work into optimized implementation paths.

#### Stream large data

`python.performance.stream_large_data` · **soft**

- **when**: `language == "python" and python_performance_requested == true`
- **should**: Stream large or unbounded data and use tracemalloc or equivalent tools for memory growth instead of materializing everything by default.
- **target**: `memory_use`
- **action**: `recommend`
- **rationale**: Memory behavior is often the limiting factor in Python systems.

#### Prefer algorithmic fixes

`python.performance.preference_algorithmic_fix` · **preference**

- **when**: `language == "python" and python_performance_requested == true`
- **prefer**: `measured_algorithmic_or_io_fix`
- **over**:
  - cosmetic_micro_optimization
- **target**: `performance`
- **action**: `prefer`

#### Sources

- python_skills_professional:python-performance
- effective_python_3e:topics
- fluent_python_2e:topics

#### Verification

```yaml
llm_self_check:
- id: python.performance.verify_performance
  type: llm_self_check
  applies_to:
  - performance
  - performance_method
  - memory_use
  severity: advisory
  prompt: Check that Python performance changes are based on a metric or stated bottleneck, keep correctness intact, improve algorithms or I/O before micro-optimizing, and report before/after evidence when available.
```
