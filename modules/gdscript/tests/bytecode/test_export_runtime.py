#!/usr/bin/env python3
"""Verify ordinary desktop Debug/Release exports with matching templates."""

import argparse
import json
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


def read_pack(path):
    """Read only the unencrypted standalone PCK directory used by this fixture."""
    data = path.read_bytes()
    magic, version, _major, _minor, _patch, flags = struct.unpack_from("<6I", data)
    assert magic == 0x43504447 and version in (3, 4) and not flags & 1
    file_base, directory = struct.unpack_from("<QQ", data, 24)
    count = struct.unpack_from("<I", data, directory)[0]
    position = directory + 4
    files = {}
    for _ in range(count):
        length = struct.unpack_from("<I", data, position)[0]
        position += 4
        name = data[position : position + length].rstrip(b"\0").decode()
        position += length
        offset, size = struct.unpack_from("<QQ", data, position)
        entry_flags = struct.unpack_from("<I", data, position + 32)[0]
        assert not entry_flags
        position += 36
        assert file_base + offset + size <= len(data)
        files[name.removeprefix("res://")] = data[file_base + offset : file_base + offset + size]
    return files


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("editor", type=Path)
    parser.add_argument("--debug-template", type=Path)
    parser.add_argument("--release-template", type=Path)
    parser.add_argument("--architecture", choices=("x86_64", "x86_32", "arm64"), default="x86_64")
    parser.add_argument("--platform", choices=("windows", "linux"), default="windows")
    parser.add_argument("--wsl-distribution", help="Run a Linux export in this WSL distribution from a Windows host.")
    parser.add_argument("--log-directory", type=Path, required=True)
    args = parser.parse_args()
    assert args.debug_template or args.release_template, "Select at least one target profile."
    assert not args.wsl_distribution or (sys.platform == "win32" and args.platform == "linux")
    editor = str(args.editor.resolve())
    args.log_directory.mkdir(parents=True, exist_ok=True)
    process_options = {"creationflags": subprocess.CREATE_NO_WINDOW} if sys.platform == "win32" else {}

    def run(label, command, *, exit_codes=(0,), expected_error=None):
        result = subprocess.run(command, capture_output=True, text=True, timeout=120, **process_options)
        log = result.stdout + result.stderr
        (args.log_directory / f"{label}.log").write_text(log, encoding="utf-8")
        assert result.returncode in exit_codes, (label, result.returncode, log[-6000:])
        if expected_error is None:
            assert not any(marker in log for marker in ["ERROR:", "WARNING:", "SCRIPT ERROR:"]), (label, log[-6000:])
        else:
            assert expected_error in log, (label, log[-6000:])
        return log

    with tempfile.TemporaryDirectory(prefix="godot-compiled-export-") as temporary:
        root = Path(temporary)
        override = root / "override.cfg"
        project = root / "project"
        shutil.copytree(Path(__file__).parent / "export_runtime", project, ignore=shutil.ignore_patterns(".godot"))
        preset = project / "export_presets.cfg"
        base_preset = preset.read_text(encoding="utf-8")
        base_preset = base_preset.replace(
            'binary_format/architecture="x86_64"', f'binary_format/architecture="{args.architecture}"'
        )
        preset_name = "Windows Compiled" if args.platform == "windows" else "Linux Compiled"
        if args.platform == "linux":
            base_preset = base_preset.replace('platform="Windows Desktop"', 'platform="Linux"').replace(
                "Windows Compiled", preset_name
            )
            base_preset = base_preset.replace("codesign/enable=false\n", "").replace(
                "application/modify_resources=false\n", ""
            )
        template_options = ""
        for profile, template in [("debug", args.debug_template), ("release", args.release_template)]:
            if template:
                template_options += f"\ncustom_template/{profile}={json.dumps(template.resolve().as_posix())}\n"
        preset.write_text(base_preset + template_options, encoding="utf-8")
        with (project / "project.godot").open("a", encoding="utf-8") as file:
            file.write("\n[debug]\ngdscript/compiled_load_profile=true\n")
        run("import", [editor, "--headless", "--path", str(project), "--editor", "--import"])
        for label, flags in [("source", []), ("source-right-first", ["--right-first"])]:
            source = run(label, [editor, "--headless", "--path", str(project), "--", "--verify-source", *flags])
            assert "SOURCE_EXPORT_CHECK []" in source, source
        source_loop = run(
            "source-loop",
            [editor, "--headless", "--path", str(project), "--main-loop", "CompiledExportLoop"],
            expected_error="Identifier not found: Startup",
        )
        assert "CUSTOM_LOOP [true, false, true, false, true]" in source_loop
        source_override = project / "override.cfg"
        missing_global = '[autoload]\nStartup="res://startup.gd"\n'
        source_override.write_text(missing_global, encoding="utf-8")
        source_missing = run(
            "source-missing-global",
            [
                editor,
                "--headless",
                "--path",
                str(project),
                "--quit-after",
                "2",
                "--",
                "--verify-source",
                "--verify-loader",
            ],
            expected_error='Identifier "Startup" not declared',
        )
        assert "INDEPENDENT_LOADER_READY" in source_missing and "SOURCE_EXPORT_CHECK" not in source_missing
        source_override.unlink()
        for profile, template in [("debug", args.debug_template), ("release", args.release_template)]:
            if not template:
                continue
            for compression in (0, 1):
                preset.write_text(
                    (base_preset + template_options).replace(
                        "script/compiled_compression=1", f"script/compiled_compression={compression}"
                    ),
                    encoding="utf-8",
                )
                stem = f"{profile}-{compression}"
                extension = "exe" if args.platform == "windows" else args.architecture
                executable = root / f"{stem}.{extension}"
                run(
                    stem + "-export",
                    [
                        editor,
                        "--headless",
                        "--path",
                        str(project),
                        f"--export-{profile}",
                        preset_name,
                        str(executable),
                    ],
                )
                files = read_pack(executable.with_suffix(".pck"))
                assert not any(name.endswith((".gd", ".gdc")) for name in files), list(files)
                manifest = json.loads(files[".godot/compiled/gdscript.manifest.json"])
                assert manifest["debug"] == (profile == "debug")
                assert manifest["compression"] == ("zstd" if compression else "none")
                assert len(manifest["script_paths"]) == 18, manifest
                for source in ("main", "peer", "data", "startup", "loader", "deferred"):
                    assert b"gdscript.gdbc" in files[f"{source}.gd.remap"]
                if args.wsl_distribution:
                    runner = ["wsl", "-d", args.wsl_distribution, "--exec"]
                    linux_path = subprocess.check_output(
                        runner + ["wslpath", "-a", executable.as_posix()], text=True, timeout=15, **process_options
                    ).strip()
                    command = runner + [linux_path]
                else:
                    command = [str(executable)]
                expected = {"compiled": True, "failures": [], "architecture": args.architecture}
                for extra in (False, True):
                    flags = ["--headless", "--quit-after", "10", "--", "--verify"]
                    label = stem + "-run"
                    if extra:
                        # Register an extra singleton before Startup to change the target slot.
                        override.write_text('[autoload]\nLocalScene="*res://startup.tscn"\n', encoding="utf-8")
                        flags.extend(["--extra-singleton", "--right-first"])
                        label += "-extra"
                    log = run(label, command + flags)
                    report = next(
                        json.loads(line.split(" ", 1)[1])
                        for line in log.splitlines()
                        if line.startswith("COMPILED_EXPORT_RESULT ")
                    )
                    assert report == expected, report
                    override.unlink(missing_ok=True)
                    profiles = [
                        json.loads(line.split(" ", 1)[1])
                        for line in log.splitlines()
                        if line.startswith("GDSCRIPT_BYTECODE_LOAD ")
                    ]
                    if profile == "debug":
                        assert profiles and all(
                            item["succeeded"] and item["source_pipeline_entries"] == 0 for item in profiles
                        )
                    else:
                        assert not profiles
                override.write_text('[application]\nrun/main_loop_type="CompiledExportLoop"\n', encoding="utf-8")
                loop = run(stem + "-loop", command + ["--headless"], expected_error="Unknown GDScript global 'Startup'")
                assert "CUSTOM_LOOP [true, false, true, false, true]" in loop
                override.unlink()
                print(
                    f"PASS {args.platform} {args.architecture} {profile}, "
                    f"compression={manifest['compression']}, source-free runtime"
                )
        # Keep the node but remove its global name. Another singleton can occupy the old slot.
        override.write_text(missing_global, encoding="utf-8")
        log = run(
            "missing-global",
            command + ["--headless", "--quit-after", "2", "--", "--verify", "--verify-loader"],
            exit_codes=(0,),
            expected_error="Unknown GDScript global 'Startup'",
        )
        assert "INDEPENDENT_LOADER_READY" in log and "COMPILED_EXPORT_RESULT" not in log
        override.unlink()
        print("PASS missing autoload global is rejected")
        preset.write_text(
            (base_preset + template_options).replace('exclude_filter=""', 'exclude_filter="peer.gd"'),
            encoding="utf-8",
        )
        run(
            "missing-dependency",
            [
                editor,
                "--headless",
                "--path",
                str(project),
                "--export-pack",
                preset_name,
                str(root / "invalid.pck"),
            ],
            exit_codes=(1,),
            expected_error="absent from the export selection",
        )
        print("PASS missing selected dependency is rejected")


if __name__ == "__main__":
    main()
