# SPDX-License-Identifier: GPL-3.0-only
"""Find and validate the three SongGrylls databases in a release or manually copied ZIP."""
import json
from pathlib import Path
import re
import shutil
import sqlite3
import sys
import zipfile

CHANNELS = {
    "npc": "npc/subtitles.zh-Hans.sqlite",
    "police_unified": "police/unified.subtitles.zh-Hans.sqlite",
    "radio": "radio/subtitles.zh-Hans.sqlite",
}
VERSION = re.compile(r"(?<![0-9A-Za-z.])[vV] ?([0-9]{1,6}(?:\.[0-9]{1,6}){1,3})(?![0-9])")


def validate(candidate, original):
    def uri(path):
        return path.resolve().as_uri() + "?mode=ro&immutable=1"

    db = sqlite3.connect(uri(original), uri=True)
    try:
        db.execute("PRAGMA trusted_schema=OFF")
        db.execute("PRAGMA query_only=ON")
        db.execute("ATTACH DATABASE ? AS patch", (uri(candidate),))
        if db.execute("PRAGMA patch.quick_check(1)").fetchone() != ("ok",):
            raise ValueError("database integrity")
        keys = "SELECT key, value FROM {}.meta WHERE key IN ('audio_revision','resource_id') ORDER BY key"
        required = db.execute(keys.format("main")).fetchall()
        if len(required) != 2 or db.execute(keys.format("patch")).fetchall() != required:
            raise ValueError("audio revision")
        tables = {"subtitle_cue": "audio_id,a,b,speaker"}
        if candidate.parent.name == "npc":
            tables["npc_group_cue"] = "group_id,position,n,cue_number,a,b"
        for table, fields in tables.items():
            if db.execute("SELECT type FROM patch.sqlite_schema WHERE name=?", (table,)).fetchone() != ("table",):
                raise ValueError("missing table")
            count = db.execute(f"SELECT count(*) FROM main.{table}").fetchone()[0]
            if not count or db.execute(f"SELECT count(*) FROM patch.{table}").fetchone()[0] != count:
                raise ValueError("cue count")
            db.execute(f"SELECT {fields},zh FROM patch.{table} LIMIT 0")
            bad = [f"p.{field} IS NOT b.{field}" for field in fields.split(",")]
            bad.extend(["p.rowid IS NULL", "typeof(p.zh) != 'text'", "length(trim(p.zh)) = 0"])
            if table == "subtitle_cue":
                bad.append("typeof(p.src) != 'text' OR length(trim(p.src)) = 0")
            if db.execute(f"SELECT 1 FROM main.{table} b LEFT JOIN patch.{table} p ON p.rowid=b.rowid "
                          f"WHERE {' OR '.join(bad)} LIMIT 1").fetchone():
                raise ValueError("cue alignment")
    finally:
        db.close()


def databases(archive):
    if len(archive.filelist) > 4096:
        raise ValueError("too many entries")
    members = {}
    for name in CHANNELS.values():
        # Never use archive paths as output paths, even for renamed packages.
        suffix = "/gamesub/" + name.lower()
        items = [f for f in archive.infolist() if ("/" + f.filename.replace("\\", "/").lower()).endswith(suffix)]
        if len(items) != 1 or not 0 < items[0].file_size <= 1024**3:
            raise ValueError("missing or ambiguous database")
        members[name] = items[0]
    return members


def version(archive, members, path):
    """The newest version named by the package folder or its readme; the file name only as a fallback."""
    def parse(text):
        found = VERSION.findall(text)
        return found[-1] if found else ""

    def key(tag):
        return tuple(int(part) for part in tag.split(".")) if tag else ()

    folder = "/" + members[CHANNELS["radio"]].filename.replace("\\", "/")
    found = [parse(folder[:folder.lower().rfind("/gamesub/")])]
    for item in archive.infolist():
        name = item.filename.replace("\\", "/").lower()
        if name.endswith(".txt") and "/gamesub/" not in "/" + name and item.file_size <= 65536:
            text = archive.read(item)
            for encoding in ("utf-8-sig", "cp949"):
                try:
                    found.append(parse(text.decode(encoding)[:400]))
                    break
                except UnicodeDecodeError:
                    pass
    return max(found, key=key) or parse(path.name)


def checksums(members):
    return {name: f"{item.CRC:08x}" for name, item in members.items()}


def probe(path):
    with zipfile.ZipFile(path) as archive:
        members = databases(archive)
        print(json.dumps({"tag": version(archive, members, path), "crc32": checksums(members)}))


def install(root, staging, tag, path=None):
    resources = json.loads((root / "resources.json").read_bytes())["resources"]
    revisions = {row["id"]: row["revision"] for row in resources if row["id"] in CHANNELS}
    if revisions.keys() != CHANNELS.keys():
        raise ValueError("catalog")
    output = staging / "pack"
    output.mkdir()
    with zipfile.ZipFile(path or staging / "patch.zip") as archive:
        members = databases(archive)
        if path and version(archive, members, path) != tag:
            raise ValueError("version changed")
        sizes = {name: item.file_size for name, item in members.items()}
        if shutil.disk_usage(staging).free < sum(sizes.values()):
            raise OSError("space")
        for name in CHANNELS.values():
            db = output / name
            db.parent.mkdir()
            with archive.open(members[name]) as src, db.open("xb") as dst:
                shutil.copyfileobj(src, dst, 1024 * 1024)
            if db.stat().st_size != sizes[name]:
                raise ValueError("truncated file")
            validate(db, root / db.parent.name / "subtitles.ko.sqlite")
    receipt = {"tag": tag, "sizes": sizes, "revisions": revisions, "crc32": checksums(members)}
    (output / "installation.json").write_text(json.dumps(receipt), encoding="utf-8")


if __name__ == "__main__":
    if sys.argv[1] == "probe":
        probe(Path(sys.argv[2]))
    else:
        install(Path(sys.argv[2]), Path(sys.argv[3]), sys.argv[4], Path(sys.argv[5]) if len(sys.argv) > 5 else None)
