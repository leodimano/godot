#!/usr/bin/env python3
"""Run isolated export-worker checks with a fully built editor."""

import argparse
import hashlib
import json
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


def read_script_loads(image):
    """Inspect the worker's GDBI tables. Only decode atoms used in load records."""
    magic, version, nodes, atoms, edges, root = struct.unpack_from("<4s5I", image)
    assert (magic, version) == (b"GDBI", 3)
    edges_start = 24 + nodes * 12
    cursor = edges_start + (edges + atoms) * 4
    values = []
    for _ in range(atoms):
        length, kind = struct.unpack_from("<II", image, cursor)
        value = None
        if kind in (4, 21):  # String, StringName.
            size = struct.unpack_from("<I", image, cursor + 8)[0]
            value = image[cursor + 12 : cursor + 12 + size].decode()
        elif kind == 2:  # Script indices fit in a 32-bit integer.
            value = struct.unpack_from("<i", image, cursor + 8)[0]
        values.append(value)
        cursor += length + 4

    def read(index, keys=None):
        kind, offset, count = struct.unpack_from("<3I", image, 24 + index * 12)
        if kind == 0:
            return values[offset]
        pos = edges_start + offset * 4
        if kind == 28:  # Array.
            return [read(child, keys) for child in struct.unpack_from(f"<{count}I", image, pos)]
        assert kind == 27  # Dictionary.
        result = {}
        for key, child in struct.iter_unpack("<II", image[pos : pos + 8 * count]):
            name = read(key)
            if keys is None or name in keys:
                result[name] = read(child, {"path", "loads"} if name == "scripts" else None)
        return result

    return read(root, {"scripts"})["scripts"]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("editor", type=Path)
    args = parser.parse_args()
    process_options = {"creationflags": subprocess.CREATE_NO_WINDOW} if sys.platform == "win32" else {}
    with tempfile.TemporaryDirectory(prefix="godot-export-compiler-") as temporary:
        output = Path(temporary)
        project = output / "project"
        shutil.copytree(Path(__file__).parent / "export_compiler", project, ignore=shutil.ignore_patterns(".godot"))
        subject = project / "subject.gd"
        autoload_hash = hashlib.sha256((project / "autoload.gd").read_bytes()).hexdigest()
        for debug, case in [
            (True, "valid"),
            (False, "valid"),
            (True, "changed source"),
            (True, "scene autoload"),
            (True, "local autoload"),
        ]:
            scene_scripts = {}
            if case == "scene autoload":
                scene_scripts["SceneStartup"] = "res://autoload.gd"
                with (project / "project.godot").open("a", encoding="utf-8") as file:
                    file.write('\n[autoload]\nSceneStartup="*res://startup.tscn"\n')
                with subject.open("a", encoding="utf-8") as file:
                    file.write(
                        "\nstatic func scene_answer() -> int:\n\tvar answer := SceneStartup.item_count()\n\treturn answer\n"
                    )
            if case == "local autoload":
                with (project / "project.godot").open("a", encoding="utf-8") as file:
                    file.write('\n[autoload]\nLocalOnly="res://autoload.gd"\n')
                subject.write_text("extends Node\nfunc get_local():\n\treturn LocalOnly\n", encoding="utf-8")
            source_hash = hashlib.sha256(subject.read_bytes()).hexdigest()
            bundle = output / "scripts.gdbc"
            response = output / "response.json"
            request = output / "request.json"
            bundle.unlink(missing_ok=True)
            response.unlink(missing_ok=True)
            request.write_text(
                json.dumps({
                    "scene_scripts": scene_scripts,
                    "sources": {
                        "res://autoload.gd": autoload_hash,
                        "res://subject.gd": "invalid" if case == "changed source" else source_hash,
                    },
                    "bundle": str(bundle),
                    "response": str(response),
                    "debug": debug,
                }),
                encoding="utf-8",
            )
            command = [
                str(args.editor.resolve()),
                "--headless",
                "--path",
                str(project),
                "--main-loop",
                "GDScriptExportCompiler",
                "--",
                "--gdscript-compile-only",
                "--gdscript-export-request",
                str(request),
            ]
            if not debug:
                command.append("--gdscript-target-release")
            result = subprocess.run(command, capture_output=True, text=True, timeout=60, **process_options)
            log = result.stdout + result.stderr
            report = json.loads(response.read_text(encoding="utf-8"))
            assert report["debug"] == debug, report
            assert report["compiler_mode"] == "isolated_native_main_loop", report
            if case == "local autoload":
                assert result.returncode != 0 and report["error"] != 0 and not bundle.exists(), (report, log)
                assert 'Identifier "LocalOnly" not declared' in log, log
                print("PASS a non-singleton autoload has no global name")
                continue
            assert not any(marker in log for marker in ["ERROR:", "WARNING:", "SCRIPT ERROR:"]), log
            if case in ("valid", "scene autoload"):
                assert result.returncode == 0 and report["error"] == 0, (report, log)
                assert report["script_paths"] == ["res://autoload.gd", "res://subject.gd"], report
                assert report["source_pipeline_entries"] > 0, report
                scripts = read_script_loads(bundle.read_bytes())
                paths = [script["path"] for script in scripts]
                owner = paths.index("res://subject.gd")
                dependency = paths.index("res://autoload.gd")
                assert scripts[owner]["loads"] == [
                    [owner, dependency],
                    {"kind": "resource", "path": "res://marker.tres", "class": "Resource"},
                ], scripts
            else:
                assert result.returncode != 0 and report["error"] != 0, report
                assert "differs from export input" in report["failure"], report
                assert not bundle.exists()
            print(f"PASS debug={debug} {case}")


if __name__ == "__main__":
    main()
