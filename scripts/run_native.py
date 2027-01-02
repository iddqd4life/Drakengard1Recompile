"""Bounded diagnostic native launch for the exact verified Europe ELF."""
from local_fingerprints import expected
from native_menu_asset_bootstrap import prepare_local_menu_assets
from build_paths import executable_command
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from intake import ROOT, fingerprint


MAX_RUN_SECONDS = 24 * 60 * 60
MAX_ENGINE_CALL_TRACE_EVENTS = 1_048_576
NATIVE_SAVE_SYSTEM_BYTES = 128
NATIVE_SAVE_SLOT_BYTES = 1296


def _require_hard_native_runner(root):
    build = root / "build" / "native-hard"
    cache = build / "CMakeCache.txt"
    executable = build / "ps2xRuntime" / "ps2EntryRunner.exe"
    if cache.is_symlink() or not cache.is_file():
        raise ValueError(f"Strict native build cache is missing: {cache}")
    values = {}
    for line in cache.read_text(encoding="utf-8", errors="replace").splitlines():
        for key in ("DRAKENGARD_NATIVE_MODEL", "DRAKENGARD_HARD_NATIVE_GRAPHICS"):
            prefix = f"{key}:BOOL="
            if line.startswith(prefix):
                values[key] = line[len(prefix):]
    if values.get("DRAKENGARD_NATIVE_MODEL") != "ON":
        raise ValueError("Strict native build refused: DRAKENGARD_NATIVE_MODEL is not ON")
    if values.get("DRAKENGARD_HARD_NATIVE_GRAPHICS") != "ON":
        raise ValueError(
            "Strict native build refused: DRAKENGARD_HARD_NATIVE_GRAPHICS is not ON"
        )
    if executable.is_symlink() or not executable.is_file():
        raise ValueError(f"Strict native runner is missing: {executable}")
    required_binary_markers = (
        b"hard-native-legacy-gpu-forbidden",
        b"DRAKENGARD_HARD_NATIVE_REQUIRE_NO_GS_PRIMITIVE",
        b"raster_compiled=0 transport_retired=0",
    )
    pending = b""
    found = set()
    with executable.open("rb") as binary:
        while chunk := binary.read(1024 * 1024):
            data = pending + chunk
            for marker in required_binary_markers:
                if marker not in found and marker in data:
                    found.add(marker)
            if len(found) == len(required_binary_markers):
                break
            pending = data[-max(map(len, required_binary_markers)):]
    for marker in required_binary_markers:
        if marker not in found:
            raise ValueError(
                f"Strict native runner marker missing from {executable.name}: "
                f"{marker.decode('ascii')}"
            )
    return executable


def bounded_integer(value, *, minimum, maximum, option):
    try:
        parsed = int(value)
    except ValueError as error:
        raise argparse.ArgumentTypeError(f"{option} must be an integer") from error
    if not minimum <= parsed <= maximum:
        raise argparse.ArgumentTypeError(
            f"{option} must be between {minimum} and {maximum}"
        )
    return parsed


def _copy_exclusive(source, destination):
    with source.open("rb") as input_file, destination.open("xb") as output_file:
        shutil.copyfileobj(input_file, output_file)


def _write_gamepad_config(source, destination):
    lines = source.read_text(encoding="utf-8").splitlines(keepends=True)
    in_input = False
    active_lines = []
    for index, line in enumerate(lines):
        stripped = line.strip()
        if stripped.startswith("[") and stripped.endswith("]"):
            in_input = stripped == "[Input]"
            continue
        if in_input and stripped.partition("=")[0].strip() == "active":
            active_lines.append(index)
    if len(active_lines) != 1:
        raise ValueError(f"Cannot select physical gamepad in config: {source}")
    index = active_lines[0]
    ending = "\r\n" if lines[index].endswith("\r\n") else "\n"
    lines[index] = "active=default_gamepad" + ending
    with destination.open("x", encoding="utf-8", newline="") as output:
        output.writelines(lines)


def _prepare_physical_gamepad_config(run):
    source_config = ROOT / "config" / "Drakengard.ini"
    source_bindings = ROOT / "config" / "Bindings.default_gamepad.ini"
    if not source_config.is_file() or source_config.is_symlink():
        raise ValueError("Missing safe source config for physical gamepad profile")

    config_dir = run / "config"
    config_dir.mkdir(exist_ok=False)
    _write_gamepad_config(source_config, config_dir / "Drakengard.ini")
    if source_bindings.is_file() and not source_bindings.is_symlink():
        _copy_exclusive(source_bindings, config_dir / source_bindings.name)


def _copy_native_saves(source, destination, slot):
    if source.is_symlink() or not source.is_dir():
        raise ValueError(f"Native save copy source must be a real directory: {source}")
    source = source.resolve()
    slot_name = f"slot{slot:02d}.dat"
    slot_source = source / slot_name
    if slot_source.is_symlink() or not slot_source.is_file():
        raise ValueError(f"Native save copy is missing {slot_name}: {source}")
    if slot_source.stat().st_size != NATIVE_SAVE_SLOT_BYTES:
        raise ValueError(f"Native save copy has invalid size for {slot_name}")

    system_source = source / "system.dat"
    if system_source.is_symlink():
        raise ValueError("Native save copy refuses symlinked system.dat")
    if system_source.exists() and (
        not system_source.is_file() or system_source.stat().st_size != NATIVE_SAVE_SYSTEM_BYTES
    ):
        raise ValueError("Native save copy has invalid system.dat")

    destination.mkdir(parents=True, exist_ok=False)
    if system_source.is_file():
        _copy_exclusive(system_source, destination / "system.dat")
    _copy_exclusive(slot_source, destination / slot_name)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input-complete", action="store_true")
    parser.add_argument(
        "--native-only",
        action="store_true",
        help=(
            "require the separately built hard-native renderer and fail on any "
            "unretired legacy GS primitive; PS2/VU/GIF runtime state still executes"
        ),
    )
    parser.add_argument(
        "--seconds",
        type=lambda value: bounded_integer(
            value, minimum=1, maximum=MAX_RUN_SECONDS, option="--seconds"
        ),
        default=None,
        metavar="1..86400",
        help="finite run timeout in seconds (up to 24 hours)",
    )
    parser.add_argument(
        "--run", type=int, default=1,
        help="unique output/trace segment number (1..999); existing runs are refused",
    )
    parser.add_argument("--virtual-pad", action="store_true")
    parser.add_argument(
        "--physical-gamepad",
        action="store_true",
        help="poll the visible window's physical gamepad0 using a private per-run config",
    )
    parser.add_argument("--pad-control", action="store_true")
    parser.add_argument("--gs-metrics", action="store_true")
    parser.add_argument(
        "--prepare-local-menu-assets", action="store_true",
        help="authenticate and cache local PAL menu visual roots; opt in only to verified native title/loading source gates (strict failures remain)",
    )
    parser.add_argument(
        "--copy-native-saves-from",
        type=Path,
        metavar="SAVES_DIR",
        help="copy system.dat and the selected slot into this run's private saves directory",
    )
    parser.add_argument(
        "--save-slot",
        type=lambda value: bounded_integer(
            value, minimum=1, maximum=999, option="--save-slot"
        ),
        metavar="1..999",
        help="native slot to select; required with --copy-native-saves-from",
    )
    parser.add_argument(
        "--engine-call-trace",
        action="store_true",
        help="log selected native actor/terrain/HUD draw entries",
    )
    parser.add_argument(
        "--engine-call-trace-limit",
        type=lambda value: bounded_integer(
            value, minimum=1, maximum=MAX_ENGINE_CALL_TRACE_EVENTS,
            option="--engine-call-trace-limit",
        ),
        default=65536,
        metavar="1..1048576",
        help="maximum selected-call events for this run; a truncation marker is logged",
    )
    card = parser.add_mutually_exclusive_group()
    card.add_argument("--read-only-memory-card", type=Path)
    card.add_argument("--memory-card", type=Path)
    parser.add_argument("--disc", type=Path, default=ROOT / "game/DRAKENGARD_RUS.iso")
    args = parser.parse_args(argv)
    if not args.input_complete:
        parser.error("--input-complete is required")
    if not args.native_only:
        parser.error(
            "--native-only is required; refusing the legacy GS-rendering runner"
        )
    if not (args.virtual_pad or args.physical_gamepad):
        parser.error(
            "--native-only requires --virtual-pad for keyboard input or "
            "--physical-gamepad"
        )
    if args.copy_native_saves_from is not None and args.save_slot is None:
        parser.error("--copy-native-saves-from requires --save-slot")
    if args.physical_gamepad and args.seconds is None:
        parser.error("--physical-gamepad requires an explicit --seconds timeout")
    if args.seconds is None:
        args.seconds = 20
    if not 1 <= args.run <= 999:
        parser.error("run must be 1..999")
    if args.engine_call_trace_limit != 65536 and not args.engine_call_trace:
        parser.error("--engine-call-trace-limit requires --engine-call-trace")
    if args.pad_control and not args.virtual_pad:
        parser.error("Pad control requires --virtual-pad")
    if args.pad_control and args.physical_gamepad:
        parser.error("--physical-gamepad cannot be combined with --pad-control")
    if args.prepare_local_menu_assets and args.gs_metrics:
        parser.error("--prepare-local-menu-assets refuses legacy GS metrics")
    if args.engine_call_trace and args.memory_card is not None:
        parser.error("Engine-call tracing refuses a writable memory card")
    if (args.read_only_memory_card is not None or args.memory_card is not None) and not args.virtual_pad:
        parser.error("Memory card requires --virtual-pad")
    try:
        exe = _require_hard_native_runner(ROOT)
        elf = ROOT / "work/local_input/boot.elf"
        if fingerprint(elf)["sha256"] != expected("elf"):
            raise ValueError("Wrong boot ELF SHA-256")
        disc = args.disc.resolve()
        if not disc.is_file():
            raise ValueError("Missing completed ISO; pass --disc explicitly")
        executable = fingerprint(exe)
        run = ROOT / "work" / f"native-run-{args.run:03d}"
        menu_assets = None
        if args.prepare_local_menu_assets:
            if run.exists() or run.is_symlink():
                raise ValueError(f"Native run already exists: {run.name}")
            menu_assets = prepare_local_menu_assets(ROOT, disc, elf)
        run.mkdir(parents=True, exist_ok=False)
        if args.physical_gamepad:
            _prepare_physical_gamepad_config(run)
        save_dir = run / "saves"
        if args.copy_native_saves_from is not None:
            _copy_native_saves(args.copy_native_saves_from, save_dir, args.save_slot)
        result = {
            "elf_sha256": expected("elf"),
            "disc_expected_sha256": expected("iso"),
            "executable": executable,
            "native_only": True,
            "fail_closed_legacy_gs_primitive": True,
            "timeout_seconds": args.seconds,
            "timed_out": False,
            "virtual_pad_experiment": args.virtual_pad,
            "physical_gamepad": args.physical_gamepad,
            "pad_control_experiment": args.pad_control,
            "gs_metrics_experiment": args.gs_metrics,
            "engine_call_trace": args.engine_call_trace,
            "engine_call_trace_limit": (
                args.engine_call_trace_limit if args.engine_call_trace else None
            ),
            "read_only_memory_card": args.read_only_memory_card is not None,
            "writable_memory_card": args.memory_card is not None,
            "private_save_directory": str(save_dir),
            "copied_native_save": args.copy_native_saves_from is not None,
            "native_save_slot": args.save_slot,
            "native_save_copy_source": (
                str(args.copy_native_saves_from.resolve())
                if args.copy_native_saves_from is not None else None
            ),
        }
        command = executable_command(exe) + [str(elf), str(disc)]
        # Only the explicit asset mode gets a clean native-source profile.
        # Never inherit experimental GS/OT/blur readers or boot env switches.
        environment = os.environ.copy()
        if menu_assets is not None:
            environment = {k: v for k, v in environment.items()
                           if not k.upper().startswith("DRAKENGARD_")}
            result["local_menu_assets"] = {
                "roots": sorted(menu_assets),
                "cache": str(menu_assets[1075].parent),
                "iso_verified_by_bootstrap": True,
            }
        for key in ("DRAKENGARD_VIRTUAL_PAD", "DRAKENGARD_PAD_CONTROL",
                    "DRAKENGARD_GS_METRICS_OUTPUT", "DRAKENGARD_READ_ONLY_MEMORY_CARD",
                    "DRAKENGARD_MEMORY_CARD", "DRAKENGARD_NATIVE_ENGINE_CALL_TRACE",
                    "DRAKENGARD_NATIVE_ENGINE_CALL_TRACE_LIMIT",
                    "DRAKENGARD_NATIVE_SAVE_DIR", "DRAKENGARD_SAVE_DIR",
                    "DRAKENGARD_SAVES_DIR", "DRAKENGARD_SAVE_FILE",
                    "DRAKENGARD_SLOT_FILE", "DRAKENGARD_SAVE_SLOT",
                    "DRAKENGARD_NATIVE_SLOT", "DRAKENGARD_DIAGNOSTIC_HIDDEN",
                    "DRAKENGARD_NATIVE_AUTO_FIELD", "DRAKENGARD_CONFIG_ROOT",
                    "DRAKENGARD_NATIVE_RENDER_ONLY",
                    "DRAKENGARD_HARD_NATIVE_REQUIRE_NO_GS_PRIMITIVE"):
            environment.pop(key, None)
        environment["DRAKENGARD_NATIVE_SAVE_DIR"] = str(save_dir)
        environment["DRAKENGARD_NATIVE_RENDER_ONLY"] = "1"
        environment["DRAKENGARD_HARD_NATIVE_REQUIRE_NO_GS_PRIMITIVE"] = "1"
        if menu_assets is not None:
            # This narrowly scoped source profile is not a full native renderer
            # claim. An unported or mismatched source still terminates strictly.
            for key in (
                "DRAKENGARD_NATIVE_FIELD_RESOLVE_CUT",
                "DRAKENGARD_NATIVE_DISPLAY_CLEAR_CUT",
                "DRAKENGARD_NATIVE_LOADING_TEXT_DIRECT",
                "DRAKENGARD_NATIVE_TITLE_PREVIEW",
                "DRAKENGARD_NATIVE_TITLE_CARD_DIM_DIRECT",
            ):
                environment[key] = "1"
            environment["DRAKENGARD_NATIVE_FIELD_BOOT_ELF"] = str(elf)
            environment["DRAKENGARD_NATIVE_TITLE_PACK"] = str(menu_assets[1075])
        if args.save_slot is not None:
            environment["DRAKENGARD_NATIVE_SLOT"] = str(args.save_slot)
        if args.physical_gamepad:
            environment["DRAKENGARD_CONFIG_ROOT"] = str(run)
        if args.read_only_memory_card is not None:
            environment["DRAKENGARD_READ_ONLY_MEMORY_CARD"] = str(args.read_only_memory_card.resolve())
        if args.memory_card is not None:
            environment["DRAKENGARD_MEMORY_CARD"] = str(args.memory_card.resolve())
        if args.gs_metrics:
            environment["DRAKENGARD_GS_METRICS_OUTPUT"] = str(run / "gs-metrics.jsonl")
        if args.engine_call_trace:
            environment["DRAKENGARD_NATIVE_ENGINE_CALL_TRACE"] = "1"
            environment["DRAKENGARD_NATIVE_ENGINE_CALL_TRACE_LIMIT"] = str(
                args.engine_call_trace_limit
            )
            # Keep this diagnostic run from inheriting scene-capture triggers.
            for key in ("DRAKENGARD_NATIVE_GAME_RENDER_TRACE",
                        "DRAKENGARD_NATIVE_SCENE_CONTINUOUS",
                        "DRAKENGARD_NATIVE_SCENE_CAPTURE_TRIGGER"):
                environment.pop(key, None)
        if args.pad_control:
            control = run / "pad-control.txt"
            with control.open("x", encoding="ascii", newline="\n") as initial:
                initial.write("D1PAD1 0 FFFF 0\n")
            environment["DRAKENGARD_PAD_CONTROL"] = str(control)
        if args.virtual_pad or args.physical_gamepad:
            environment["DRAKENGARD_VIRTUAL_PAD"] = "1"
        with (run / "runtime.log").open("x", encoding="utf-8") as log:
            try:
                child = subprocess.run(command, cwd=run if menu_assets is not None else elf.parent, stdout=log,
                                       stderr=subprocess.STDOUT, timeout=args.seconds, env=environment)
                result["exit_code"] = child.returncode
            except subprocess.TimeoutExpired:
                result.update({"exit_code": None, "timed_out": True})
        result["disc_verified_by_native"] = "Verified Europe ISO SHA-256" in (run / "runtime.log").read_text(encoding="utf-8", errors="replace")
        (run / "result.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
        print(json.dumps(result, indent=2))
        return 124 if result["timed_out"] else result["exit_code"]
    except (OSError, ValueError) as error:
        print(f"Native launch refused: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
