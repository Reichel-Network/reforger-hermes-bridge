# Reforger Hermes Bridge

Integrates Hermes Agent into the Enfusion Workbench for Arma Reforger by exporting the current Workbench context (selected resources, active script file/line, full text content) to a local MCP server that Hermes can query.

## Why this approach

Many Reforger assets live inside PAKs / other mods and are only readable through Workbench's resource API. The Workbench plugin reads those resources directly via `FileIO.OpenFile()` on the `ResourceName` path and dumps them to a local context file. A tiny Python MCP sidecar serves that context to Hermes.

## Components

- `scripts/HermesBridge.c` — Workbench plugin (Enforce Script)
- `sidecar/` — Python MCP + HTTP server (`mcp` SDK stdio transport + small notify listener)
- `addon.gproj` — minimal project file

## Workbench plugin features

Hotkey: `Ctrl+Shift+H`

Dumps to: `$profile:HermesBridge/context.json` (default `C:\Users\<you>\Documents\My Games\ArmaReforger\profile\HermesBridge\context.json`)

Captured data:
- Resource Browser selection
- Active Script Editor file, absolute path, current line
- Full text content of selected files (if enabled)
- Current game project file
- UTC timestamp

Settings (Plugins -> Settings):
- `DumpContent` — read full file text
- `DumpResourceBrowser` / `DumpScriptEditor` — choose sources
- `PythonPath` — absolute path to Python executable for sidecar notifier
- `LaunchSidecar` — POST a notify event to the sidecar after dump
- `SidecarUrl` — default `http://localhost:8765`

## Install

### 1. Workbench plugin

1. Copy or symlink this mod folder into your Workbench addons directory (or add as a project dependency).
2. Add it as an addon to the project you are modding.
3. Restart Workbench / reload plugins with `Ctrl+Shift+R`.

### 2. Sidecar

```bash
cd sidecar
python -m pip install -e .
```

Or run directly:

```bash
cd sidecar
python -m reforger_workbench_mcp.server
```

### 3. Hermes config

Add to `~/.hermes/config.yaml`:

```yaml
mcp_servers:
  reforger_workbench:
    command: "python"
    args: ["-m", "reforger_workbench_mcp.server"]
```

If the sidecar is installed via `pip install -e .`, use:

```yaml
mcp_servers:
  reforger_workbench:
    command: "reforger-workbench-mcp"
```

The sidecar also listens for push notifications from the Workbench plugin on `http://localhost:8765/notify`. You can change the port with the `HERMES_BRIDGE_HTTP_PORT` environment variable. The default URL matches the plugin's `SidecarUrl` setting.

## Use

1. In Workbench, select a resource or open a script.
2. Press `Ctrl+Shift+H` (or run the plugin from Plugins menu).
3. In Hermes, ask anything about the selected resource. Hermes will call `mcp_reforger_workbench_get_workbench_context` or `mcp_reforger_workbench_get_resource_content`.

Example prompts:
- "Explain the selected prefab and any component conflicts."
- "Why does this script throw null derefs?"
- "Compare the selected vehicle prefab against the base game one."

## Known limits

- Workbench plugins can only write under `$profile` / `$save`. The sidecar reads from that location.
- Large binary files (`xob`, `layer`) are intentionally skipped.
- Plugin launches the sidecar notifier with `Workbench.RunProcess`; the MCP server itself must already be running and connected to Hermes. The notify endpoint just confirms the dump reached the sidecar.
- The GUID in `addon.gproj` must be unique. The one provided is randomly generated; if you publish to Workshop or run alongside another copy, generate a fresh one.
