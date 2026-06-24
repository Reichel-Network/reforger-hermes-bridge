#!/usr/bin/env python3
"""CLI to trigger / notify the HermesBridge MCP sidecar from the Workbench plugin."""

import json
import sys
from urllib.request import Request, urlopen


def notify(url: str, project: str, timestamp: str) -> None:
    payload = json.dumps({"project": project, "timestamp": timestamp}).encode("utf-8")
    req = Request(url, data=payload, headers={"Content-Type": "application/json"}, method="POST")
    try:
        with urlopen(req, timeout=5) as resp:
            print(resp.read().decode("utf-8"))
    except Exception as exc:
        print(f"notify failed: {exc}", file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("usage: client.py <url> [payload-json]", file=sys.stderr)
        sys.exit(1)
    url = sys.argv[1]
    if len(sys.argv) >= 3:
        data = json.loads(sys.argv[2])
    else:
        data = {}
    notify(url, data.get("project", ""), data.get("timestamp", ""))
