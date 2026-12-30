# Wuwe Desktop

Wuwe Desktop is the optional Qt desktop application built on Wuwe. `runtime_desktop.cpp`
composes the provider, tools and SQLite store. Domain applications can supply another
`agent::host::agent_host_service` through `host_backend`, or inject a composite tool
provider and approval policy into the built-in Host. QML never receives the client, saved credential values or continuation tokens.

## Windows desktop distribution

See [Start here](packaging/START-HERE.md) for setup, upgrades and recovery. The desktop ZIP
is separate from both the framework SDK and the installed Consumer targets. It uses
`VERSION` from the project root and includes no model, default account or user data.

Use CMake 3.21+, Visual Studio 2022 x64 with its redistributable files, a shared MSVC Qt kit
with windeployqt (tested with 6.11.1), dynamic x64 SQLite and the bundled CPR/curl/zlib
build. Configure as below with `WUWE_ENABLE_INSTALL=ON`; set `WUWE_RUNTIME_SQLITE_DLL`
if the DLL is not beside the SQLite library or in the adjacent bin directory.

```powershell
cmake --build build-runtime --config Release --target wuwe_runtime_package
```

This builds the app, installs only `RuntimeDesktop` into a private staging directory,
deploys dependencies and writes `wuwe-desktop-<version>-windows-x64.zip` plus `.sha256` under
`build-runtime/runtime/packages/`. The target replaces its own staging and verification
folders. Do not keep files there. Extraction, version, required files, forbidden entries,
embedded QML, a temporary session and SQLite are checked before promoting the archive.
The offline smoke test runs without the development kit on PATH. It is not a clean-VM
or live-provider test. Run the full Release test suite and the installed Consumer fixture
before shipping. Verify the archive hash independently after transfer.

This target produces an unsigned local build, not a public release. Before redistribution,
review [third-party notices](packaging/THIRD_PARTY.md), supply the corresponding Qt sources,
check the intended signing and update policy, and test on a clean target OS. Never publish
an install prefix or an application data directory as a desktop distribution.

## Build and test

Use Qt 6.5+ (Quick Controls, Concurrent, Network, LinguistTools), SQLite3 and
cmark-gfm with its core extensions (vcpkg package `cmark-gfm`; in manifest mode
use `-DVCPKG_MANIFEST_FEATURES=runtime` with the vcpkg toolchain). The desktop
uses cmark-gfm for Markdown; the SDK does not link it. Raw HTML and automatic
image loading are disabled. On Windows, add Qt, SQLite and cmark-gfm DLLs to
PATH for build-tree launches. Set CMAKE_PREFIX_PATH for Qt and cmark-gfm and,
if necessary, SQLite3_INCLUDE_DIR and SQLite3_LIBRARY.
The framework alone does not require Qt or SQLite.

```powershell
cmake -S . -B build-runtime -DWUWE_BUILD_RUNTIME=ON -DWUWE_RUNTIME_BUILD_TESTS=ON -DWUWE_BUILD_TESTS=OFF -DWUWE_BUILD_EXAMPLES=OFF -DWUWE_SQLITE_MODE=on -DWUWE_FETCH_CPR=ON
cmake --build build-runtime --config Debug
ctest --test-dir build-runtime -C Debug -R '^wuwe_runtime_' --output-on-failure
```

## Prompt suggestions

After a reply, the empty composer may show a suggested follow-up. Press **→** to
insert it as editable text, or **Esc** to dismiss it. Accepting never sends a
message or approves a tool. Typing, adding an image or switching chats clears it.
Turn it off under **Settings → Models → Suggest a follow-up prompt after replies**.
The desktop defaults to on and saves the preference in `desktop.ini`.

The model can append one optional final line, `<wuwe-next>…</wuwe-next>`, in the
same response. This adds tokens, not a second request. The standard Host filters
that line before streaming or saving the answer. Suggestions are transient: they
are not restored from the run store or included in history unless you send them.
SDK callers opt in per run with `run_request::prompt_suggestions` or
`set_prompt_suggestions(request, true)` for a Host request. Read the optional
UTF-8 string with `prompt_suggestion_from_event(event)` on the live
`assistant_message` event. The wire keys remain `promptSuggestions` (input) and
`promptSuggestion` (output).

Custom executors can reuse the installed `<wuwe/runtime/prompt_suggestion_client.hpp>`
without changing their own runner. Link `wuwe::wuwe_runtime_core`, create one
adapter per run and keep the underlying provider shared. For an opted-in text
request, prepare the provider-facing copy **before** context budgeting:

```cpp
wuwe::runtime::prompt_suggestion_client client(provider);
wuwe::runtime::prepare_prompt_suggestions(request);
auto response = client.complete(request, stop);
// After checking the run succeeded, attach only to the matching final answer.
auto hint = client.take(response.content);
```

Use `prompt_suggestions_requested(job)` to check opt-in. Return the hint in
`agent_host_service::execution_result::prompt_suggestion`, never in `content`.
The adapter does not add a second request, retry or modify a persisted prompt.
Explicit response formats and JSON schemas bypass suggestion processing.

For an existing prompt builder or retry loop, `<wuwe/runtime/prompt_suggestion.hpp>`
provides `prompt_suggestion_instructions()` and `prompt_suggestion_decoder`.
Use one decoder per attempt. Append `feed()` deltas and `finish().content` for the
visible answer; the same `finish()` result carries `suggestion`. Discard failed
attempts. `decode()` handles complete responses. Only a trailing group of reserved
lines is hidden; repeated or oversized trailers yield no suggestion. The decoder
buffers an ambiguous suffix until ordinary text follows, in which case it restores
that suffix byte-for-byte. Fence literal examples at the very end of a reply.

## Images and conversation history

Use **+ → Add images**, paste a screenshot with Ctrl+V, or drop local images
into the conversation. Send an image alone or add a prompt. The selected model
must support images. The desktop accepts PNG, JPEG, GIF and BMP, plus WebP
when the Qt WebP plugin is installed (first frame only). Attach up to eight
images per message. Files are limited to 20 MiB and
32 megapixels each. The desktop removes metadata, fits the longest side to
2048 pixels and limits the resulting PNGs to 20 MiB combined.

Images are stored locally under `images/` for previews. Session JSON references
opaque IDs, not original paths or encoded pixels. Only images attached to the
submitted turn are sent, including when editing and resending that turn. Later
messages do not automatically re-upload earlier images. Removing a draft image
or deleting its chat removes the corresponding local copies; do not treat
this as secure erasure.

Under **Projects**, open a trusted folder to start a workspace chat. Chats in
that folder appear together, even after restart. Click the project name to
collapse or expand it. Hover or focus the project for **+** (start a new Manual
chat) and **…** (pin, rename or hide the project). **+** connects a new chat to
the saved folder without another prompt if the folder still matches a trusted
project. Otherwise it asks for confirmation. It never copies Auto permissions
or reconnects chats you explicitly disconnected. Renaming
only changes the sidebar label. Hiding never deletes a file or chat; use the eye
beside **Projects** to show hidden projects and restore one from its menu.
Each chat has its own history and connection. Projects are grouped by full
folder path and disappear when their last chat is deleted. **New chat** (Ctrl+N)
starts a regular conversation outside any project.

The left edge of the transcript shows one mark per user turn. Hover or focus a
mark to preview the question and answer, then click to jump to that turn.
Scroll the marks independently in long conversations.

Use Ctrl+K to search titles, folders, project aliases and message text. Use the conversation's
**…** menu to pin it, mark it unread, rename or delete it. Pinned chats appear
once, above projects; opening a chat clears its unread mark. Press F2 on a
focused project or chat to rename it. Enter saves and Escape cancels.
Sidebar preferences are local to `desktop.ini`.

## Context and summaries

Select the meter next to the model picker. **Next turn** estimates the completed
chat history (including any summary), plus the last system prompt and tool
schemas. Draft text is added at send time. **Last request** shows one model
round, not the sum of all calls in the chat. Expand the tools and Skills rows
to see their names. MCP counts the two bridge schemas when enabled, not every
remote tool. The local estimate excludes image pixels. Provider input usage,
when available, is shown separately.

Window detection is automatic. The desktop reads the selected provider's model
catalog asynchronously on startup and on connection changes, reusing it when
switching models. This is a metadata request, not a chat. Automatic startup
requests exclude remote plaintext HTTP; the explicit model picker can still
load its catalog. **Auto · provider** uses the advertised window; **Auto · input
limit** uses a conservative input-only ceiling. When metadata is unavailable,
known exact IDs use a built-in specification (e.g. `deepseek-v4-pro`: 1,048,576).
Unknown models use a clearly marked 128K reference, not a hard cap. Local Ollama
models do not inherit cloud limits based on their names.

If an analysis model is configured the shared budget uses the smaller limit,
using the reference for an unknown peer. The output reserve is one eighth of
that window, capped at 8,192 and any lower advertised output limit. Detected
or overridden windows reject over-budget requests instead of silently truncating
instructions. A running request keeps its original budget. To override the window,
open **Auto-compact at**, enter a token count and save. **Restore automatic**
clears the override when saved. Settings are stored per endpoint and model in
`desktop.ini`.

**Auto** checks before a new send at 90% of the available input budget. Choose
a lower threshold for earlier summaries, or **Manual** for no automatic calls.
**Compact session** uses the current chat model without tools, in chunks if
needed. These extra calls can incur charges. It keeps the newest completed pair
verbatim and replaces older pairs only in model history. There must be at least
two unsummarized pairs. Stopping, a provider failure, or a summary that does not
save space leaves history and the draft intact; no queued send goes through.
The current summary, its boundary, time, savings and count are saved alongside
the original searchable transcript. Editing inside the covered prefix clears
the summary. Summaries carry no permissions. Active tool and approval exchanges
are never compacted.

## Configure the desktop Host

Open **Menu → File → Preferences → Settings → Models**. Choose **New** to save a named
provider, model and optional endpoint. The first connection is selected by default;
use the checkmark to change it. Deleting the selected connection does not select a
replacement. A legacy single profile is imported on read and upgraded on the next
save. **Test connection** explicitly requests the provider’s model list, not a chat;
some services allow chat but do not expose this endpoint. Settings are saved
atomically to `AppDataLocation/provider.json` and take effect immediately when idle, or after the active run finishes. On Windows, enter a key
in the masked API Key field (protected with user-scoped DPAPI) or opt into the
indicated environment variable. Saved keys are never displayed again. Changing
provider or endpoint requires a new key. Leave Require API Key unchecked for
an unauthenticated local gateway. After entering or pasting a key, pause for half a second to load the catalog
without leaving the key field. OpenAI-compatible URLs may include `/v1`,
`/v1/models` or `/v1/chat/completions`. Use Refresh for environment credentials. Manual model IDs are
supported even if the catalog is unavailable. The optional analysis model takes
over only after tool results in the current turn; otherwise chat uses the chat model. The model editor accepts HTTP and HTTPS without embedded credentials, queries or fragments.
Prefer HTTPS: remote HTTP transmits the key and conversation in plaintext and cannot use environment credentials.

Switching models or providers keeps the chat and draft. Switching alone sends no
chat messages. The next send includes completed question/answer pairs from this
chat, including older turns from other providers, without an extra prompt. Use
**+** to start without history. Pending runs require their original Host.

Setting any of `WUWE_RUNTIME_PROVIDER`, `WUWE_RUNTIME_MODEL` or `WUWE_RUNTIME_BASE_URL`
selects a complete environment override, never a merge with disk. Unset all three to
edit the saved settings again. For an override, set `WUWE_RUNTIME_PROVIDER`
(case-sensitive Wuwe registry ID) and `WUWE_RUNTIME_MODEL`
before startup. For example, with an already running local Ollama instance:

```powershell
$env:WUWE_RUNTIME_PROVIDER = 'Ollama'
$env:WUWE_RUNTIME_MODEL = '<installed model name>'
.\build-runtime\runtime\Debug\wuwe-runtime.exe
```

Ollama defaults to localhost:11434. Override `WUWE_RUNTIME_BASE_URL` only for Ollama
or OpenAICompatible. The latter requires an explicit base URL and `WUWE_RUNTIME_API_KEY`
for that endpoint. Other hosted providers use the first key variable in the Wuwe registry
for the selected provider, not a fallback key from a different provider. Use only trusted
endpoints. Missing configuration does not trigger automatic provider selection.

Default utility tools are `utc_time`, `sha256_text` and `local_time`. Sharing the computer's
local time and zone requires approval once per invocation. Denial ends the run.
Click the approval card or use Tab to focus it. **Ctrl+Enter** (**⌘+Enter** on macOS)
approves once or resumes an already approved run. **Esc** denies only a pending
request. Plain Enter, repeated key presses from holding a key, and shortcuts outside
the card do not approve a request.
Outside a project, file access, shell commands and other workspace operations are not registered.
Streaming text is a transient preview; only completed user/assistant pairs are sent
as history within a conversation. Only dispatched steering text augments the user
prompt. Public interaction prompts and their structured responses accompany the
historical assistant answer, not the user prompt. Legacy display-only replies and
tool status labels are not model inputs.

## Working with the agent

- **Follow a task plan.** For [multi-stage work](#live-task-plans), expand the
  checklist above the tool activity to see what is done and what remains.
- **Answer a question.** A form replaces the composer while the task waits.
  Select one or more choices or type an answer. A recommendation is never
  preselected. After restart, reopen the same chat with its original Host to
  recover the pending form. Unsubmitted field edits are not stored. If the reply
  exceeds the model-visible tool result budget, shorten it in the same form.
- **Review a proposal.** Confirm, request changes, or decline. None of these
  actions grants tool permissions. Skip or decline returns control to the model;
  **Stop task** cancels instead. A requested draft review also goes to the model.
- **Add an instruction.** While the model works, enter text and press Enter or
  choose **Add instruction**. This does not interrupt a running tool. Check the
  delivery label; **Use as draft** recovers an unsent instruction without replay.
- **Give feedback.** Rate a completed answer, record a correction or state a
  preference. This is stored locally, not submitted to the model. **Use correction**
  puts the correction in a draft for you to review and send. Editing feedback
  and using a correction read the latest rating from the original Host. If someone
  else changes it while you edit, compare the saved value with your draft before
  explicitly replacing it. Chat files and SQLite run records contain private
  text; protect both. Deleting the chat does not erase the separate run ledger.

The desktop registers `ask_user_question`, `request_confirmation` and
`request_feedback`. These names are reserved: a conflicting extension or service
prevents that Host from being created. See the [Host contract](../docs/agent-host-protocol.md#human-input-and-feedback)
and [steering semantics](../docs/runtime-steering.md) for custom integrations.

Embedded C++ clients use the same three virtual methods on `backend` and
`host_backend`. These are synchronous calls on a controller worker, not UI-thread
callbacks. Optional operations default to `host_error_code::unavailable`.

| Write | Receipt | Authoritative read |
| --- | --- | --- |
| `submitInput` | `host_result<input_receipt>` (admission, including duplicate IDs) | `poll` → `inputs.dispatched` |
| `submitResponse` | `host_result<run_submission>` (committed claim) | `poll` → current status and form |
| `submitFeedback` | `host_result<run_submission>` (rating revision) | `readFeedback` → latest rating |

A receipt is not a `run_snapshot`. Its sequence is not a journal cursor and its
status may already be stale. The desktop refreshes after a write, including an
ambiguous failure, without automatically resubmitting. Custom backends using the
preview `steer`, `respond` or `feedback` overrides should migrate to the methods
above and return typed Host errors, not synthetic snapshots. Rebuild C++ consumers.
The existing `submit`, `decide`, `cancel` and `poll` callbacks are unchanged.

## Optional services

Open **Menu → File → Preferences → Settings**. Service settings are local plaintext
metadata (`knowledge.json` and `mcp.json`), separate from chat history.
Use HTTPS or loopback HTTP. Never put secrets in URLs, commands or arguments.

- **Knowledge**: save an OpenAI-compatible embedding base URL and model. If a
  key is required, set `WUWE_RUNTIME_EMBEDDING_API_KEY` before launching.
  Confirming a test sends a short sample, not your documents, and may cost money.
  Choose **Import document** and confirm to send text to that endpoint. UTF-8
  TXT/Markdown is read locally. PDF, DOCX, PPTX and XLSX require an external
  Tika server and upload the original there first. Limit: 8 MiB binary input,
  256 KiB extracted text. Each import snapshots the document; changed versions
  coexist. **Clear index** removes the local index for the saved embedding URL
  and model, not original files, other indexes, conversations or run records.
- **MCP**: choose Streamable HTTP or STDIO. For STDIO, enter arguments separately,
  an optional absolute working directory and environment variable names to
  forward (not values). New and edited entries are disabled. Only enable trusted
  servers. STDIO runs **without a sandbox** with your account permissions.
  Enabling shares the server name with the model but does not start a process.

Start a **new chat** after importing or changing enabled servers. Use a model
with tool support. Ask it to search imported documents (`knowledge_search`),
or to discover (`mcp_list_tools`) and call (`mcp_call_tool`) an enabled tool.
Review each request before approval: searches send the query to the embedding
service and matching passages to the model; MCP sends arguments to the server
and returns its results to the model. Treat server output as untrusted. Each
MCP operation uses a fresh session. Do not retry an interrupted external action
without checking its effects first. Pending runs require their original tool scope.
The index and run database contain private data.

## Run a command from a reply

Click **Run in terminal** (▷) next to **Copy** to review the exact command, interpreter
and working folder. Confirm once per launch, even in Auto. The terminal starts in the
connected project, or in your home directory in a non-project chat. Reconnect a
disconnected project first. The button is unavailable while a turn is running.

Only completed assistant replies with explicitly tagged, closed, single-line shell
fences qualify (up to 4096 UTF-16 code units). Plain text, multiline scripts and
snippets containing control or formatting characters stay copy-only. On Windows use
`powershell`/`ps1` (Windows PowerShell), `pwsh` (PowerShell 7), `cmd`/`bat`/`batch`
(Command Prompt), or `bash`/`sh`/`shell` (Git for Windows). Install optional shells
under their standard Program Files paths. On Linux the launcher uses
`x-terminal-emulator` or `xterm` with Bash, sh, zsh or PowerShell. Other platforms
retain Copy. Wuwe Desktop never substitutes a different shell for a missing one.

The new window is interactive: use it for input, output and Ctrl+C. This is **not**
an Agent tool call. Wuwe Desktop does not capture the output, send it to the model or
stop the terminal when you change chats. Commands run **without a sandbox** with
your account privileges, local PATH and profile directories. Only run commands you
understand. The desktop does not forward its complete environment or saved provider keys.

## Workspaces and general tools

Use **Choose project** below the prompt to select a folder or pick a project
from the sidebar list. This composer action asks for confirmation, unlike **+**
next to a saved project. An unused regular chat takes on the new workspace
directly. Changing projects from an existing
conversation starts a separate chat with the unsent prompt and draft images,
not the message history. **New chat without a project** keeps the draft too.
The folder tooltip shows the full path. Click **Local** to inspect the connection
or disconnect. **Disconnect** persists for that chat across restarts and model
changes until you choose **Reconnect**.

Opening or reconnecting a project remembers its canonical folder and filesystem
identity in the chat record. Startup opens only the active chat; switching chats
or models restores eligible connections on demand. Previously saved Manual chats
can share trust for the same folder after its first confirmation. Old Auto chats,
legacy catalogs and pending runs without their own trust record still need explicit
confirmation. No trust is inferred from a folder name or saved permission mode.
A missing or replaced folder stays offline; a pending task requires its original
folder and Host. Reconnection does not submit a new prompt or grant an approval.

New project chats start in **Manual**. The shield below the prompt is the only
permission selector; opening a folder does not approve any edits or commands.
Manual and Auto expose the same tools and use the same Host and store. Switching
only changes the approval policy for the next run; the choice is saved per chat.
History, drafts and attachments stay in place. Each run keeps its policy through
approval and resume. Switching is disabled while a run is active or awaiting recovery.

Confirm **Reconnect in Manual** to migrate an older project chat in place. Cancelling
keeps it disconnected. An unfinished run first uses its exact original tool scope,
model and credentials; only subsequent turns use the unified catalog. Existing SDK
callers that explicitly select a restricted catalog retain that restriction.

- **Manual** asks before each file edit or command.
- **Auto** approves the built-in project edits (`write_file`, `replace_text`,
  `create_directory`) and local commands (`run_shell`, `run_process`, and configured
  `run_python_snippet`) without prompting per call. External services and extensions
  do not inherit this permission. Selecting **Auto** or **Manual** in the menu
  switches modes immediately, without a second prompt. Trusted Auto chats reconnect
  in Auto after restart. Explicitly reconnecting a disconnected or older Auto chat
  still requires confirmation. An older run
  that allowed only automatic edits still asks before running a command.

Use Auto only with trusted models and projects. The file tools reject Auto edits under
`.git`, but **commands are not sandboxed**: they can modify Git metadata, change files
outside the project and access the network with your account permissions. Command
output is sent to the model.

### Live task plans

In ordinary and project chats, a tool-capable model can start a checklist for
multi-stage work with `update_plan`. No separate classification request is made:
the model decides whether a plan is useful. For example, ask it to inspect a
project, implement a change and verify it, showing a live plan. `/plan` produces
only a proposal: its tool scope is empty, including in Auto. Explicitly tool-restricted
Skills do not acquire the planning tool. An existing extension named `update_plan`
keeps its own meaning; a suspended built-in plan cannot resume into a collision.

The desktop tracks 2–8 ordered steps, one active at a time. Each `update_plan`
must occupy its own round. A mixed batch is rejected before any call is authorized
or executed. A step can span multiple ordinary tool rounds. After a failed operation,
`complete` is rejected until a successful operation or a change of plan. The private
ledger distinguishes a model report without tools (`reported`) from a completion
associated with the last successful operation of this step (`tool_result` and
`evidence_call_id`). This does not independently verify that the operation proves
the user's acceptance criteria. The model can revise the unfinished portion, skip
an unnecessary step or retry a blocked one by revising it. Progress is separate
from the tool timeline.
The Host nudges a premature answer once per unchanged active step, with a bounded
continuation budget. A final reply, timeout or cancellation never checks off
unfinished work. Approval, user questions and steering use the same run.

The session saves only the public goal, titles and statuses. The Host reconstructs
progress from committed tool outcomes when resuming an approval or user question.
Restarting during an ordinary action does not replay it. Plan updates consume
regular tool rounds; ordinary chats with an active plan can use up to 32 rounds.
Only a running step can extend a single window. A finished, blocked or failed
plan can still receive a final tools-disabled summary. A reminder's deduplication
key survives both approval and question suspensions and stays out of model history.

C++ Hosts opt in explicitly (the positional constructor remains source-compatible):

```cpp
wuwe::runtime::agent_host_options options{
  .max_tool_rounds = 4,
  .max_tool_round_windows = 1,
  .planning = {.enabled = true, .max_corrections = 8},
};
wuwe::runtime::agent_host_service host(options, client, tools, approvals, store);
```

`wuwe::agent::planning::task_progress` is the Qt-free linear state machine. It
can be used without a Host, independently of the SDK's DAG-based `plan_runner`.
Call `start`, `finish` or `revise` and inspect `current()` (one-based) and
`running()`. `restore` validates a resolved prefix, at most one current step and
a pending tail. The step count and reminder budget are independent.

A successful update produces a `plan_updated` Host event. Replace the current
run's checklist with `event.data` rather than appending rows. For example:

```json
{
  "goal": "Verify the change",
  "steps": [
    {"title": "Create the report", "status": "completed"},
    {"title": "Read the report back", "status": "running"}
  ]
}
```

Only the current, 1-based step can advance. `plan_update_rejected` leaves the
previous snapshot intact. `pending`, `running`, `completed`, `skipped`, `blocked`
and `failed` describe steps, not the overall run. Render a running step as waiting
while the run is suspended, and as unfinished if the run ends without recording
a result. Neither the event nor the checklist grants permission to invoke tools.

### Tool round limits

Project chats use up to eight windows of four tool rounds, independent of whether
external services are configured. One round can contain several calls. At a window
boundary, four consecutive failed calls or the overall limit trigger one last model
request with tools disabled. It asks for the available evidence and limitations;
the extra proposed calls are not executed. Approval and restart do not reset the
round counter. SDK Hosts default to a single strict window unless explicitly configured.

With Git on PATH, the desktop reads the branch of the connected worktree in
the background and refreshes it when HEAD changes or the window regains focus.
Detached HEAD shows a short commit ID; non-repositories and disconnected chats
show no branch. Click the label to copy its full value or open **Switch branch**.
Search local branches, then click a name or use the arrow keys and Enter. The current
branch has a check mark. Choosing another branch appends an editable request to the
composer. It does not submit, fetch or run Git checkout. Send the request to ask the
agent to switch under the chat's normal permissions. Browsing stays local.
In Manual and Auto the model can request `git_branches` with no arguments. It
returns the local branch count and up to 256 names, marking truncated lists.
Remote-tracking refs and tags are excluded. No shell, checkout or fetch is involved.

Each workspace is scoped to the canonical directory. Both modes expose `read_file`, `file_info`, `list_directory`, `glob_files`, `search_text`,
`write_file`, `replace_text` and `create_directory`. New writes cannot silently overwrite an existing file, and edits require the revision
returned by a prior read. Workspace paths are root-scoped and reject absolute paths,
parent traversal, Windows device names, symlinks, junctions and hard-linked files.
The application data directory cannot overlap the workspace.

**Manual** and **Auto** additionally expose `run_process`, `run_shell`
and, when `WUWE_RUNTIME_PYTHON` names an approved interpreter, `run_python_snippet`.
`run_process` executables are allowlisted with `WUWE_RUNTIME_PROGRAMS` (a conservative
platform fallback is used when it is unset). This list does not restrict commands
inside the shell or Python. The desktop adds the installation directories of Git and
CMake found outside the project to its minimal child PATH, without inheriting the
parent environment. On Windows, child processes also receive the system temporary
directory for build tools. `cmd.exe` does not implicitly search the working
directory; use an explicit relative path for project scripts. Pending commands
remain bound to the original environment policy. Execution output and exit
metadata are recorded in the run journal.

### Local command environment

Git uses its normal user configuration, including URL-specific proxy rules and
credential helpers. The desktop passes existing profile directories (`HOME`,
`XDG_CONFIG_HOME` and, on Windows, `USERPROFILE`, `APPDATA`, `LOCALAPPDATA`), not
arbitrary parent variables, Git overrides or API keys. Programs may access your
on-disk profile with your account permissions. Git terminal prompts are disabled.

Child processes receive standard `http_proxy`, `https_proxy`, `all_proxy` and
`no_proxy` settings (lowercase or uppercase input). Without an explicit endpoint
or `all_proxy`, Windows static proxy settings supply the missing protocol. Loopback
addresses bypass the proxy. Common Windows bypass rules such as `*.example.org`
and `192.168.*` become domain and CIDR entries for compatible clients. PAC/WPAD,
`<local>` for arbitrary single-label hosts and proxy URLs containing credentials
are not translated. A Git-only proxy is not applied to unrelated applications.
Reconnect the project after changing the route; restart Wuwe Desktop after changing its
parent environment. Pending runs require matching profile paths, child proxy
variables and timeout cap. Wuwe Desktop does not snapshot the contents of Git's
configuration files. Git reads them when it runs.

Default command timeouts are two minutes for ordinary work, five for recognized
network tools and fifteen for builds. Explicit `timeout_ms` takes precedence up to
the host cap (30 minutes by default; set `WUWE_RUNTIME_MAX_COMMAND_SECONDS` to
1–7200 before launching). Stop cancels the running process tree. A timeout is not
a rollback: inspect local and remote state before retrying an operation.

## Skills

Open **Settings → Skills → Manage skills**. In chat, type `/` to browse Skills
and shortcuts. Filter by command or name, or open **All Skills** or **All commands**.
Hover or use ↑/↓ to see a Skill’s description. Tab or Enter inserts the selected
Skill without sending. Esc goes back or dismisses the menu. Model, permission
and project shortcuts open the existing selectors without changing settings.
For example `/review check the changes` applies the skill to this turn only.
Desktop bundles 34 Skills: `/review`, `/read`, `/debug`, `/design`, `/plan`,
`/write`, `/skill-creator` and [27 engineering Skills](../docs/skills/catalog.md)
for C++, CMake, Python, Git and general engineering. Their Markdown entries and
references are compiled into the application. Find them under **Built-in** even
in an empty chat. No project checkout, Python or separate installation is needed.
Built-ins are enabled by default for explicit commands. Model choice remains a
separate per-version opt-in; existing project grants do not transfer.

The Wuwe repository adds `/wuwe-cpp-concurrency` and `/wuwe-cmake-package` for
its own historical regression cases. They are not distributed as built-ins.
Maintain the engineering entries with [the converter](../docs/skills/migration-decisions.md)
and rebuild after changing `runtime/skills/`. Only embedded resources and packages
explicitly trusted by the application can supply system instructions.

Filter by source, category and search text together. **All engineering Skills**
selects the 27 bundled engineering commands, including local overrides, not the
other built-ins or project commands. **Allow matched** and
**Revoke matched** show the exact commands before changing the eligible versions
in one operation. Disabled and restricted entries are never enabled by a batch.
If a version changes or the 32-Skill limit would be exceeded, nothing is applied.

Choose **Customize** on a built-in to edit it locally without changing its slash
command or tool policy. Saved overrides use user-level instructions, not system
trust. Saving and **Restore default** clear the model grant. Restore removes
local versions, not snapshots used by suspended runs. To create a different
command instead, use **Copy**. Personal and customized Skills retain version history.

The file selector switches between `SKILL.md`, on-demand `references/*.md` and
always-included `templates/*.md`. Add, rename or delete files in the draft, then
save the whole version. For a new personal Skill clear `none` in Tools before
adding references. **Export folder** creates a new command directory, never
replaces an existing one. Import its `SKILL.md` to edit the files again. Project
and installed packages remain read-only in the library; copy to edit locally.

**New** creates a personal skill without calling a model. **Describe a skill**,
`/skill-creator <description>` and requests such as `帮我创建一个周报 Skill` use the
selected model to generate an editable draft from your description. A preview
sends the sample and instructions to the selected model. Neither operation
includes chat history, uses tools or publishes anything.
Save explicitly; select a previous version and save again to restore it as a new
version. Removal drops the index and history, not snapshots pinned by old runs.

**Allow the model to choose this version** is a separate opt-in in Manage skills.
Enable a reviewed Skill first. For example, allow `cpp-concurrency`, then ask
“Why does the pool hang during shutdown?” without a slash command. Ordinary chats
share only the allowed commands and short descriptions up front. The model may
skip them, or call `activate_skill` with a command to load its workflow. For
on-demand references it then calls `read_skill_reference` with both `command`
and `path`. Multiple Skills can be selected without mixing their files. The
context details list selected Skills. Each selection/read uses normal tool rounds
and grants no extra permissions. A tight budget can omit the directory or whole
results. Use an explicit command to guarantee selection.

This requires tool support. The catalog accepts up to 32 standalone Markdown
Skills with normal chat permissions. `/plan`, `/skill-creator`, tool-restricted
Skills, SDK directory packages and extensions are not offered. Project grants
are workspace-specific. Disabling a Skill clears its grant. Approval is tied to
its exact revision; a suspended run retains its own verified snapshots. Explicit
commands and personal keyword matches take precedence over model choice.

Personal auto-match is opt-in. List specific comma-separated phrases (at least
two characters). The longest case-insensitive substring wins; ties between
skills do not activate. Explicit commands take precedence. Automatic matches
leave the original message unchanged.

Try importing [weekly-report.md](examples/weekly-report.md), check **Auto-match**
and save. Enter `生成周报：已完成登录模块，支付模块还在联调。` to use it.

Import/export a UTF-8 `.md` file or place `SKILL.md` in
`<AppDataLocation>/skills/personal/<command>/` (installed) or
`<project>/.wuwe/skills/<command>/` (connected project only). Select Refresh,
review the instructions and enable that version. Folder or reference edits
invalidate the previous confirmation. Use a short lowercase ASCII folder name.
Example, with optional single-line headers (not general YAML):

```markdown
---
name: Weekly report
command: weekly-report
description: Group notes by project and identify blockers
keywords: weekly report, 周报
tools: none
---
Separate completed work, blockers and next steps. Do not invent dates.
```

`tools: none` disables tools; an empty or omitted list uses normal chat permissions
except for `/plan`, which always has an empty tool scope, including older snapshots.
A comma-separated tool list restricts invocation to the declared tools, subject
to normal policy and approvals. Small `references/*.md` and `templates/*.md`
files are included in the reviewed instructions (16 per directory, 64 KiB total).
By default they are also sent inline. Folder Skills with no `tools` restriction
can set `references: on-demand` in the header. Link the available files in the
body and tell the model to call `read_skill_reference` with a listed `path`
(e.g. `references/usage-requirements.md`). The model initially sees the body,
templates and the reader schema, not the reference contents. Each read uses the
normal tool-round budget. It can only access this run's reviewed snapshot, never
live project paths. Newest requested files take priority. Duplicate files and
whole files that no longer fit are marked `Omitted`; no rule is cut in half.
This mode requires tool support and cannot be combined with `/plan`, `tools: none`
or an allowlist. Refresh and approve the new revision before use. A flat export
includes the full reviewed text and does not enable on-demand mode.
Scripts are never executed by the loader. Markdown export is a flattened copy,
not a distribution format for dependencies. To ship a versioned [SDK package](../docs/skills.md),
put the complete `skill.json` directory under one of those roots or register it in
`extension_context::skills()`. The optional manifest metadata keys `command` and
`keywords` use the same syntax. Use `runtime` as the knowledge source and require
`knowledge_search` for the configured desktop corpus. Required tools must be registered
by the host; for example a calculation skill can require an extension's exact tool
version. Only enabled dependencies are resolved. A conflicting local command gets
a source prefix, never priority over the bundled command.

A run pins verified package snapshots and the activation fingerprint. Approval
recovery fails closed if the pinned bytes cannot be verified. The provider-facing
request receives skill text; the session and run metadata store no instruction body.
Treat the application data directory, including snapshots, as private.

## Extension API

Wuwe Desktop is extensible without modifying its controller or desktop shell. An extension
implements `runtime_extension`, declares a stable manifest, and registers its tools
through `extension_context::tools()`. The context exposes only the application-data
location, the selected workspace and the explicit execution flag; credentials and
continuation tokens are not part of the extension API.

Extensions may also contribute agent profiles, namespaced commands and QML panel
metadata. Profiles and panels carry their originating extension ID. Extension IDs
must be unique, command IDs are namespaced as `<extension>.<command>`, and the
registry digest is included in the Host identity so changing the active extension
catalog cannot resume a run under a different tool scope.

Applications may additionally expose extension panel metadata to QML through the
`extensionPanels` model. The generic shell only displays namespaced panel actions and
keeps the selected panel identity; the extension owns the actual QML component and
must explicitly register trusted QML resources with its host application.

Extension manifests declare workspace read/write, execution and network permissions.
Untrusted extensions are forced to read-only, non-execution, non-network mode. Each
extension receives a separate `AppDataLocation/extensions/<extension-id>` directory;
domain data must stay there or in an application-owned directory selected by the host.
The host does not dynamically load arbitrary binaries or execute untrusted extension
code.

Skill packages use Wuwe's bounded, digest-verified directory loader and registry.
Hosts may load an extension's declared `skill_root` with an explicit trust level;
loaded resources remain immutable and untrusted by default unless the extension is
application-trusted. Skill loading never puts resource contents into application logs or
session JSON.

Wuwe Desktop's built-in shell currently exposes panel metadata and a guarded Loader; a
consumer may replace that shell area with a registered QML component after validating
its resource URI. Panel loading failures are presentation-only and do not affect the
Agent Host or durable runs.

Domain products such as ReArk should register their extension at application startup,
keep domain data under their own data boundary, and use Runtime's generic session,
run and approval surfaces. The host does not dynamically load arbitrary binaries or
execute untrusted extension code; applications choose and register trusted extension
objects explicitly.

## ReArk as a Runtime consumer

Build with `WUWE_ENABLE_INSTALL=ON` and `WUWE_BUILD_RUNTIME=ON`. Build the full
installable configuration (including dependency install artifacts), then install to
an isolated prefix. Consumers need Qt Core/Concurrent and the same SQLite dependency
and compiler configuration. When switching prefixes, use a fresh build tree or reset
cached dependency paths. Add the SDK installation prefix (not its `lib` directory)
and the Qt prefix to `CMAKE_PREFIX_PATH`. The Runtime package finds Qt and Wuwe:

```cmake
find_package(wuwe-runtime 1.0 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE wuwe::wuwe_runtime_core)
```

The original entry point is also supported:

```cmake
find_package(Qt6 6.5 REQUIRED COMPONENTS Core Concurrent)
find_package(wuwe 1.0 CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE wuwe::wuwe_runtime_core)
```

To test relocation, move the installation and configure `runtime/tests/consumer`
against the new prefix in two fresh build directories. Use the default for
`wuwe-runtime` and `-DWUWE_CONSUMER_USE_MAIN_PACKAGE=ON` for `wuwe`. Build and run
CTest in each directory without setting either package's `_DIR` variable.

Use the client constructor for a standard tool loop, or supply an `agent_host_service::executor`
and a run store for an application-owned reasoning policy. The Host schedules the executor
once per accepted run. It owns start, cancellation, revision checks and the terminal write.
The executor must honor the stop token and join its work before returning. Keep domain
approvals and retry decisions inside that one executor; do not start a second provider loop.
Only publish UI-safe data through the event sink. Approval prompts are live interactions,
not resumable continuations in this mode.

Send `cancel_run` for an active worker to the Host that started or resumed it.
A different Host returns `unavailable` rather than marking live work cancelled
without signalling the executor. Once a worker suspends and exits, its lease is
released without polling the original Host. A peer can then claim the suspended
run with the current revision. Desktop Stop refreshes on revision conflicts only,
with at most three cancellation attempts for the same run.

`list_events` returns a per-Host presentation cursor, **not** a durable run revision.
Drain pages in order. `assistant_message` is a final snapshot, not another delta.
The Host retains up to 32 terminal journals shared between status-only consumers and
fully drained runs. A status lookup alone does not rebuild historical journals. Active,
suspended and partially read journals are not eviction candidates. Once subscribed,
read through the terminal page to release the cursor. After eviction, start at cursor zero
to rebuild the durable events; transient event numbers are not stable across rebuilds.
Transient previews and product events are not written to the run store. After reopening,
call `get_run` before replaying from cursor zero; restore committed results only, never
repeat an interrupted execution. ReArk keeps its rich history and plan checkpoints in its
own database and mirrors public conversation messages to Runtime sessions.

One application instance owns the data directory. Sessions are atomically replaced JSON
files in `AppDataLocation/sessions`; the framework stores runs in separate SQLite files
scoped to provider, model and endpoint. The database contains sensitive conversation,
tool and continuation state in plaintext. Protect it as private application data. Removing
a session does not purge the separate run database.

The desktop saves a new or edited turn before contacting the Host. If a later session write
fails, **Retry save** writes only the local snapshot, never a second model or tool request.
Save before switching chats. **Retry read** polls the existing run without resubmitting
it. A confirmed cancellation remains cancelled even if the final event read fails.
`controller::status()` tracks the run, not local UI failures. Read `operationError` for
workspace or session errors. `session_manager::remove()` rejects any target with an
active run ID, including inactive chats and cancelled runs awaiting their final events.
Timeline state and timestamps belong to each turn; older
messages without these fields remain readable without inventing dates or outcomes.

On restart the desktop replays durable results, not transient deltas. Pending approvals
can be decided again from the UI; already approved but unclaimed continuations require
an explicit Resume. An interrupted in-flight run is closed without automatically repeating
external operations. A pending run requires the original provider, model and credentials.
Changing an environment API key selects a different run database, even for the same
endpoint. Restore the original key before reopening the chat to resume. Older pending
runs that did not distinguish environment keys from anonymous access cannot be safely
resumed after upgrading. Completed chat history is unaffected.

The command environment tests use a temporary Git profile and loopback proxy by
default. `wuwe_runtime_environment_tests --live-github` explicitly contacts the
public GitHub homepage and queries `git/git.git` HEAD using the workspace shell.
`wuwe_runtime_workspace_tests --long-command` runs a 16-second local Python
fixture to check that the old 15-second limit is gone.

The desktop regression test uses a temporary directory, a loopback Ollama protocol fixture,
the production HTTP client, a child process and offscreen QML. It needs no model or keys.
For an explicit live two-turn check, configure a provider as above and run
`wuwe_runtime_desktop_tests.exe --live`. This sends two synthetic prompts to the selected
provider and may incur charges. It never loads your saved sessions.
