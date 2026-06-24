#Requires -RunAsAdministrator
<#
.SYNOPSIS
    One-click install of the Reforger Hermes Bridge sidecar + Workbench plugin.
#>
param(
    [string]$InstallRoot = "$env:USERPROFILE\tools\reforger-hermes-bridge",
    [string]$RepoUrl = "https://github.com/Reichel-Network/reforger-hermes-bridge.git",
    [string]$HermesConfig = "$env:USERPROFILE\.hermes\config.yaml"
)

$ErrorActionPreference = "Stop"

function Ensure-Dir {
    param([string]$Path)
    if (-not (Test-Path $Path)) {
        New-Item -ItemType Directory -Path $Path -Force | Out-Null
    }
}

function Test-Command {
    param([string]$Name)
    return [bool](Get-Command $Name -ErrorAction SilentlyContinue)
}

function Write-Step {
    param([string]$Message)
    Write-Host "[+] $Message" -ForegroundColor Cyan
}

# 1. Clone or update repo
Ensure-Dir (Split-Path $InstallRoot -Parent)
if (Test-Path "$InstallRoot\.git") {
    Write-Step "Updating existing repo at $InstallRoot"
    Push-Location $InstallRoot
    git pull
    Pop-Location
} else {
    Write-Step "Cloning $RepoUrl to $InstallRoot"
    git clone $RepoUrl $InstallRoot
}

# 2. Ensure Python/uv
if (-not (Test-Command "uv")) {
    if (-not (Test-Command "python")) {
        throw "Neither uv nor python found. Install uv from https://github.com/astral-sh/uv or install Python 3.11+."
    }
    Write-Step "uv not found; using python -m venv + pip (slower)"
    $UsePython = $true
} else {
    $UsePython = $false
}

# 3. Install sidecar
$Sidecar = "$InstallRoot\sidecar"
Push-Location $Sidecar
if ($UsePython) {
    if (Test-Path ".venv") {
        Remove-Item -Recurse -Force ".venv"
    }
    python -m venv .venv
    .\.venv\Scripts\python -m pip install -e .
} else {
    uv venv
    uv pip install -e .
}
Pop-Location

# 4. Hermes config snippet
$SidecarExe = "$Sidecar\.venv\Scripts\python"
$Snippet = @"

mcp_servers:
  reforger_workbench:
    command: "$($SidecarExe -replace '\\', '/')"
    args: ["-m", "reforger_workbench_mcp.server"]
"@

if (Test-Path $HermesConfig) {
    $Config = Get-Content $HermesConfig -Raw
    if ($Config -match "reforger_workbench") {
        Write-Step "Hermes config already contains reforger_workbench entry"
    } else {
        Write-Step "Appending MCP server to $HermesConfig"
        Add-Content -Path $HermesConfig -Value $Snippet -Encoding UTF8
    }
} else {
    Write-Step "Creating $HermesConfig"
    $Snippet.Trim() | Out-File -FilePath $HermesConfig -Encoding UTF8
}

# 5. Workbench plugin path hint
$WorkbenchAddons = "$env:USERPROFILE\Documents\My Games\ArmaReforger\addons"
Write-Step "Workbench plugin source is at: $InstallRoot"
Write-Host "    Copy/symlink this folder into your Workbench addons dir and add HermesBridge as a project dependency." -ForegroundColor Yellow
Write-Host "    Typical addons dir: $WorkbenchAddons" -ForegroundColor DarkGray

# 6. Done
Write-Host "`nInstall complete. Restart Hermes and Workbench.`n" -ForegroundColor Green
Write-Host "Sidecar executable: $SidecarExe"
Write-Host "Hermes config:      $HermesConfig"
Write-Host "Workbench plugin:   $InstallRoot"
