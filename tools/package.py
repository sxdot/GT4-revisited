#!/usr/bin/env python3
"""Package a clean desktop build. Only tracked sources go into the optional source tarball."""
import argparse
import hashlib
import io
import os
from pathlib import Path
import posixpath
import platform
import re
import shutil
import subprocess
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / "dist"
TREES = {"TT": ROOT, "GT4": ROOT / "engine/gt4r", "GT3": ROOT / "engine/gt3r"}


def output(*cmd):
    return subprocess.check_output(cmd, text=True).strip()


def revisions():
    result = {}
    for label, path in TREES.items():
        if not (path / ".git").exists() or output("git", "-C", path, "status", "--porcelain"):
            raise SystemExit(f"Expected a clean checkout at {path}")
        revision = output("git", "-C", path, "rev-parse", "HEAD")
        if path != ROOT and revision != output("git", "-C", ROOT, "rev-parse", "HEAD:" + path.relative_to(ROOT).as_posix()):
            raise SystemExit(f"{label} does not match the pinned commit")
        result[label] = revision
    return result


def source_bundle(name, commits):
    archive = DIST / (name + ".tar.gz")
    with tarfile.open(archive, "w:gz") as bundle:
        for label, path in TREES.items():
            prefix = (Path(name) / path.relative_to(ROOT)).as_posix() + "/"
            data = subprocess.check_output(["git", "-C", path, "archive", "--format=tar",
                                            "--prefix=" + prefix, commits[label]])
            with tarfile.open(fileobj=io.BytesIO(data)) as source:
                for member in source:
                    if not member.isdir():
                        bundle.addfile(member, source.extractfile(member) if member.isfile() else None)
        data = "".join(f"{label} {sha}\n" for label, sha in commits.items()).encode()
        manifest = tarfile.TarInfo(name + "/REVISIONS.txt")
        manifest.size = len(data)
        bundle.addfile(manifest, io.BytesIO(data))
    return archive


def mac_app(build, version):
    app = build / "Tourist Trophy R-Spec.app"
    binary = app / "Contents/MacOS/ttr"
    subprocess.run(["codesign", "--verify", "--deep", "--strict", app], check=True)
    plist = app / "Contents/Info.plist"
    for key in ("CFBundleVersion", "CFBundleShortVersionString"):
        if output("plutil", "-extract", key, "raw", plist) != version:
            raise SystemExit(f"Unexpected {key}")
    if output("lipo", "-archs", binary) != "arm64":
        raise SystemExit("Expected an Apple Silicon build")
    for line in output("otool", "-L", binary).splitlines()[1:]:
        if not line.strip().startswith(("/System/Library/", "/usr/lib/")):
            raise SystemExit(f"Non-system dependency: {line}")
    return app, binary


def desktop_bundle(build, version, commits, staging, xr):
    system = platform.system()
    if system == "Darwin":
        app, binary = mac_app(build, version)
        target = "macos-arm64"
    elif system == "Windows" and platform.machine().lower() in ("amd64", "x86_64"):
        binary = build / "Release/ttr.exe"
        target = "windows-x64"
    elif system == "Linux" and platform.machine() in ("x86_64", "aarch64"):
        binary = build / "ttr"
        target = "linux-arm64" if platform.machine() == "aarch64" else "linux-x86_64"
    else:
        raise SystemExit("Unsupported desktop target")
    if xr:
        target += "-vr"
    report = output(binary, "--version")
    expected = [f"Tourist Trophy R-Spec {version}"] + [f"{key} revision  {sha}" for key, sha in commits.items()]
    if report.splitlines() != expected:
        raise SystemExit(f"Rebuild before packaging. Unexpected version report:\n{report}")
    folder = staging / f"tt-rspec-{version}-{target}"
    folder.mkdir()
    if system == "Darwin":
        # Only ship the files produced by the bundle target.
        for rel in ("Contents/MacOS/ttr", "Contents/Info.plist", "Contents/Resources/ttr.icns",
                    "Contents/_CodeSignature/CodeResources"):
            dest = folder / app.name / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(app / rel, dest)
        subprocess.run(["codesign", "--verify", "--deep", "--strict", folder / app.name], check=True)
    elif system == "Windows":
        shutil.copy2(binary, folder)
        for name in ("libEGL.dll", "libGLESv2.dll", "LICENSE-ANGLE.txt"):
            shutil.copy2(build / "angle" / name, folder)
        if xr:
            shutil.copy2(binary.parent / "openxr_loader.dll", folder)
    else:
        (folder / "bin").mkdir()
        shutil.copy2(binary, folder / "bin")
        for name, dest in (("ttr.desktop", "applications/ttr.desktop"),
                           ("icon.png", "icons/hicolor/1024x1024/apps/ttr.png")):
            path = folder / "share" / dest
            path.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ROOT / "packaging" / name, path)
        if xr:
            (folder / "lib").mkdir()
            loader = build / "_deps/openxr_loader-build/src/loader/libopenxr_loader.so.1.1.65"
            shutil.copy2(loader, folder / "lib/libopenxr_loader.so.1")
    if xr:
        shutil.copy2(TREES["GT3"] / "third_party/openxr/LICENSE", folder / "LICENSE-OpenXR.txt")
    shutil.copy2(ROOT / "packaging/recomplauncher.json", folder)
    # Keep the README icon available when reading the extracted guide offline.
    (folder / "packaging").mkdir()
    shutil.copy2(ROOT / "packaging/icon.png", folder / "packaging")
    (folder / "VERSION.txt").write_text(report + "\n", encoding="utf-8")
    shutil.copy2(ROOT / "LICENSE", folder)
    # Keep player guides readable offline and send source links to the matching release.
    guides = {"RELEASE.md", "README.md", "docs/GAME.md", "docs/ONLINE.md", "docs/SAVE_EDITOR.md"}
    (folder / "docs").mkdir()
    for name in sorted(guides):
        def link(match):
            path, sep, anchor = match[1].partition("#")
            rel = posixpath.normpath(posixpath.join(posixpath.dirname(name), path))
            if not path or ":" in path or rel in guides or rel == "LICENSE":
                return match[0]
            if not (ROOT / rel).exists():
                raise SystemExit(f"Broken documentation link in {name}: {path}")
            kind = "tree" if (ROOT / rel).is_dir() else "blob"
            for label, directory in TREES.items():
                if label != "TT" and (rel == "engine/" + directory.name or rel.startswith("engine/" + directory.name + "/")):
                    rel = rel[len("engine/" + directory.name):].lstrip("/")
                    break
            else:
                label = "TT"
            repository = "sxdot/GT4-revisited" if label == "TT" else f"matt-pulsipher/{label}-revisited"
            url = f"https://github.com/{repository}/{kind}/{commits[label]}"
            return f"]({url}{'/' + rel if rel else ''}{sep}{anchor})"
        text = (ROOT / name).read_text(encoding="utf-8")
        (folder / name).write_text(re.sub(r"\]\(([^()\s]+)\)", link, text), encoding="utf-8")
    for label in ("GT3", "GT4"):
        for name in ("LICENSE", "THIRD-PARTY-NOTICES.md"):
            shutil.copy2(TREES[label] / name, folder / f"{label}-{name}")
    for src, dest in (("fonts/barlow/OFL.txt", "Barlow-OFL.txt"), ("fonts/promptfont/OFL.txt", "PromptFont-OFL.txt"),
                      ("glslang/LICENSE.txt", "LICENSE-glslang.txt"), ("spirv-cross/LICENSE", "LICENSE-SPIRV-Cross.txt")):
        shutil.copy2(TREES["GT3"] / "third_party" / src, folder / dest)
    if system == "Linux":
        # The AppImage helper collects bin, lib and share. Include all notices.
        docs = folder / "share/doc/ttr"
        docs.mkdir(parents=True)
        for path in folder.iterdir():
            if path.is_file():
                shutil.copy2(path, docs)
    fmt = "gztar" if system == "Linux" else "zip"
    return Path(shutil.make_archive(str(DIST / folder.name), fmt, staging, folder.name))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", action="store_true", help="also include the three source trees in a separate archive")
    args = parser.parse_args()
    commits = revisions()
    version = re.search(r'^set\(GT4R_VERSION "([0-9]+\.[0-9]+\.[0-9]+)"\)$',
                        (ROOT / "tools/Game.cmake").read_text(encoding="utf-8"), re.M)
    if not version:
        raise SystemExit("Expected a release version in tools/Game.cmake")
    version = version.group(1)
    build = ROOT / "build"
    cache = (build / "CMakeCache.txt").read_text(encoding="utf-8")
    for key, value in (("GT3R_FETCH_SDL", "ON"), ("GT3R_SDL_SHARED", "OFF"), ("TT_MOVIE_AC3", "OFF"),
                       ("CMAKE_BUILD_TYPE", "Release")):
        if not re.search(rf"^{key}:\w+={value}$", cache, re.M):
            raise SystemExit(f"Configure with -D{key}={value}")
    DIST.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        xr = bool(re.search(r"^GT3R_XR:\w+=ON$", cache, re.M))
        archives = [desktop_bundle(build, version, commits, Path(tmp), xr)]
        if platform.system() == "Linux":
            folder = Path(tmp) / archives[0].name.removesuffix(".tar.gz")
            image = DIST / (folder.name + ".AppImage")
            subprocess.run(["bash", TREES["GT3"] / "tools/release/appimage.sh", folder, image],
                           check=True, env={**os.environ, "APPIMAGE_CACHE": str(build / "appimage-cache")})
            archives.append(image)
        if args.source:
            archives.append(source_bundle(f"tt-rspec-{version}-source", commits))
        for archive in archives:
            digest = hashlib.sha256(archive.read_bytes()).hexdigest()
            checksum = f"{digest}  {archive.name}\n"
            (DIST / (archive.name + ".sha256")).write_text(checksum, encoding="ascii")
            print(checksum, end="")


if __name__ == "__main__":
    main()
