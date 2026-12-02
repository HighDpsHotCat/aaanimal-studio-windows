"""Build a relocatable native Windows app and a hash-verified Inno Setup installer.

Run with the tested x64 CUDA venv; runtime ZIP assets stay below GitHub's 2 GiB limit.
No model caches, user photos, development environments or credentials are bundled.
"""
import argparse
import hashlib
import importlib.metadata as metadata
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import zipfile
from email.parser import BytesParser

from packaging.requirements import Requirement
from packaging.utils import canonicalize_name

ROOT = Path(__file__).resolve().parents[1]
REPOSITORY = "HighDpsHotCat/aaanimal-studio-windows"
LIMIT = 1500 * 1024 * 1024
SKIP = {"__pycache__", ".git", ".pytest_cache"}


def sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def tree(source):
    for folder, dirs, files in os.walk(source):
        dirs[:] = sorted(d for d in dirs if d not in SKIP)
        for name in sorted(files):
            path = Path(folder) / name
            if path.suffix not in {".pyc", ".pyo", ".nbc", ".nbi"}:
                yield path


def distributions():
    pending = [Requirement(line.strip()) for line in (ROOT / "ai/requirements.txt").read_text().splitlines()
               if line.strip() and not line.lstrip().startswith("#")]
    # Older inference libraries use pkg_resources at runtime.
    pending.append(Requirement("setuptools"))
    seen, selected = set(), {}
    while pending:
        requirement = pending.pop()
        if requirement.marker and not requirement.marker.evaluate():
            continue
        name = canonicalize_name(requirement.name)
        dist = metadata.distribution(name)
        if requirement.specifier and not requirement.specifier.contains(dist.version):
            raise RuntimeError(f"Installed {name} {dist.version} does not satisfy {requirement}")
        selected[name] = dist
        for extra in {"", *requirement.extras}:
            key = name, extra
            if key in seen:
                continue
            seen.add(key)
            for item in dist.requires or []:
                dependency = Requirement(item)
                if not dependency.marker or dependency.marker.evaluate({"extra": extra}):
                    dependency.marker = None
                    pending.append(dependency)
    return selected


def runtime_files(work):
    files = {}
    base = Path(sys.base_prefix)
    for pattern in ("python.exe", "pythonw.exe", "*.dll", "LICENSE.txt"):
        for path in base.glob(pattern):
            files["runtime/" + path.name] = path
    for directory in ("DLLs", "Lib"):
        for path in tree(base / directory):
            relative = path.relative_to(base)
            if "site-packages" not in relative.parts:
                files["runtime/" + relative.as_posix()] = path
    packages = Path(sys.prefix) / "Lib/site-packages"
    selected = distributions()
    for dist in selected.values():
        for item in dist.files or []:
            path = Path(dist.locate_file(item)).resolve()
            if not path.is_relative_to(packages.resolve()) or not path.is_file():
                continue
            relative = path.relative_to(packages.resolve())
            if not SKIP.intersection(relative.parts) and path.suffix not in {".pyc", ".pyo", ".nbc", ".nbi"}:
                files["runtime/Lib/site-packages/" + relative.as_posix()] = path
    if "runtime/Lib/site-packages/torch/lib/torch_cuda.dll" not in files:
        raise RuntimeError("Build using the tested CUDA 12.8 environment")
    locator = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    installation = subprocess.check_output([str(locator), "-latest", "-products", "*", "-requires",
                                           "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"], text=True).strip()
    crt = max((Path(installation) / "VC/Redist/MSVC").glob("*/x64/Microsoft.VC*.CRT"),
              key=lambda path: tuple(map(int, path.parents[1].name.split("."))))
    for path in crt.glob("*.dll"):
        files["runtime/" + path.name] = path
    # _pth disables environment/user-site injection and makes CPython relocatable.
    pth = work / "python310._pth"
    pth.write_text(".\nDLLs\nLib\nLib/site-packages\n..\nimport site\n", encoding="utf-8")
    files["runtime/" + pth.name] = pth
    lock = work / "runtime-packages.txt"
    lock.write_text("\n".join(f"{name}=={dist.version}" for name, dist in sorted(selected.items())) + "\n", encoding="utf-8")
    files["runtime-packages.txt"] = lock
    return files


def stage_app(stage):
    stage.mkdir(parents=True, exist_ok=True)
    for name in ("AAAnimalStudio.exe", "fauna-cli.exe"):
        shutil.copy2(ROOT / "build/native" / name, stage / name)
    for name in ("classifier.py", "photo_context.py", "model_cache.py", "README.md"):
        shutil.copy2(ROOT / name, stage / name)
    for name in ("ai", "docs", "vendor/triposr", "vendor/cgltf", "vendor/cjson", "vendor/depth-anything-v2", "vendor/rtmpose", "vendor/triposg"):
        for path in tree(ROOT / name):
            target = stage / path.relative_to(ROOT)
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, target)
    for name in ("assets/red-fox.jpg", "vendor/C-NOTICES.md"):
        target = stage / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / name, target)


def validate_reused_runtime(release, manifest):
    """An old runtime cannot silently omit a newly enabled inference backend."""
    versions = {}
    for part in manifest:
        with zipfile.ZipFile(release / part['name']) as archive:
            for name in archive.namelist():
                if name.startswith('runtime/Lib/site-packages/') and name.endswith('.dist-info/METADATA'):
                    meta = BytesParser().parsebytes(archive.read(name), headersonly=True)
                    versions[canonicalize_name(meta['Name'])] = meta['Version']
    for line in (ROOT / 'ai/requirements.txt').read_text().splitlines():
        if not line.strip() or line.lstrip().startswith('#'):
            continue
        requirement = Requirement(line)
        name = canonicalize_name(requirement.name)
        if name not in versions or not requirement.specifier.contains(versions[name]):
            raise RuntimeError(f'Reused runtime does not satisfy {requirement}; build fresh runtime ZIPs without --reuse-runtime/--runtime-version')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--version", default="0.6.0")
    parser.add_argument("--iscc", required=True, type=Path)
    parser.add_argument("--reuse-runtime", action="store_true")
    parser.add_argument("--runtime-version", help="Reuse immutable runtime assets from this existing release")
    args = parser.parse_args()
    if sys.platform != "win32" or struct.calcsize("P") != 8 or sys.prefix == sys.base_prefix or sys.version_info[:2] != (3, 10):
        raise RuntimeError("Use the tested Windows x64 Python 3.10 CUDA virtual environment")
    work = ROOT / "build" / ("installer-" + args.version)
    release = ROOT / "dist" / ("windows-" + args.version)
    stage = work / "app"
    work.mkdir(parents=True, exist_ok=True)
    release.mkdir(parents=True, exist_ok=True)
    stage_app(stage)
    manifest_path = release / "runtime-manifest.json"
    runtime_version = args.runtime_version or args.version
    runtime_release = ROOT / "dist" / ("windows-" + runtime_version)
    if args.reuse_runtime or args.runtime_version:
        manifest = json.loads((runtime_release / "runtime-manifest.json").read_text(encoding="utf-8"))
        for part in manifest:
            if sha256(runtime_release / part["name"]) != part["sha256"]:
                raise RuntimeError("Runtime payload changed: " + part["name"])
        validate_reused_runtime(runtime_release, manifest)
    else:
        files = runtime_files(work)
        groups, current, total = [], [], 0
        for name, path in sorted(files.items()):
            size = path.stat().st_size
            if size > LIMIT:
                raise RuntimeError("Runtime file exceeds archive budget: " + name)
            if current and total + size > LIMIT:
                groups.append(current)
                current, total = [], 0
            current.append((name, path))
            total += size
        if current:
            groups.append(current)
        manifest = []
        for number, group in enumerate(groups, 1):
            name = f"AAAnimalStudio-runtime-{args.version}-{number:02d}.zip"
            target = release / name
            print(f"Packing runtime {number}/{len(groups)} ({sum(p.stat().st_size for _, p in group)/1e9:.2f} GB)", flush=True)
            with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=6, allowZip64=True) as archive:
                for destination, source in group:
                    archive.write(source, destination)
            if target.stat().st_size >= 2 * 1024**3:
                raise RuntimeError("Payload exceeds GitHub release asset limit")
            manifest.append({"name": name, "size": target.stat().st_size,
                             "unpackedSize": sum(p.stat().st_size for _, p in group), "sha256": sha256(target)})
        manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    tag = "v" + runtime_version
    for part in manifest:
        part["url"] = f'https://github.com/{REPOSITORY}/releases/download/{tag}/{part["name"]}'
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    lines = []
    for part in manifest:
        name = part["name"]
        shared = f'DestDir: "{{app}}"; ExternalSize: {part["unpackedSize"]}; Hash: "{part["sha256"]}"; '
        lines.append(f'Source: "{{src}}\\{name}"; ' + shared + f'Flags: external extractarchive recursesubdirs ignoreversion; Check: FileExists(ExpandConstant(\'{{src}}\\{name}\'))')
        lines.append(f'Source: "https://github.com/{REPOSITORY}/releases/download/{tag}/{name}"; DestName: "{name}"; ' + shared + f'Flags: external download extractarchive recursesubdirs ignoreversion; Check: not FileExists(ExpandConstant(\'{{src}}\\{name}\'))')
    include = work / "payload.iss"
    include.write_text("\n".join(lines) + "\n", encoding="utf-8")
    subprocess.run([str(args.iscc.resolve()), f"/DAppVersion={args.version}", f"/DRepository={REPOSITORY}", f"/DStageDir={stage}",
                    f"/DReleaseDir={release}", f"/DPayloadInclude={include}", str(ROOT / "packaging/windows.iss")], check=True)
    assets = sorted(p for p in release.iterdir() if p.suffix in {".exe", ".zip", ".json"})
    checksums = "".join(f"{sha256(p)}  {p.name}\n" for p in assets)
    checksums += "".join(f'{part["sha256"]}  {part["name"]}\n' for part in manifest if not (release / part["name"]).exists())
    (release / "SHA256SUMS.txt").write_text(checksums, encoding="ascii")
    print(f"Release ready: {release}", flush=True)


if __name__ == "__main__":
    main()
