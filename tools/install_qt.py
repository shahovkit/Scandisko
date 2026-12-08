#!/usr/bin/env python3
"""Install the parts of Qt that Scandisko builds with, straight from download.qt.io.

    install_qt.py --version 6.11.1 --out <dir> [--host windows|linux|mac]

Downloads qtbase (Core, Gui, Widgets, Test and the build tools; plus ICU on
Linux) for this platform's desktop compiler from Qt's online repository,
checks each archive's SHA-1, and extracts it where Qt's own installer would:
<out>/<version>/msvc2022_64, gcc_64 or macos. Prints that folder, the
CMAKE_PREFIX_PATH. Does nothing when it is already there.

CI uses it (.github/workflows/ci.yml); it works on a developer machine too.
aqtinstall would do this, but its latest release (3.3.0) can't read the
repository layout Qt uses since 6.11.

Stdlib only. Extracting a .7z needs bsdtar (Windows and macOS ship it; on
Linux it is in libarchive-tools) or, failing that, an older 7-Zip.
"""

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.request
import xml.etree.ElementTree as ET
from pathlib import Path

REPOSITORY = "https://download.qt.io/online/qtsdkrepository"


def platform_package(host: str, version: str) -> tuple[str, str, list[str]]:
    """The repository folder, the package and the archives Scandisko needs from it."""
    v = version.replace(".", "")
    if host == "windows":
        return (f"windows_x86/desktop/qt6_{v}/qt6_{v}_msvc2022_64", f"qt.qt6.{v}.win64_msvc2022_64", ["qtbase-"])
    if host == "linux":
        # Qt's Linux libraries link to the ICU they ship with.
        return (f"linux_x64/desktop/qt6_{v}/qt6_{v}", f"qt.qt6.{v}.linux_gcc_64", ["qtbase-", "icu-"])
    if host == "mac":
        return (f"mac_x64/desktop/qt6_{v}/qt6_{v}", f"qt.qt6.{v}.clang_64", ["qtbase-"])
    raise ValueError(host)


def fetch(url: str, attempts: int = 3) -> bytes:
    """The body of url, retried: networks and mirrors fail now and then."""
    for attempt in range(1, attempts + 1):
        try:
            with urllib.request.urlopen(url, timeout=300) as response:
                return response.read()
        except OSError as error:
            if attempt == attempts:
                raise
            print(f"install_qt: {url}: {error}; retrying", file=sys.stderr)
            time.sleep(5 * attempt)
    raise AssertionError("unreachable")


def download(url: str, sha1: str) -> bytes:
    """The archive at url whose SHA-1 is sha1.

    download.qt.io redirects archives to a mirror near the caller. When that
    one fails (a mirror's certificate expires, a mirror lags behind), the
    others on the file's .mirrorlist page are tried in turn.
    """
    candidates = [url]
    errors = []
    tried_mirror_list = False
    while candidates:
        candidate = candidates.pop(0)
        print(f"install_qt: {candidate}", file=sys.stderr)
        try:
            data = fetch(candidate, attempts=1 if tried_mirror_list else 2)
            actual = hashlib.sha1(data).hexdigest()
            if actual == sha1:
                return data
            errors.append(f"{candidate}: SHA-1 {actual}, expected {sha1}")
        except OSError as error:
            errors.append(f"{candidate}: {error}")
        print(f"install_qt: {errors[-1]}", file=sys.stderr)
        if not tried_mirror_list:
            tried_mirror_list = True
            page = fetch(f"{url}.mirrorlist").decode("utf-8", "replace")
            path = url.removeprefix("https://download.qt.io/")
            candidates += [m for m in dict.fromkeys(re.findall(r'href="(https://[^"]+)"', page)) if m.endswith(path)]
    raise SystemExit("install_qt: no mirror had the archive:\n  " + "\n  ".join(errors))


def extract_command(archive: Path, target: Path) -> list[str]:
    # bsdtar first: recent 7-Zip (26.00 on Ubuntu 26.04) refuses Qt's chains of library symlinks
    # (libQt6DBus.so -> libQt6DBus.so.6 -> ...) as "dangerous links".
    bsdtar = shutil.which("bsdtar")
    if not bsdtar and sys.platform == "win32":
        # System32's bsdtar, not the GNU tar Git for Windows puts on PATH.
        system_tar = Path(os.environ.get("SystemRoot", r"C:\Windows")) / "System32" / "tar.exe"
        bsdtar = str(system_tar) if system_tar.exists() else None
    if not bsdtar and sys.platform == "darwin":
        bsdtar = "/usr/bin/tar"
    if bsdtar:
        return [bsdtar, "-xf", str(archive), "-C", str(target)]
    for name in ("7z", "7zz", "7za"):
        exe = shutil.which(name)
        if exe:
            return [exe, "x", "-y", "-bd", f"-o{target}", str(archive)]
    raise SystemExit("install_qt: no bsdtar (Linux: package libarchive-tools) or 7-Zip to extract the archives")


def main() -> int:
    hosts = {"win32": "windows", "darwin": "mac"}
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--version", required=True, help="e.g. 6.11.1")
    parser.add_argument("--out", required=True, type=Path, help="the Qt root, e.g. C:/Qt")
    parser.add_argument("--host", choices=["windows", "linux", "mac"], default=hosts.get(sys.platform, "linux"))
    args = parser.parse_args()

    folder, package, wanted = platform_package(args.host, args.version)
    base = f"{REPOSITORY}/{folder}"
    root = ET.fromstring(fetch(f"{base}/Updates.xml"))
    update = next((p for p in root.iter("PackageUpdate") if p.findtext("Name") == package), None)
    if update is None:
        raise SystemExit(f"install_qt: {base}/Updates.xml has no {package}")
    package_version = update.findtext("Version", "")

    # Where Qt's installer extracts each archive: <Operation name="Extract">
    # with the target folder (under @TargetDir@) and the archive's name.
    out = args.out.resolve()
    targets: dict[str, Path] = {}
    for operation in update.iter("Operation"):
        arguments = [a.text or "" for a in operation.findall("Argument")]
        if operation.get("name") == "Extract" and len(arguments) == 2:
            target, archive = arguments
            if any(archive.startswith(prefix) for prefix in wanted):
                targets[archive] = Path(target.replace("@TargetDir@", str(out)))
    missing = [prefix for prefix in wanted if not any(a.startswith(prefix) for a in targets)]
    if missing:
        raise SystemExit(f"install_qt: {package} has no archive starting with {', '.join(missing)}")

    # The prefix: the folder qtbase goes to (the others go into it).
    prefix = next(t for a, t in targets.items() if a.startswith("qtbase-"))
    if (prefix / "lib" / "cmake" / "Qt6").is_dir():
        print(f"install_qt: Qt {args.version} is already in {prefix}", file=sys.stderr)
        print(prefix.as_posix())
        return 0

    with tempfile.TemporaryDirectory(prefix="install_qt_") as scratch:
        for archive, target in targets.items():
            url = f"{base}/{package}/{package_version}{archive}"
            # The checksum always comes from download.qt.io itself.
            sha1 = fetch(f"{url}.sha1").decode("ascii").split()[0].lower()
            data = download(url, sha1)
            path = Path(scratch, archive)
            path.write_bytes(data)
            target.mkdir(parents=True, exist_ok=True)
            subprocess.run(extract_command(path, target), check=True, stdout=subprocess.DEVNULL)
            path.unlink()

    if not (prefix / "lib" / "cmake" / "Qt6").is_dir():
        raise SystemExit(f"install_qt: no lib/cmake/Qt6 in {prefix} after extracting")
    print(prefix.as_posix())
    return 0


if __name__ == "__main__":
    sys.exit(main())
