"""Conservative tracked/index publication gate; not a substitute for diff review."""
from pathlib import PurePosixPath
import hashlib
import subprocess
import sys

ROOT_FILES = {"README.md", "LICENSE", "AGENTS.md", "PROJECT_MAP.md", "ROADMAP.md",
              ".gitignore", ".gitattributes", "TEAM.md"}
EXACT_SOURCE_FILES = {".agents/skills/graphify/SKILL.md"}
EXACT_NATIVE_TOOL_DOCS = {
    "native/tools/native_field_replay/README.md",
    "native/tools/native_terrain/README.md",
}
EXACT_NATIVE_COMPONENT_READMES = {
    "native/field_gradient_gpu/README.md",
    "native/hud_pips_gpu/README.md",
    "native/render_commands/README.md",
}
EXACT_CONFIG_FILES = {"config/profile.json", "config/Drakengard.ini",
                      "config/Bindings.default_keyboard.ini", "config/Bindings.default_gamepad.ini"}
EXACT_NATIVE_FILES = {"native/config/DefaultConfigText.h.in"}
# Exact outputs reviewed for private paths and source scope. Hash pinning is
# required because graph.json exceeds the generic source size limit; changing
# any byte requires a fresh review and an explicit digest update here.
REVIEWED_GRAPHIFY_ARTIFACTS = {
    "graphify-out/.graphify_build.json":
        "5921178dee54815db9f3e0190c93ddbb86c1209248a6c08a85490d510f623e65",
    "graphify-out/.graphify_labels.json":
        "a44b74575298c8af4793c2af0ecb0d4a501fae55f7235577ea3cf4f3d3de8d24",
    "graphify-out/GRAPH_REPORT.md":
        "32bf58890811f4f0512c7d730b0248dad09c37862934258ce3401c6ea4fe0b05",
    "graphify-out/graph.json":
        "65a019e532fc1ecb35f2ca57bdc3d6f9682683320fc0c0cac62f4917cc86db5f",
}
# Explicitly requested and visually reviewed progress images.
REVIEWED_IMAGES = {
    "assets/screenshots/chapter-i-approach.png":
        "f6069394cc0dea021c5124a5682acbcef5e432ccdb4bb5424c87214f45cdd62b",
    "assets/screenshots/chapter-i-opening.png":
        "e6d224a82d5aa8612a3829a6b8f08f174ee46a02962340673fc53ff05c32118f",
    "assets/screenshots/chapter-i-battlefield.png":
        "4a392bc21f9444061b1ce88dde1978b9cc5cb4c5d23d4b29789e44ce6de1e4fe",
    "assets/screenshots/chapter-i-melee.png":
        "c6d3fca50b4a252dc90402a97dce606781613e4c4125b8e0e44360cb818c9083",
    "assets/screenshots/radar-and-message.png":
        "241db09b52f90e889b8fc9cd60066190120c8e4038d82a2e36e7f3bb2f4c78e3",
}
EXTENSIONS = {"scripts": {".py", ".java"}, "tests": {".py", ".cpp"},
              "native": {".cpp", ".h", ".cmake", ".txt"},
              ".github": {".yml", ".yaml", ".md"}}


def allowed_path(name):
    path = PurePosixPath(name)
    if not path.parts or path.is_absolute() or '..' in path.parts or path.as_posix() != name:
        return False
    if path.parts[0] in {'graphify-out', 'generated', 'work', 'tools', 'build', 'out', 'run'} \
            and name not in REVIEWED_GRAPHIFY_ARTIFACTS:
        return False
    return (name in REVIEWED_GRAPHIFY_ARTIFACTS
            or name in ROOT_FILES or name in EXACT_SOURCE_FILES or name in EXACT_CONFIG_FILES
            or name in EXACT_NATIVE_FILES or name in EXACT_NATIVE_TOOL_DOCS
            or name in EXACT_NATIVE_COMPONENT_READMES
            or name in REVIEWED_IMAGES
            or (len(path.parts) > 1 and path.parts[0] in EXTENSIONS
                and path.suffix in EXTENSIONS[path.parts[0]])
            or (len(path.parts) > 2 and path.parts[:2] == ("native", "launcher")
                and path.suffix == ".qml"))


def content_errors(name, data):
    if name in REVIEWED_GRAPHIFY_ARTIFACTS:
        if hashlib.sha256(data).hexdigest() != REVIEWED_GRAPHIFY_ARTIFACTS[name]:
            return [f"Reviewed Graphify artifact content changed: {name}"]
        return []
    if name in REVIEWED_IMAGES:
        if not data.startswith(b"\x89PNG\r\n\x1a\n") or hashlib.sha256(data).hexdigest() != REVIEWED_IMAGES[name]:
            return [f"Reviewed image content changed: {name}"]
        return []
    errors = []
    if len(data) > 256 * 1024 or b"\0" in data:
        errors.append(f"Oversized/binary file: {name}")
    try:
        data.decode("utf-8")
    except UnicodeDecodeError:
        errors.append(f"Not UTF-8 source: {name}")
    return errors


def main():
    paths = subprocess.check_output(["git", "ls-files", "-z"]).decode("utf-8").split("\0")
    if not any(paths):
        print("No tracked/index files to review; stage the intended source first.", file=sys.stderr)
        return 1
    errors = []
    for name in filter(None, paths):
        if not allowed_path(name):
            errors.append(f"Not on source allowlist: {name}")
            continue
        # Read index bytes, including staged files later deleted/modified in the worktree.
        entry = subprocess.check_output(["git", "ls-files", "-s", "--", name]).decode()
        if not entry.startswith("100644 ") and not entry.startswith("100755 "):
            errors.append(f"Unsupported index mode: {name}")
            continue
        data = subprocess.check_output(["git", "show", f":{name}"])
        errors.extend(content_errors(name, data))
    if errors:
        print("\n".join(errors), file=sys.stderr)
        return 1
    print("Public tree gate passed (tracked/index source; manual review still required).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
