"""Bounded plugin discovery, optionally using the original pinned Vibe scanner code."""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import stat
import sys
import time
import types

UPSTREAM_BLOB = "60195ff63b32099e09edc211829c67d315c56153"
UPSTREAM_COMMIT = "841d3734e814a3958d7c9deb8a2a767cca1c567d"
FORMATS = {".vst3": "vst3", ".dll": "vst2-candidate", ".vst": "vst2_mac", ".component": "au"}

def load_vibe(source: Path):
    """Explicit opt-in only. Execute exact audited upstream bytes, never arbitrary code."""
    with source.open("rb") as f:
        raw = f.read(65537)
    digest = hashlib.sha1(b"blob " + str(len(raw)).encode() + b"\0" + raw).hexdigest()
    if len(raw) > 65536 or digest != UPSTREAM_BLOB:
        raise ValueError("Vibe scanner source hash mismatch")
    name = "_skell_pinned_vibe_scanner"
    module = types.ModuleType(name)
    module.__file__ = str(source)
    old = sys.modules.get(name)
    sys.modules[name] = module
    try:
        exec(compile(raw, str(source), "exec"), module.__dict__)
        return module.VSTScanner({"scan_paths": []})
    finally:
        if old is None:
            sys.modules.pop(name, None)
        else:
            sys.modules[name] = old

def is_link(info):
    return stat.S_ISLNK(info.st_mode) or bool(getattr(info, "st_file_attributes", 0) & 0x400)

def scan(roots, *, vibe=None, max_entries=200000, max_seconds=15, max_depth=24):
    if not 1 <= max_entries <= 200000 or not 0 < max_seconds <= 60 or not 0 <= max_depth <= 40:
        raise ValueError("Invalid scan budget")
    if not 1 <= len(roots) <= 32:
        raise ValueError("One to 32 explicit roots required")
    items, errors, seen, dirs = [], [], set(), set()
    stack = [(Path(p).absolute(), 0) for p in roots]
    entries = 0
    deadline = time.monotonic() + max_seconds
    truncated = False
    while stack:
        if entries >= max_entries or time.monotonic() >= deadline:
            truncated = True
            break
        path, depth = stack.pop()
        entries += 1
        try:
            info = path.lstat()
            if is_link(info):
                continue
            directory = stat.S_ISDIR(info.st_mode)
            regular = stat.S_ISREG(info.st_mode)
            suffix = path.suffix.lower()
            plugin = suffix in FORMATS and (regular or directory and suffix != ".dll")
            if plugin:
                key = os.path.normcase(str(path))
                if key in seen:
                    continue
                seen.add(key)
                record = {"name": path.stem, "path": str(path), "format": FORMATS[suffix],
                          "bundle": directory, "status": "discovery-only", "available": False,
                          "verified": False, "capabilities": [], "parameters": []}
                if vibe is not None and suffix in (".dll", ".vst", ".vst3"):
                    # Actual original code for metadata only. Do NOT call upstream's
                    # unbounded recursive scanner or trust its filename guesses.
                    original = vibe._create_plugin_info(path)
                    record["upstream"] = {"name": original.name, "format": original.format,
                                          "reportedManufacturer": original.manufacturer,
                                          "reportedInstrument": original.is_instrument,
                                          "source": UPSTREAM_COMMIT}
                items.append(record)
                if len(items) >= 20000:
                    truncated = True
                    break
                continue
            if directory:
                # Distinct directory identity handles overlapping roots.
                key = (info.st_dev, info.st_ino) if info.st_ino else os.path.normcase(str(path))
                if key in dirs:
                    continue
                dirs.add(key)
                if depth >= max_depth:
                    truncated = True
                    continue
                with os.scandir(path) as children:
                    for child in children:
                        if entries + len(stack) >= max_entries or time.monotonic() >= deadline:
                            truncated = True
                            break
                        stack.append((Path(child.path), depth + 1))
        except OSError as exc:
            if len(errors) < 100:
                errors.append({"path": str(path), "error": type(exc).__name__})
    items.sort(key=lambda x: (x["name"].casefold(), x["path"]))
    return {"schema": "skell.discovery.scan.v1", "items": items, "errors": errors,
            "visited": entries, "truncated": truncated, "loadedBinaries": 0}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("roots", nargs="+", type=Path)
    parser.add_argument("--vibe-source", type=Path, help="Explicit pinned upstream scanner.py")
    parser.add_argument("--max-seconds", type=float, default=15)
    parser.add_argument("--max-entries", type=int, default=200000)
    args = parser.parse_args()
    vibe = load_vibe(args.vibe_source) if args.vibe_source else None
    print(json.dumps(scan(args.roots, vibe=vibe, max_seconds=args.max_seconds,
                          max_entries=args.max_entries), ensure_ascii=False, indent=2))

if __name__ == "__main__":
    main()
