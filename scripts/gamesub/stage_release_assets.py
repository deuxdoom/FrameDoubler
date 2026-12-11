"""Assemble local GameSub release ZIPs from staged resources and Korean DBs."""

import argparse
from contextlib import closing
import hashlib
import json
from pathlib import Path
import sqlite3
import tempfile
import zipfile


CHANNELS = ("radio", "music", "npc", "police")
VOLUME_BYTES = 1_000_000_000


def file_identity(path):
    with path.open("rb") as stream:
        return {"bytes": path.stat().st_size, "sha256": hashlib.file_digest(stream, "sha256").hexdigest()}


def files_under(root, original_subtitles=False):
    for path in sorted(root.rglob("*")):
        parts = path.relative_to(root).parts
        if path.is_symlink() or path.is_junction():
            raise ValueError(f"Unexpected link inside {root}: {path}")
        if path.is_file() and "__pycache__" not in parts and path.suffix not in (".pyc", ".pyo"):
            if original_subtitles and "subtitles.zh-" in path.name:
                continue
            yield path, Path(*parts).as_posix()


def build_zip(output, component, entries):
    destination = output / f"gamesub-{component}.zip"
    pending = destination.with_suffix(".zip.partial")
    members = []
    seen = set()
    with zipfile.ZipFile(pending, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=3) as archive:
        for source, name in entries:
            if name.casefold() in seen:
                raise ValueError(f"Duplicate ZIP path: {component}/{name}")
            seen.add(name.casefold())
            if isinstance(source, bytes):
                members.append({"path": name, "bytes": len(source), "sha256": hashlib.sha256(source).hexdigest()})
                archive.writestr(name, source)
            else:
                members.append({"path": name, **file_identity(source)})
                archive.write(source, name)
    if not members:
        raise ValueError(f"Release asset must contain files: {destination}")
    pending.replace(destination)
    print(f"{component}: {destination.stat().st_size:,} ZIP bytes, {len(members)} files", flush=True)
    package = {"file": destination.name, **file_identity(destination), "files": members}
    if package["bytes"] > VOLUME_BYTES:
        package["volumes"] = split_volumes(destination)
    return package


def split_volumes(archive):
    """Split like 7-Zip volumes (.zip.001, .002 …): join the parts in order to restore the ZIP."""
    volumes = []
    remaining = archive.stat().st_size
    with archive.open("rb") as stream:
        while remaining:
            volume = archive.with_name(f"{archive.name}.{len(volumes) + 1:03d}")
            size = left = min(remaining, VOLUME_BYTES)
            digest = hashlib.sha256()
            with volume.open("wb") as target:
                while left:
                    block = stream.read(min(left, 4 * 1024 * 1024))
                    if not block:
                        raise OSError(f"Unexpected end of {archive}")
                    target.write(block)
                    digest.update(block)
                    left -= len(block)
            volumes.append({"file": volume.name, "bytes": size, "sha256": digest.hexdigest()})
            remaining -= size
            print(f"  {volume.name}: {size:,} bytes", flush=True)
    archive.unlink()
    return volumes


def selected_resources(vendor, channels):
    source = vendor / ".distribution" / "resources.json"
    if not source.is_file():
        source = vendor / "resources.json"
    catalog = json.loads(source.read_text(encoding="utf-8"))
    result = []
    for resource in catalog["resources"]:
        component = "police" if resource["id"] == "police_unified" else resource["id"]
        if component in channels:
            resource["subtitles"] = {"ko": f"{component}/subtitles.ko.sqlite"}
            result.append(resource)
    if len(result) != len(channels):
        raise ValueError("The vendor resource manifest does not describe the requested channels")
    return json.dumps({"version": 1, "resources": result}, ensure_ascii=False, indent=2).encode()


def worker_files(source, resource_manifest):
    for name in ("runtime", "libs", "app"):
        for path, relative in files_under(source / name):
            if relative != "framedoubler_gamesub.py":
                yield path, f"{name}/{relative}"
    yield Path(__file__).parent / "framedoubler_gamesub.py", "app/framedoubler_gamesub.py"
    yield resource_manifest, "resources.json"


def channel_files(vendor, police, db, component):
    reviewed_tracks = db / component / "tracks.sqlite"
    for source, name in files_under(vendor / component, original_subtitles=True):
        if component == "music" and name == "tracks.sqlite" and reviewed_tracks.is_file():
            yield reviewed_tracks, name
        elif name != "subtitles.ko.sqlite":
            yield source, name
    if component == "police":
        if not police or not (police / "police" / "unified.postings.packed.npy").is_file():
            raise ValueError("Prepare the police index in an isolated vendor copy and pass --expanded-police")
        yield from ((source, name) for source, name in files_under(police / "police", original_subtitles=True)
                    if name != "police-metadata.sqlite")
    yield db / component / "subtitles.ko.sqlite", "subtitles.ko.sqlite"


def strip_police_transcripts(source, target):
    uri = source.resolve().as_uri() + "?mode=ro&immutable=1"
    with closing(sqlite3.connect(target, uri=True)) as output:
        output.execute("ATTACH DATABASE ? AS native", (uri,))
        if output.execute("PRAGMA native.user_version").fetchone() != (3,):
            raise ValueError("The police metadata schema must be version 3")
        output.executescript("""
            PRAGMA user_version=3;
            CREATE TABLE audio_metadata(asset_id TEXT PRIMARY KEY, metadata_json TEXT NOT NULL);
            INSERT INTO audio_metadata SELECT asset_id, json_remove(metadata_json,
                '$.confirmed.utterance_en', '$.confirmed.utterance', '$.source_interpretation',
                '$.semantic_annotation.meaning_zh', '$.semantic_annotation.meaning_en',
                '$.semantic_annotation.original_meaning_zh') FROM native.audio_metadata;
        """)


def build_police(output, entries, source_metadata):
    with tempfile.TemporaryDirectory(dir=output) as tmp:
        work = Path(tmp)
        metadata = work / "police-metadata.sqlite"
        strip_police_transcripts(source_metadata, metadata)
        return build_zip(output, "police", [(metadata, metadata.name), *entries])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vendor", type=Path, required=True)
    parser.add_argument("--korean-db", type=Path, required=True)
    parser.add_argument("--expanded-police", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--channels", nargs="+", choices=CHANNELS, default=CHANNELS)
    args = parser.parse_args()
    if args.out.exists() and any(args.out.iterdir()):
        parser.error("choose an empty output directory")
    resources = selected_resources(args.vendor, args.channels)
    args.out.mkdir(parents=True, exist_ok=True)
    packages = {"worker": build_zip(args.out, "worker", worker_files(args.vendor, resources))}
    for component in args.channels:
        members = channel_files(args.vendor, args.expanded_police, args.korean_db, component)
        if component == "police":
            packages[component] = build_police(args.out, list(members), args.expanded_police / "police/police-metadata.sqlite")
        else:
            packages[component] = build_zip(args.out, component, members)
    (args.out / "gamesub-manifest.json").write_text(json.dumps({"schema": 1, "packages": packages}, indent=2) + "\n",
                                                  encoding="utf-8")


if __name__ == "__main__":
    main()
