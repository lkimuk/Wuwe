# Wuwe Desktop for Windows x64

Extract the entire ZIP to a new directory and open `bin/wuwe-runtime.exe`.
Do not run it from the ZIP or mix DLLs from different versions. No Qt SDK,
Python, model server or API key is needed to open the application.

1. Open **Menu → File → Preferences → Settings → Models → New** and name the connection.
   For an existing local Ollama server, select Ollama,
   enter an installed model name and leave the base URL blank (localhost:11434).
   The application does not download models or start a server.
2. Enter an API key in the masked field (protected by Windows for your account)
   or select the indicated environment variable. Disable Require API Key for an
   unauthenticated local gateway. Prefer HTTPS. Remote HTTP sends keys and chat in plaintext and requires direct key entry for authentication.
   Select a chat model from the catalog or type its ID. An optional analysis
   model handles follow-up requests after tool results. Never put keys in URLs.
3. Save. The first profile is selected automatically. Use the checkmark to switch.
   Changes apply without restarting. The next send shares previous questions and
   answers with the selected provider without another prompt and may cost money.
   Use **+** to start without history.
   If model editing is disabled, check for WUWE_RUNTIME_PROVIDER, WUWE_RUNTIME_MODEL
   or WUWE_RUNTIME_BASE_URL in the launch environment. These override the file
   as one profile.

Chat starts without file access. Open only folders you trust. Project chats start
in **Manual**: edits and commands require your approval. Commands are **not sandboxed**
and can access other folders or the network. Inspect the actual arguments before
approving. Once you confirm a project, its Manual chats reconnect on startup or
when selected. Old projects need one initial confirmation. **Local → Disconnect**
keeps that chat offline across restarts until you reconnect it. **+** starts a new
Manual chat. A replaced folder requires fresh confirmation.
Confirm **Reconnect in Manual** to upgrade an older chat without losing its history.
Both modes offer the same tools.
Select **Auto** from the shield below the prompt to let the model edit files and run
local commands without asking each time. The switch takes effect immediately, with
no second prompt. Select **Manual** to switch back. Only use Auto with trusted
projects and models: commands can change files outside the project and send data
over the network. Command output goes to the model. Confirmed Auto chats reconnect
in Auto. Old Auto chats and manually disconnected Auto chats require explicit
confirmation. Pending tasks keep their original policy.
The choice is saved per chat. Both modes can list local Git branches without a shell.

Git uses your user profile and global Git settings. Command-line tools get standard
proxy variables or the Windows static proxy, not an unrestricted copy of the parent
environment. Reconnect after changing the system proxy. Automatic proxy scripts
and authenticated proxy URLs are not converted to environment variables. Commands
default to 2 minutes, network tools to 5 minutes and builds to 15 minutes. Use Stop
to cancel. Check the remote state after a timeout before trying a push again.

## Skills

Open **Settings → Skills → Manage skills** and select **Built-in**. The 27
engineering Skills (C++, CMake, Python, Git and general engineering) work without
a project or extra downloads. Try `/cpp-review Review this code` or allow a
Skill via **Allow the model to choose this version** to use it in ordinary chat.
Filter by source and category, then use **Allow matched** or **Revoke matched**
to review a batch. **Customize** saves a local version under the same command.
Use the file selector to edit its instructions and references. **Restore default**
removes local versions. Recheck model access after any change.
Type `/` in chat to filter by name or command. Hover or use ↑/↓ for a description,
then press Tab or Enter to insert a Skill, e.g. `/review check the current changes`.
**All commands** lists the available app shortcuts. Esc goes back or closes the menu.
Import a Markdown file or describe a new skill with `/skill-creator` to generate
a draft without including chat history. Save explicitly to publish it locally.
Project skills live under `.wuwe/skills/<command>/SKILL.md`. Review their text
and tools before enabling them. The selected model receives the active instructions.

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

## Upgrade, recovery and removal

Close all instances first. Back up `%APPDATA%\wuwe-runtime` as a unit, including
SQLite sidecars. It contains private plaintext data. Never upload the data directory
with a bug report. Extract upgrades alongside the old version, not over it. To roll
back, close the app and use the prior binary with its matching backup. Remove the
extracted folder to uninstall. Personal data is kept separately until you remove it.
Deleting a chat does not purge the run database. To reset a damaged profile, move
`provider.json` aside while the app is closed. Do not delete run files to resolve
an approval. Restore the original provider, model and credentials to inspect pending work.
For a pending project task, also restore the command environment (including the
proxy and timeout cap), then reconnect the project.

For offline diagnostics, run `bin\wuwe-runtime.exe --version` or
`bin\wuwe-runtime.exe --smoke-test` from a terminal. A zero exit code means the
check passed, not that the model is reachable. If startup fails, verify the ZIP
checksum, extract again, check folder permissions and close other instances.
