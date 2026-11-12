import argparse
import json
from pathlib import Path
import re
import subprocess
import warnings


if "Import" not in globals():
    ROOT = Path(__file__).resolve().parents[1]


def parse_version(text):
    match = re.fullmatch(r"(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)", text.strip())
    if not match:
        raise ValueError("VERSION must contain MAJOR.MINOR.PATCH without suffixes")
    version = tuple(int(part) for part in match.groups())
    if any(part > 65535 for part in version):
        raise ValueError("VERSION components must fit unsigned 16-bit Modbus fields")
    return version


def version_string(version):
    return ".".join(str(part) for part in version)


def bump_version(version, action):
    index = {"major": 0, "minor": 1, "patch": 2}[action]
    result = list(version)
    result[index] += 1
    result[index + 1:] = [0] * (2 - index)
    return parse_version(version_string(result))


def git_info(root):
    try:
        head = subprocess.run(
            ["git", "rev-parse", "--verify", "HEAD"], cwd=root,
            check=True, capture_output=True, text=True).stdout.strip()
        if not re.fullmatch(r"[0-9a-fA-F]{40}|[0-9a-fA-F]{64}", head):
            raise ValueError("Git returned an invalid commit identifier")
        status = subprocess.run(
            ["git", "status", "--porcelain", "--untracked-files=normal"], cwd=root,
            check=True, capture_output=True, text=True).stdout
        return head[:7].lower(), bool(status.strip())
    except (OSError, subprocess.CalledProcessError, ValueError) as error:
        warnings.warn(f"Git build identifier unavailable ({error}); using unknown")
        return "unknown", False


def header_text(version, commit, dirty):
    known = commit != "unknown"
    build = commit + ("-dirty" if dirty else "")
    return (
        "#pragma once\n"
        f"#define FIRMWARE_VERSION_MAJOR {version[0]}\n"
        f"#define FIRMWARE_VERSION_MINOR {version[1]}\n"
        f"#define FIRMWARE_VERSION_PATCH {version[2]}\n"
        f"#define FIRMWARE_VERSION_STRING {json.dumps(version_string(version))}\n"
        f"#define FIRMWARE_BUILD_ID {json.dumps(build)}\n"
        f"#define FIRMWARE_GIT_HASH 0x{int(commit, 16) if known else 0:07x}u\n"
        f"#define FIRMWARE_BUILD_FLAGS {int(known) | (int(dirty) << 1)}u\n"
    )


def configure_build(environment):
    root = Path(environment.subst("$PROJECT_DIR"))
    version = parse_version((root / "VERSION").read_text(encoding="ascii"))
    commit, dirty = git_info(root)
    generated = Path(environment.subst("$BUILD_DIR")) / "generated"
    generated.mkdir(parents=True, exist_ok=True)
    cache = generated.parent / "CMakeCache.txt"
    if "espidf" in environment.get("PIOFRAMEWORK", []) and cache.exists():
        # PlatformIO's CMake reconfigure check does not watch VERSION.
        if (root / "VERSION").stat().st_mtime_ns > cache.stat().st_mtime_ns:
            cache.unlink()
            print("Firmware VERSION changed; refreshing ESP-IDF CMake configuration")
    header = generated / "firmware_build.h"
    content = header_text(version, commit, dirty)
    if not header.exists() or header.read_text(encoding="ascii") != content:
        header.write_text(content, encoding="ascii")
    environment.AppendUnique(CPPPATH=[str(generated)])
    print(f"Firmware {version_string(version)}, Build {commit}{'-dirty' if dirty else ''}")


def main():
    parser = argparse.ArgumentParser(description="Explicit firmware milestone version bump")
    parser.add_argument("action", choices=("patch", "minor", "major"))
    args = parser.parse_args()
    path = ROOT / "VERSION"
    try:
        version = bump_version(parse_version(path.read_text(encoding="ascii")), args.action)
    except ValueError as error:
        parser.error(str(error))
    path.write_text(version_string(version) + "\n", encoding="ascii")
    print(version_string(version))


if "Import" in globals():
    Import("env")
    configure_build(env)
elif __name__ == "__main__":
    main()
