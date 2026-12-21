# Wuwe Runtime for Windows x64

Extract the entire ZIP to a new directory and open `bin/wuwe-runtime.exe`.
Do not run it from the ZIP or mix DLLs from different versions. No Qt SDK,
Python, model server or API key is needed to open the application.

1. Open **Settings**. For an existing local Ollama server, select Ollama,
   enter an installed model name and leave the base URL blank (localhost:11434).
   The application does not download models or start a server.
2. For hosted services, set the indicated key in your launch environment, not
   in the model name, URL or a file. OpenAICompatible requires a trusted base URL
   and WUWE_RUNTIME_API_KEY. Prefer HTTPS. Only loopback permits HTTP.
3. Save, quit and relaunch. Use **+** to start a fresh chat. Sending a message
   shares its conversation context with the selected provider and may cost money.
   If Settings is disabled, check for WUWE_RUNTIME_PROVIDER, WUWE_RUNTIME_MODEL
   or WUWE_RUNTIME_BASE_URL in the launch environment. These override the file
   as one profile. No provider is selected automatically.

Chat starts without file access. Open only folders you trust. Enabling commands
is optional and **not sandboxed**. Check each approval, especially commands that
can access other folders or the network. Reconnect workspaces explicitly after restart.

## Upgrade, recovery and removal

Close all instances first. Back up `%APPDATA%\wuwe-runtime` as a unit, including
SQLite sidecars. It contains private plaintext data. Never upload the data directory
with a bug report. Extract upgrades alongside the old version, not over it. To roll
back, close the app and use the prior binary with its matching backup. Remove the
extracted folder to uninstall. Personal data is kept separately until you remove it.
Deleting a chat does not purge the run database. To reset a damaged profile, move
`provider.json` aside while the app is closed. Do not delete run files to resolve
an approval. Restore the original provider and model to inspect pending work.

For offline diagnostics, run `bin\wuwe-runtime.exe --version` or
`bin\wuwe-runtime.exe --smoke-test` from a terminal. A zero exit code means the
check passed, not that the model is reachable. If startup fails, verify the ZIP
checksum, extract again, check folder permissions and close other instances.
