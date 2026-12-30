# Rule coverage

Upstream: `ai-policy-runtime` at `2002961ac4005328ff656deed489c77a4caab89c`. Each ID appears once below. The primary file is linked; other activations use identical generated copies. No source rule was discarded.

## [cmake.dependencies.package_management](../../runtime/skills/cmake-package/references/package-management.md)

`skills/domain/cmake/dependencies/package_management.skill.yaml` → `/cmake-package`, `/cmake-dependencies`

- hard: `cmake.dependencies.prefer_targets_for_dependencies`
- soft: `cmake.dependencies.find_package_first_for_installed_packages`
- soft: `cmake.dependencies.pin_fetched_content`
- soft: `cmake.dependencies.choose_fetchcontent_or_externalproject_intentionally`
- preference: `cmake.dependencies.preference_imported_targets`

## [cmake.distribution.install_export_package](../../runtime/skills/cmake-package/references/install-export-package.md)

`skills/domain/cmake/distribution/install_export_package.skill.yaml` → `/cmake-package`

- hard: `cmake.install.keep_packages_relocatable`
- soft: `cmake.install.export_targets`
- soft: `cmake.install.provide_config_package`
- soft: `cmake.install.keep_cpack_secondary`
- preference: `cmake.install.preference_relocatable_targets`

## [cmake.project.compiler_options](../../runtime/skills/cmake-targets/references/compiler-options.md)

`skills/domain/cmake/project/compiler_options.skill.yaml` → `/cmake-targets`, `/cmake-testing`

- hard: `cmake.compiler.do_not_set_compiler_in_project_logic`
- soft: `cmake.compiler.prefer_compile_features`
- soft: `cmake.compiler.keep_warnings_opt_in_for_consumers`
- soft: `cmake.compiler.handle_multi_config_generators`
- soft: `cmake.compiler.treat_abi_options_consistently`
- preference: `cmake.compiler.preference_target_features`

## [cmake.project.sources_options_modules](../../runtime/skills/cmake-targets/references/sources-options-modules.md)

`skills/domain/cmake/project/sources_options_modules.skill.yaml` → `/cmake-targets`

- hard: `cmake.sources.generated_outputs_must_be_declared`
- soft: `cmake.sources.prefer_explicit_sources`
- soft: `cmake.options.prefix_project_options`
- soft: `cmake.modules.prefer_functions_over_macros`
- soft: `cmake.custom_commands.keep_portable`
- preference: `cmake.sources.preference_explicit_sources`

## [cmake.project.target_model](../../runtime/skills/cmake-targets/references/target-model.md)

`skills/domain/cmake/project/target_model.skill.yaml` → `/cmake-targets`, `/cmake-package`, `/cmake-dependencies`, `/cmake-testing`

- hard: `cmake.target_model.prefer_targets_over_globals`
- soft: `cmake.target_model.use_namespaced_aliases`
- soft: `cmake.target_model.keep_top_level_small`
- soft: `cmake.target_model.avoid_mutating_consumer_state`
- preference: `cmake.target_model.preference_target_properties`

## [cmake.project.usage_requirements](../../runtime/skills/cmake-targets/references/usage-requirements.md)

`skills/domain/cmake/project/usage_requirements.skill.yaml` → `/cmake-targets`, `/cmake-package`, `/cmake-dependencies`

- hard: `cmake.usage_requirements.visibility_must_match_contract`
- soft: `cmake.usage_requirements.model_headers_and_features`
- soft: `cmake.usage_requirements.avoid_unnecessary_transitive_links`
- preference: `cmake.usage_requirements.preference_minimal_propagation`

## [cmake.quality.testing_and_analysis](../../runtime/skills/cmake-testing/references/testing-and-analysis.md)

`skills/domain/cmake/quality/testing_and_analysis.skill.yaml` → `/cmake-testing`

- hard: `cmake.quality.keep_quality_tools_opt_in`
- soft: `cmake.testing.use_ctest_entrypoints`
- soft: `cmake.testing.keep_tests_targeted`
- soft: `cmake.quality.attach_analysis_to_targets`
- preference: `cmake.quality.preference_preset_quality_gates`

## [cmake.reproducibility.presets_toolchains](../../runtime/skills/cmake-dependencies/references/presets-toolchains.md)

`skills/domain/cmake/reproducibility/presets_toolchains.skill.yaml` → `/cmake-dependencies`, `/cmake-testing`

- hard: `cmake.reproducibility.keep_builds_out_of_source`
- soft: `cmake.presets.share_project_presets`
- soft: `cmake.presets.encode_ci_workflows`
- soft: `cmake.toolchain.keep_cross_settings_in_toolchain`
- preference: `cmake.presets.preference_named_presets`

## [cpp.api_design.interface_intent](../../runtime/skills/cpp-review/references/interface-intent.md)

`skills/domain/cpp/api_design/interface_intent.skill.yaml` → `/cpp-review`, `/cpp-api`, `/cpp-containers`

- soft: `cpp.api.intent.make_interfaces_hard_to_misuse`
- soft: `cpp.api.intent.avoid_misuse_that_invokes_ub`
- soft: `cpp.api.intent.express_with_types`
- soft: `cpp.api.intent.avoid_comment_only_contract`
- soft: `cpp.api.intent.prefer_standard_view_value_types`
- soft: `cpp.api.intent.use_nodiscard_for_non_error_important_results`
- preference: `cpp.api.intent.preference_explicit_semantics`

## [cpp.api_design.ownership_in_interfaces](../../runtime/skills/cpp-api/references/ownership-in-interfaces.md)

`skills/domain/cpp/api_design/ownership_in_interfaces.skill.yaml` → `/cpp-api`

- soft: `cpp.api.owner.make_transfer_explicit`
- soft: `cpp.api.owner.unique_for_exclusive_transfer`
- soft: `cpp.api.owner.shared_only_for_shared_ownership`
- soft: `cpp.api.owner.raw_for_non_owning_only`
- soft: `cpp.api.owner.avoid_raw_pointer_returns`
- soft: `cpp.api.owner.encode_nullability`
- preference: `cpp.api.owner.preference_unique_over_shared`

## [cpp.api_design.parameter_passing](../../runtime/skills/cpp-api/references/parameter-passing.md)

`skills/domain/cpp/api_design/parameter_passing.skill.yaml` → `/cpp-api`

- soft: `cpp.param.use_value_for_cheap_copy`
- soft: `cpp.param.use_const_ref_when_no_view`
- soft: `cpp.param.use_string_view_for_read_only_string_cpp17`
- soft: `cpp.param.use_span_for_contiguous_range_cpp20`
- soft: `cpp.param.avoid_output_parameters`
- preference: `cpp.param.preference_vocabulary_types`

## [cpp.core.baseline](../../runtime/skills/cpp-review/references/language-baseline.md)

`skills/domain/cpp/base/language_baseline.skill.yaml` → `/cpp-review`, `/cpp-api`, `/cpp-modernize`

- hard: `cpp.core.require_modern_cpp_context`
- soft: `cpp.core.prefer_standard_library`
- preference: `cpp.core.preference.clarity_over_cleverness`

## [cpp.concurrency.atomics_memory_model](../../runtime/skills/cpp-atomics/references/atomics-memory-model.md)

`skills/domain/cpp/concurrency/atomics_memory_model.skill.yaml` → `/cpp-atomics`

- hard: `cpp.atomic.no_volatile_synchronization`
- hard: `cpp.atomic.no_atomic_nonatomic_mixed_access`
- soft: `cpp.atomic.prefer_higher_level_synchronization`
- soft: `cpp.atomic.default_to_seq_cst_unless_justified`
- soft: `cpp.atomic.document_invariant_and_ordering`
- soft: `cpp.atomic.avoid_custom_lock_free_structures`
- preference: `cpp.atomic.preference_simple_protocols`

## [cpp.concurrency.concurrent_data_structures](../../runtime/skills/cpp-containers/references/concurrent-data-structures.md)

`skills/domain/cpp/concurrency/concurrent_data_structures.skill.yaml` → `/cpp-containers`

- hard: `cpp.concurrent_container.no_check_then_act_interface`
- soft: `cpp.concurrent_container.preserve_invariants_inside_public_api`
- soft: `cpp.concurrent_container.do_not_expose_internals`
- soft: `cpp.concurrent_container.choose_lock_granularity_by_usage`
- soft: `cpp.concurrent_container.prefer_existing_library`
- preference: `cpp.concurrent_container.preference_atomic_operation_api`

## [cpp.concurrency.condition_variables](../../runtime/skills/cpp-concurrency/references/condition-variables.md)

`skills/domain/cpp/concurrency/condition_variables.skill.yaml` → `/cpp-concurrency`

- hard: `cpp.condvar.wait_with_predicate`
- hard: `cpp.condvar.guard_predicate_state`
- soft: `cpp.condvar.protect_condition_state`
- soft: `cpp.condvar.notify_after_state_change`
- soft: `cpp.condvar.prefer_future_for_one_shot`
- preference: `cpp.condvar.preference_predicated_wait`

## [cpp.concurrency.coroutines_and_execution](../../runtime/skills/cpp-execution/references/coroutines-and-execution.md)

`skills/domain/cpp/concurrency/coroutines_and_execution.skill.yaml` → `/cpp-execution`

- hard: `cpp.coroutine.require_lifetime_execution_contract`
- hard: `cpp.parallel.no_unsafe_side_effects`
- soft: `cpp.coroutine.prefer_library_abstractions`
- soft: `cpp.coroutine.define_failure_allocation_destruction`
- soft: `cpp.parallel_prefer_pure_or_reduction_callbacks`
- soft: `cpp.parallel.choose_policy_by_semantics`
- preference: `cpp.coroutine.preference_high_level_async`

## [cpp.concurrency.data_race_safety](../../runtime/skills/cpp-concurrency/references/data-race-safety.md)

`skills/domain/cpp/concurrency/data_race_safety.skill.yaml` → `/cpp-concurrency`, `/cpp-containers`, `/cpp-atomics`, `/cpp-execution`, `/cpp-low-latency`

- hard: `cpp.concurrent.no_data_race`
- soft: `cpp.concurrent.make_shared_state_explicit`
- soft: `cpp.concurrent.prefer_sync_or_messages`
- soft: `cpp.concurrent.avoid_exposed_unsynchronized_state`
- preference: `cpp.concurrent.preference_isolated_state`

## [cpp.concurrency.lock_free_expert](../../runtime/skills/cpp-atomics/references/lock-free-expert.md)

`skills/domain/cpp/concurrency/lock_free_expert.skill.yaml` → `/cpp-atomics`

- hard: `cpp.lock_free.require_reclamation_aba_progress_contract`
- hard: `cpp.lock_free.no_unsafe_reclamation`
- soft: `cpp.lock_free.prefer_proven_library`
- soft: `cpp.lock_free.test_beyond_tsan`
- preference: `cpp.lock_free.preference_library_or_lock`

## [cpp.concurrency.synchronization_and_locks](../../runtime/skills/cpp-concurrency/references/synchronization-and-locks.md)

`skills/domain/cpp/concurrency/synchronization_and_locks.skill.yaml` → `/cpp-concurrency`, `/cpp-containers`

- hard: `cpp.lock.use_raii_lock`
- hard: `cpp.lock.no_temporary_unnamed_lock`
- soft: `cpp.lock.minimize_critical_section`
- soft: `cpp.lock.avoid_unknown_code_while_locked`
- soft: `cpp.lock.prefer_single_mutex_at_a_time`
- soft: `cpp.lock.use_atomic_multi_mutex_locking`
- preference: `cpp.lock.preference_scoped_locking`

## [cpp.concurrency.tasks_and_futures](../../runtime/skills/cpp-concurrency/references/tasks-and-futures.md)

`skills/domain/cpp/concurrency/tasks_and_futures.skill.yaml` → `/cpp-concurrency`, `/cpp-execution`

- soft: `cpp.task.prefer_task_for_result_work`
- soft: `cpp.task.make_launch_semantics_explicit`
- soft: `cpp.task.consume_future_result`
- soft: `cpp.task.bound_task_creation`
- preference: `cpp.task.preference_tasks_over_threads`

## [cpp.concurrency.thread_lifetime](../../runtime/skills/cpp-concurrency/references/thread-lifetime.md)

`skills/domain/cpp/concurrency/thread_lifetime.skill.yaml` → `/cpp-concurrency`, `/cpp-execution`

- hard: `cpp.thread.no_unmanaged_thread_lifetime`
- soft: `cpp.thread.make_ownership_explicit`
- soft: `cpp.thread.prefer_jthread_cpp20`
- soft: `cpp.thread.avoid_detached_threads`
- preference: `cpp.thread.preference_scoped_thread_owner`

## [cpp.concurrency.thread_pools_executors](../../runtime/skills/cpp-concurrency/references/thread-pools-executors.md)

`skills/domain/cpp/concurrency/thread_pools_executors.skill.yaml` → `/cpp-concurrency`, `/cpp-execution`

- hard: `cpp.executor.require_capacity_and_shutdown_contract`
- soft: `cpp.executor.define_completion_failure_cancellation`
- soft: `cpp.executor.preserve_worker_liveness`
- preference: `cpp.executor.preference_explicit_executor_boundary`

## [cpp.error_handling.error_model](../../runtime/skills/cpp-review/references/error-model.md)

`skills/domain/cpp/error_handling/error_model.skill.yaml` → `/cpp-review`, `/cpp-lifetime`, `/cpp-api`, `/cpp-concurrency`, `/cpp-execution`

- soft: `cpp.error.use_consistent_error_model`
- soft: `cpp.error.make_recovery_visible`
- soft: `cpp.error.keep_cleanup_exception_safe`
- soft: `cpp.error.mark_recoverable_results_nodiscard`
- soft: `cpp.error.centralize_repeated_exception_translation`
- preference: `cpp.error.preference_local_recovery`

## [cpp.performance.allocation_control](../../runtime/skills/cpp-low-latency/references/allocation-control.md)

`skills/domain/cpp/performance/allocation_control.skill.yaml` → `/cpp-low-latency`

- soft: `cpp.alloc.avoid_unnecessary_dynamic_allocation`
- soft: `cpp.alloc.prefer_automatic_storage_when_lifetime_is_local`
- soft: `cpp.alloc.reserve_when_size_known`
- soft: `cpp.alloc.prefer_array_or_vector_for_locality`
- soft: `cpp.alloc.localize_custom_allocation_strategy`
- soft: `cpp.alloc.avoid_initializer_list_for_non_trivial_hot_data`
- soft: `cpp.alloc.avoid_unnecessary_type_erasure_in_hot_paths`
- soft: `cpp.alloc.avoid_premature_optimization`
- preference: `cpp.alloc.preference_clarity_outside_hot_path`

## [cpp.performance.hot_path](../../runtime/skills/cpp-low-latency/references/hot-path.md)

`skills/domain/cpp/performance/hot_path.skill.yaml` → `/cpp-low-latency`

- soft: `cpp.hot_path.preserve_safety`
- soft: `cpp.hot_path.minimize_allocation`
- soft: `cpp.hot_path.avoid_unnecessary_copies`
- soft: `cpp.hot_path.prefer_cache_friendly_layout`
- preference: `cpp.hot_path.preference_performance_when_safe`

## [cpp.resource_management.raii](../../runtime/skills/cpp-review/references/raii.md)

`skills/domain/cpp/resource_management/raii.skill.yaml` → `/cpp-review`, `/cpp-lifetime`, `/cpp-modernize`, `/cpp-concurrency`, `/cpp-containers`, `/cpp-low-latency`

- hard: `cpp.raii.no_leaked_owned_resource`
- soft: `cpp.raii.prefer_raii`
- soft: `cpp.raii.avoid_naked_new_delete`
- soft: `cpp.raii.prefer_standard_owners`
- soft: `cpp.raii.ensure_exception_safe_cleanup`
- soft: `cpp.raii.prefer_rule_of_zero`
- soft: `cpp.raii.follow_rule_of_five_for_manual_resources`
- soft: `cpp.raii.prefer_make_unique_or_make_shared`
- preference: `cpp.raii.preference_single_owner`

## [cpp.safety.bounds_safety](../../runtime/skills/cpp-review/references/bounds-safety.md)

`skills/domain/cpp/safety/bounds_safety.skill.yaml` → `/cpp-review`

- hard: `cpp.bounds.no_unproven_unchecked_access`
- soft: `cpp.bounds.prefer_range_abstractions`
- soft: `cpp.bounds.prefer_span_for_contiguous_ranges_cpp20`
- soft: `cpp.bounds.avoid_pointer_arithmetic`
- soft: `cpp.bounds.prefer_algorithms_or_views_for_range_logic`
- soft: `cpp.bounds.do_not_reuse_stateful_views_when_source_can_change`
- preference: `cpp.bounds.preference_range_intent`

## [cpp.safety.ownership_and_lifetime](../../runtime/skills/cpp-lifetime/references/ownership-and-lifetime.md)

`skills/domain/cpp/safety/ownership_and_lifetime.skill.yaml` → `/cpp-lifetime`, `/cpp-review`, `/cpp-api`, `/cpp-modernize`, `/cpp-concurrency`, `/cpp-containers`, `/cpp-execution`, `/cpp-low-latency`

- hard: `cpp.ownership.no_resource_leak`
- hard: `cpp.lifetime.no_dangling_access`
- hard: `cpp.lifetime.no_return_local_address`
- soft: `cpp.ownership.make_ownership_explicit`
- soft: `cpp.lifetime.borrow_only_when_clear`
- soft: `cpp.ownership.use_owner_types_for_transfer`
- preference: `cpp.ownership.preference_explicit_lifetime`

## [cpp.safety.type_safety](../../runtime/skills/cpp-review/references/type-safety.md)

`skills/domain/cpp/safety/type_safety.skill.yaml` → `/cpp-review`

- hard: `cpp.type.no_unsafe_cast`
- soft: `cpp.type.prefer_type_safe_abstractions`
- soft: `cpp.type.avoid_narrowing_without_justification`
- soft: `cpp.type.prefer_scoped_enum`
- soft: `cpp.type.avoid_boolean_trap_parameters`
- soft: `cpp.type.prevent_easily_swappable_parameters`
- preference: `cpp.type.preference_domain_types`

## [cpp.safety.undefined_behavior](../../runtime/skills/cpp-review/references/undefined-behavior.md)

`skills/domain/cpp/safety/undefined_behavior.skill.yaml` → `/cpp-review`, `/cpp-lifetime`, `/cpp-api`, `/cpp-modernize`, `/cpp-concurrency`, `/cpp-containers`, `/cpp-atomics`, `/cpp-execution`, `/cpp-low-latency`

- hard: `cpp.ub.no_undefined_behavior`
- hard: `cpp.ub.no_invalid_lifetime_access`
- hard: `cpp.ub.no_invalid_cast`
- hard: `cpp.ub.no_null_this_or_reference_checks`
- soft: `cpp.ub.guard_signed_overflow`
- soft: `cpp.ub.use_after_move_only_when_valid`
- soft: `cpp.ub.initialize_non_const_non_auto_values`
- soft: `cpp.ub.avoid_default_switch_when_exhaustiveness_matters`
- preference: `cpp.ub.preference_safety_first`

## [cpp.source_structure.source_file_organization](../../runtime/skills/cpp-modernize/references/source-file-organization.md)

`skills/domain/cpp/source_structure/source_file_organization.skill.yaml` → `/cpp-modernize`, `/cpp-api`

- soft: `cpp.source.headers_self_contained`
- soft: `cpp.source.avoid_unnecessary_includes`
- soft: `cpp.source.prefer_forward_declarations`
- soft: `cpp.source.separate_interface_when_clearer`
- soft: `cpp.source.avoid_hidden_global_initialization`
- soft: `cpp.source.prefer_module_interfaces_when_project_supports_modules`
- soft: `cpp.source.use_inline_constexpr_for_header_globals`
- soft: `cpp.source.place_constexpr_interfaces_where_consumers_can_use_them`
- preference: `cpp.source.preference_minimal_dependency`

## [cpp.standard.cpp17.best_practices](../../runtime/skills/cpp-modernize/references/cpp17-best-practices.md)

`skills/domain/cpp/standard/cpp17_best_practices.skill.yaml` → `/cpp-modernize`, `/cpp-api`, `/cpp-templates`, `/cpp-low-latency`

- soft: `cpp17.prefer_string_view_for_read_only_string_parameters`
- soft: `cpp17.prefer_optional_for_normal_absence`
- soft: `cpp17.prefer_variant_for_closed_alternatives`
- soft: `cpp17.prefer_filesystem_for_paths`
- soft: `cpp17.prefer_if_switch_initializer`
- preference: `cpp17.preference_modern_vocabulary_types`

## [cpp.standard.cpp20.best_practices](../../runtime/skills/cpp-templates/references/cpp20-best-practices.md)

`skills/domain/cpp/standard/cpp20_best_practices.skill.yaml` → `/cpp-templates`, `/cpp-api`, `/cpp-modernize`, `/cpp-low-latency`

- soft: `cpp20.prefer_span_for_contiguous_ranges`
- soft: `cpp20.prefer_concepts_for_template_constraints`
- soft: `cpp20.prefer_jthread_for_owned_threads`
- soft: `cpp20.prefer_starts_ends_with`
- soft: `cpp20.prefer_constexpr_capable_facilities`
- preference: `cpp20.preference_precise_modern_facility`

## [cpp.standard.cpp23.best_practices](../../runtime/skills/cpp-api/references/cpp23-best-practices.md)

`skills/domain/cpp/standard/cpp23_best_practices.skill.yaml` → `/cpp-api`, `/cpp-modernize`

- soft: `cpp23.prefer_import_std_when_modules_are_available`
- soft: `cpp23.export_module_overloads_consistently`
- soft: `cpp23.prefer_print_for_formatted_output`
- soft: `cpp23.prefer_standard_range_views_when_clear`
- soft: `cpp23.use_unreachable_only_with_proven_invariant`
- soft: `cpp23.consider_bind_back_over_bind_for_simple_binding`
- preference: `cpp23.preference_precise_modern_facility`

## [cpp.standard.standard_availability](../../runtime/skills/cpp-modernize/references/standard-availability.md)

`skills/domain/cpp/standard/standard_availability.skill.yaml` → `/cpp-modernize`, `/cpp-review`, `/cpp-api`, `/cpp-templates`, `/cpp-atomics`, `/cpp-execution`, `/cpp-low-latency`, `/cpp-verify`

- hard: `cpp.standard.no_cpp20_facility_in_cpp17`
- hard: `cpp.standard.no_unavailable_library_recommendation`
- hard: `cpp.standard.no_cpp23_facility_before_cpp23`
- soft: `cpp.standard.provide_version_appropriate_fallback`
- preference: `cpp.standard.preference_available_facility`

## [cpp.templates.generic_constraints](../../runtime/skills/cpp-templates/references/generic-constraints.md)

`skills/domain/cpp/templates/generic_constraints.skill.yaml` → `/cpp-templates`

- soft: `cpp.templates.prefer_concepts_cpp20`
- soft: `cpp.templates.cpp17.prefer_readable_sfinae`
- soft: `cpp.templates.avoid_unconstrained_templates`
- soft: `cpp.templates.keep_diagnostics_understandable`
- soft: `cpp.templates.extract_template_for_type_or_policy_variation`
- soft: `cpp.templates.avoid_template_abstraction_for_incidental_similarity`
- soft: `cpp.templates.prefer_if_constexpr_over_sfinae_for_internal_branching`
- soft: `cpp.templates.factor_parameter_independent_code`
- preference: `cpp.templates.preference_named_concepts`

## [cpp.verification.execution](../../runtime/skills/cpp-verify/references/execution.md)

`skills/domain/cpp/verification/execution.skill.yaml` → `/cpp-verify`

- soft: `cpp.verify.execution.discover_verification_entrypoints`
- soft: `cpp.verify.execution.run_relevant_low_cost_checks`
- soft: `cpp.verify.execution.report_commands_and_results`
- soft: `cpp.verify.execution.explain_unrun_checks`
- soft: `cpp.verify.execution.prioritize_targeted_tests_for_risky_changes`
- soft: `cpp.verify.execution.use_sanitizer_or_static_analysis_for_memory_risk`
- soft: `cpp.verify.execution.inspect_fuzzing_for_untrusted_inputs`
- preference: `cpp.verify.execution.preference_targeted_before_full_matrix`

## [cpp.verification.tooling](../../runtime/skills/cpp-review/references/tooling.md)

`skills/domain/cpp/verification/tooling.skill.yaml` → `/cpp-review`, `/cpp-verify`

- soft: `cpp.verify.require_single_test_command`
- soft: `cpp.verify.enable_compiler_warnings`
- soft: `cpp.verify.use_static_analysis`
- soft: `cpp.verify.use_sanitizers_for_memory_and_ub`
- soft: `cpp.verify.cover_debug_release_and_sanitizer_modes`
- soft: `cpp.verify.use_multiple_compilers_when_portability_matters`
- soft: `cpp.verify.add_fuzzing_for_untrusted_or_parser_inputs`
- soft: `cpp.verify.use_build_generators_and_package_managers`
- preference: `cpp.verify.preference_repeatable_tooling`

## [git.collaboration.conflict_and_review](../../runtime/skills/git-workflow/references/conflict-and-review.md)

`skills/domain/git/collaboration/conflict_and_review.skill.yaml` → `/git-workflow`

- hard: `git.conflict.remove_markers_and_preserve_intent`
- soft: `git.conflict.inspect_both_sides`
- soft: `git.conflict.avoid_blind_ours_theirs`
- soft: `git.review.summarize_review_scope`
- soft: `git.review.keep_pr_diff_reviewable`
- soft: `git.review.check_pr_readiness`
- soft: `git.review.match_pr_title_style`
- preference: `git.review.preference_reviewable_diff`

## [git.history.rewrite_safety](../../runtime/skills/git-workflow/references/history-rewrite-safety.md)

`skills/domain/git/history/history_rewrite_safety.skill.yaml` → `/git-workflow`, `/git-commit`

- hard: `git.history.do_not_rewrite_shared_history_without_consent`
- hard: `git.history.prefer_revert_for_published_undo`
- soft: `git.history.explain_reset_scope`
- soft: `git.history.use_force_with_lease`
- soft: `git.history_keep_rewrites_local`
- preference: `git.history.preference_revert_shared_reset_local`

## [git.workflow.branching_and_sync](../../runtime/skills/git-workflow/references/branching-and-sync.md)

`skills/domain/git/workflow/branching_and_sync.skill.yaml` → `/git-workflow`

- hard: `git.branch.confirm_target_branch`
- hard: `git.branch.do_not_push_directly_to_protected_branch`
- soft: `git.branch.keep_work_on_topic_branch`
- soft: `git.branch.use_clear_branch_names`
- soft: `git.branch.keep_release_branches_focused`
- soft: `git.branch_fetch_before_integrating`
- soft: `git.branch.use_ff_only_for_mainline_pull`
- soft: `git.branch_choose_merge_or_rebase_intentionally`
- preference: `git.branch.preference_topic_branch_over_mainline_work`

## [git.workflow.commit_hygiene](../../runtime/skills/git-commit/references/commit-hygiene.md)

`skills/domain/git/workflow/commit_hygiene.skill.yaml` → `/git-commit`

- hard: `git.commit.message_must_match_changes`
- hard: `git.commit.do_not_commit_arbitrary_wip`
- soft: `git.commit.keep_commits_logical`
- soft: `git.commit.plan_split_for_large_or_mixed_changes`
- soft: `git.commit.write_useful_subject`
- soft: `git.commit.use_conventional_format_when_requested`
- soft: `git.commit.keep_subject_and_body_useful`
- soft: `git.commit.review_diff_before_commit`
- soft: `git.commit.run_lightweight_checks_before_commit`
- preference: `git.commit.preference_small_reviewable_commits`

## [git.workflow.stash_and_clean_safety](../../runtime/skills/git-cleanup/references/stash-and-clean-safety.md)

`skills/domain/git/workflow/stash_and_clean_safety.skill.yaml` → `/git-cleanup`

- hard: `git.clean.require_dry_run_before_delete`
- hard: `git.clean.do_not_clean_ignored_without_explicit_scope`
- soft: `git.stash.prefer_stash_for_unfinished_work`
- soft: `git.stash.include_untracked_when_needed`
- soft: `git.stash.prefer_stash_branch_for_old_entries`
- preference: `git.stash.preference_temporary_state_over_wip_commit`

## [git.workflow.working_tree_safety](../../runtime/skills/git-workflow/references/working-tree-safety.md)

`skills/domain/git/workflow/working_tree_safety.skill.yaml` → `/git-workflow`, `/git-commit`, `/git-cleanup`

- hard: `git.working_tree.do_not_discard_local_work`
- hard: `git.working_tree.protect_secrets_and_local_paths`
- soft: `git.working_tree.inspect_before_state_change`
- soft: `git.working_tree.inspect_branch_and_recent_history`
- soft: `git.working_tree.stage_intentionally`
- preference: `git.working_tree.preference_explicit_over_implicit`

## [python.api_design.interfaces_and_typing](../../runtime/skills/python-api/references/interfaces-and-typing.md)

`skills/domain/python/api_design/interfaces_and_typing.skill.yaml` → `/python-api`

- hard: `python.api.no_shared_mutable_public_state`
- soft: `python.api.design_for_common_case`
- soft: `python.api.use_type_hints_for_public_contracts`
- soft: `python.api.prefer_protocols_for_structural_contracts`
- soft: `python.api.keep_side_effects_visible`
- soft: `python.api.prefer_properties_over_trivial_accessors`
- preference: `python.api.preference_explicit_contract_over_implicit_convention`

## [python.core.pythonic_baseline](../../runtime/skills/python-review/references/pythonic-baseline.md)

`skills/domain/python/base/pythonic_baseline.skill.yaml` → `/python-review`, `/python-api`, `/python-testing`, `/python-cli`, `/python-packaging`, `/python-concurrency`, `/python-performance`

- hard: `python.core.preserve_behavior`
- hard: `python.core.do_not_disable_validation`
- soft: `python.core.prefer_explicit_readable_code`
- soft: `python.core.use_language_native_idioms`
- soft: `python.core.inspect_project_conventions`
- soft: `python.core.prefer_standard_library_first`
- soft: `python.core.keep_import_time_light`
- soft: `python.core.avoid_clever_density`
- soft: `python.core.validate_appropriate_level`
- preference: `python.core.preference_readability_over_cleverness`

## [python.classes.classes_protocols](../../runtime/skills/python-api/references/classes-protocols.md)

`skills/domain/python/classes/classes_protocols.skill.yaml` → `/python-api`

- soft: `python.classes.prefer_functions_for_simple_interfaces`
- soft: `python.classes.use_dataclasses_for_lightweight_data`
- soft: `python.classes.prefer_composition`
- soft: `python.classes.use_protocols_for_behavior`
- soft: `python.classes.avoid_concrete_builtin_subclassing`
- soft: `python.classes.special_methods_match_protocols`
- preference: `python.classes.preference_composition_over_inheritance`

## [python.cli.cli_applications](../../runtime/skills/python-cli/references/cli-applications.md)

`skills/domain/python/cli/cli_applications.skill.yaml` → `/python-cli`, `/python-packaging`

- hard: `python.cli.no_work_at_import_time`
- soft: `python.cli.use_main_argv`
- soft: `python.cli.separate_parsing_from_business_logic`
- soft: `python.cli.use_logging_for_diagnostics`
- soft: `python.cli.define_entry_points_for_packages`
- preference: `python.cli.preference_testable_main`

## [python.concurrency.async_and_concurrency](../../runtime/skills/python-concurrency/references/async-and-concurrency.md)

`skills/domain/python/concurrency/async_and_concurrency.skill.yaml` → `/python-concurrency`, `/python-performance`

- hard: `python.concurrency.no_unbounded_concurrency`
- hard: `python.concurrency.no_blocking_async_calls`
- soft: `python.concurrency.choose_model_by_workload`
- soft: `python.concurrency.protect_shared_state`
- soft: `python.concurrency.handle_timeouts_and_cancellation`
- preference: `python.concurrency.preference_message_passing`

## [python.functions.function_contracts](../../runtime/skills/python-api/references/function-contracts.md)

`skills/domain/python/functions/function_contracts.skill.yaml` → `/python-api`

- hard: `python.functions.no_mutable_default_arguments`
- soft: `python.functions.keep_coherent`
- soft: `python.functions.make_return_contract_explicit`
- soft: `python.functions.use_keyword_only_for_ambiguous_arguments`
- soft: `python.functions.preserve_decorator_metadata`
- soft: `python.functions.avoid_flag_multiplexing`
- preference: `python.functions.preference_explicit_parameters`

## [python.packaging.project_packaging](../../runtime/skills/python-packaging/references/project-packaging.md)

`skills/domain/python/packaging/project_packaging.skill.yaml` → `/python-packaging`, `/python-performance`

- hard: `python.packaging.do_not_switch_tools_casually`
- hard: `python.packaging.no_global_install_assumption`
- soft: `python.packaging.follow_existing_packaging_tool`
- soft: `python.packaging.declare_runtime_metadata`
- soft: `python.packaging.separate_runtime_and_dev_deps`
- soft: `python.packaging.smoke_test_builds`
- preference: `python.packaging.preference_existing_toolchain`

## [python.performance.performance_engineering](../../runtime/skills/python-concurrency/references/performance-engineering.md)

`skills/domain/python/performance/performance_engineering.skill.yaml` → `/python-concurrency`, `/python-performance`

- hard: `python.performance.no_unmeasured_complex_optimization`
- soft: `python.performance.measure_before_after`
- soft: `python.performance.fix_algorithms_before_micro_optimizing`
- soft: `python.performance.use_builtins_and_stdlib`
- soft: `python.performance.stream_large_data`
- preference: `python.performance.preference_algorithmic_fix`

## [python.quality.data_model_and_control_flow](../../runtime/skills/python-review/references/data-model-and-control-flow.md)

`skills/domain/python/quality/data_model_and_control_flow.skill.yaml` → `/python-review`, `/python-performance`

- soft: `python.quality.use_truthiness_intentionally`
- soft: `python.quality.prefer_comprehensions_when_simple`
- soft: `python.quality.prefer_iteration_protocols`
- soft: `python.quality.choose_standard_collections`
- soft: `python.quality.stream_with_generators`
- preference: `python.quality.preference_clear_loop_over_dense_expression`

## [python.safety.resources_and_errors](../../runtime/skills/python-review/references/resources-and-errors.md)

`skills/domain/python/safety/resources_and_errors.skill.yaml` → `/python-review`, `/python-cli`, `/python-concurrency`

- hard: `python.safety.no_silent_broad_exception`
- hard: `python.safety.no_unmanaged_external_resource`
- soft: `python.safety.use_context_managers`
- soft: `python.safety.catch_specific_exceptions`
- soft: `python.safety.make_failure_contract_explicit`
- preference: `python.safety.preference_context_manager_over_manual_cleanup`

## [python.security.security_boundaries](../../runtime/skills/python-cli/references/security-boundaries.md)

`skills/domain/python/security/security_boundaries.skill.yaml` → `/python-cli`

- hard: `python.security.no_eval_exec_for_untrusted_input`
- hard: `python.security.no_unsafe_deserialization`
- hard: `python.security.no_secret_leakage`
- soft: `python.security.validate_external_input`
- soft: `python.security.use_safe_subprocess_apis`
- soft: `python.security.prevent_path_escape`
- soft: `python.security.parameterize_queries`
- preference: `python.security.preference_allowlist_over_dynamic_dispatch`

## [python.style.readability_and_naming](../../runtime/skills/python-review/references/readability-and-naming.md)

`skills/domain/python/style/readability_and_naming.skill.yaml` → `/python-review`, `/python-testing`

- hard: `python.style.no_wildcard_imports`
- soft: `python.style.follow_pep8_when_sensible`
- soft: `python.style.name_by_role`
- soft: `python.style.avoid_ambiguous_short_names`
- soft: `python.style.organize_imports`
- soft: `python.style.prefer_module_import_boundaries`
- soft: `python.style.use_docstrings_for_public_api`
- soft: `python.style.comments_explain_why`
- preference: `python.style.preference_project_style_over_external_defaults`

## [python.testing.testing_practices](../../runtime/skills/python-review/references/testing-practices.md)

`skills/domain/python/testing/testing_practices.skill.yaml` → `/python-review`, `/python-testing`, `/python-packaging`

- hard: `python.testing.no_incomplete_passing_tests`
- soft: `python.testing.write_behavior_named_tests`
- soft: `python.testing.keep_tests_isolated`
- soft: `python.testing.prefer_focused_unit_tests`
- soft: `python.testing.cover_boundaries_and_failures`
- preference: `python.testing.preference_deterministic_tests`

## [python.typing.static_typing](../../runtime/skills/python-review/references/static-typing.md)

`skills/domain/python/typing/static_typing.skill.yaml` → `/python-review`, `/python-api`, `/python-testing`

- hard: `python.typing.no_unexplained_type_ignore`
- soft: `python.typing.type_public_boundaries_first`
- soft: `python.typing.contain_any`
- soft: `python.typing.model_external_dicts`
- soft: `python.typing.use_overloads_selectively`
- preference: `python.typing.preference_validation_over_cast`

## [generic.architecture.hierarchy_cleanup](../../runtime/skills/refactor/references/hierarchy-cleanup.md)

`skills/generic/architecture/hierarchy_cleanup.skill.yaml` → `/refactor`

- soft: `generic.hierarchy.clarify_layers`
- soft: `generic.hierarchy.keep_dependency_direction_stable`
- soft: `generic.hierarchy.avoid_cycles`
- preference: `generic.hierarchy.preference_clear_call_chain`

## [generic.code_quality.api_usability](../../runtime/skills/production-review/references/api-usability.md)

`skills/generic/code_quality/api_usability.skill.yaml` → `/production-review`

- soft: `generic.api.minimize_user_steps`
- soft: `generic.api.provide_reasonable_defaults`
- soft: `generic.api.hide_incidental_wiring`
- preference: `generic.api.preference_simple_common_case`

## [generic.code_quality.complexity_reduction](../../runtime/skills/production-review/references/complexity-reduction.md)

`skills/generic/code_quality/complexity_reduction.skill.yaml` → `/production-review`, `/refactor`

- hard: `generic.complexity.preserve_observable_behavior`
- soft: `generic.complexity.remove_accidental_complexity`
- soft: `generic.complexity.keep_useful_structure`
- soft: `generic.complexity.avoid_over_abstraction`
- preference: `generic.complexity.preference_effective_over_accidental`

## [generic.code_quality.expressive_implementation](../../runtime/skills/production-review/references/expressive-implementation.md)

`skills/generic/code_quality/expressive_implementation.skill.yaml` → `/production-review`, `/refactor`

- soft: `generic.expression.use_language_native_constructs`
- soft: `generic.expression.avoid_clever_expression`
- preference: `generic.expression.preference_clear_native_expression`

## [generic.code_quality.implementation_polish](../../runtime/skills/production-review/references/implementation-polish.md)

`skills/generic/code_quality/implementation_polish.skill.yaml` → `/production-review`

- soft: `generic.polish.complete_component_contract`
- soft: `generic.polish.handle_boundaries_and_errors`
- soft: `generic.polish.replace_temporary_implementation_details`
- preference: `generic.polish.preference_finished_component`

## [generic.refactoring.component_grouping](../../runtime/skills/refactor/references/component-grouping.md)

`skills/generic/refactoring/component_grouping.skill.yaml` → `/refactor`

- soft: `generic.grouping.group_related_components`
- soft: `generic.grouping.name_component_boundaries`
- soft: `generic.grouping.avoid_large_bucket_components`
- preference: `generic.grouping.preference_cohesion`

## [generic.refactoring.duplication_extraction](../../runtime/skills/production-review/references/duplication-extraction.md)

`skills/generic/refactoring/duplication_extraction.skill.yaml` → `/production-review`, `/refactor`

- soft: `generic.duplication.extract_common_logic`
- soft: `generic.duplication.keep_incidental_similarity_local`
- preference: `generic.duplication.preference_shared_responsibility`

## [generic.refactoring.parameterized_abstraction](../../runtime/skills/refactor/references/parameterized-abstraction.md)

`skills/generic/refactoring/parameterized_abstraction.skill.yaml` → `/refactor`

- soft: `generic.parameterized.extract_shared_structure`
- soft: `generic.parameterized.keep_variation_named`
- soft: `generic.parameterized.avoid_boolean_soup`
- preference: `generic.parameterized.preference_explicit_variation`

## Pack-only override

- `cpp.low_latency.preference.performance_when_safe` → `/cpp-low-latency` (additional to the module rules).
