#!/usr/bin/env python3
"""MCP + HTTP sidecar for HermesBridge Workbench plugin."""

import asyncio
import json
import os
import threading
from pathlib import Path
from typing import Any

from http.server import BaseHTTPRequestHandler, HTTPServer

from mcp.server import Server
from mcp.server.stdio import stdio_server
from mcp.types import TextContent, Tool

DEFAULT_CONTEXT_PATH = Path("~/Documents/My Games/ArmaReforger/profile/HermesBridge/context.json").expanduser()


def load_context(path: Path = DEFAULT_CONTEXT_PATH) -> dict[str, Any]:
    if not path.exists():
        return {"timestamp": "", "project": "", "resources": []}
    try:
        with open(path, "r", encoding="utf-8") as f:
            return json.load(f)
    except Exception as exc:
        return {"timestamp": "", "project": "", "resources": [], "error": str(exc)}


class NotifyHandler(BaseHTTPRequestHandler):
    def do_POST(self):
        if self.path != "/notify":
            self.send_error(404)
            return
        length = int(self.headers.get("Content-Length", 0))
        body = self.rfile.read(length).decode("utf-8")
        try:
            data = json.loads(body)
            print(f"[notify] project={data.get('project')} timestamp={data.get('timestamp')}")
        except Exception as exc:
            print(f"[notify] bad payload: {exc}")
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.end_headers()
        self.wfile.write(b'{"ok":true}')

    def log_message(self, format, *args):
        pass  # suppress default stderr logging


def start_http_server(host: str = "127.0.0.1", port: int = 8765):
    server = HTTPServer((host, port), NotifyHandler)
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    return server


app = Server("reforger-workbench-mcp")


@app.list_tools()
async def list_tools() -> list[Tool]:
    return [
        Tool(
            name="get_workbench_context",
            description="Return the most recent HermesBridge context dumped from Enfusion Workbench.",
            inputSchema={"type": "object", "properties": {}},
        ),
        Tool(
            name="get_selected_resource_paths",
            description="Return the paths/names of resources selected in Workbench Resource Browser or Script Editor.",
            inputSchema={"type": "object", "properties": {}},
        ),
        Tool(
            name="get_resource_content",
            description="Return the full text content of a dumped resource by path or index.",
            inputSchema={
                "type": "object",
                "properties": {
                    "path": {"type": "string", "description": "Resource path"},
                    "index": {"type": "integer", "description": "Zero-based index in the resources array"},
                },
            },
        ),
        Tool(
            name="get_current_project",
            description="Return the current Workbench project/game project file.",
            inputSchema={"type": "object", "properties": {}},
        ),
    ]


@app.call_tool()
async def call_tool(name: str, arguments: dict[str, Any]) -> list[TextContent]:
    ctx = load_context()
    resources = ctx.get("resources", [])

    if name == "get_workbench_context":
        return [TextContent(type="text", text=json.dumps(ctx, indent=2, ensure_ascii=False))]

    if name == "get_selected_resource_paths":
        paths = [r.get("path", r.get("name", "unknown")) for r in resources]
        return [TextContent(type="text", text=json.dumps(paths, indent=2, ensure_ascii=False))]

    if name == "get_resource_content":
        path = arguments.get("path")
        index = arguments.get("index")
        for idx, r in enumerate(resources):
            if path and r.get("path") == path:
                return [TextContent(type="text", text=r.get("content", ""))]
            if index is not None and idx == index:
                return [TextContent(type="text", text=r.get("content", ""))]
        return [TextContent(type="text", text=f"Resource not found: path={path}, index={index}")]

    if name == "get_current_project":
        return [TextContent(type="text", text=ctx.get("project", ""))]

    return [TextContent(type="text", text=f"Unknown tool: {name}")]


async def main() -> None:
    http_port = int(os.environ.get("HERMES_BRIDGE_HTTP_PORT", "8765"))
    start_http_server(port=http_port)
    async with stdio_server() as (read_stream, write_stream):
        await app.run(
            read_stream,
            write_stream,
            app.create_initialization_options(),
        )


if __name__ == "__main__":
    asyncio.run(main())
