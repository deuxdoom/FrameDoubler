# SPDX-License-Identifier: GPL-3.0-only
"""Validate the three SongGrylls databases in a private staging directory."""
import json
from pathlib import Path
import shutil
import sqlite3
import sys
import zipfile

CHANNELS = {
    "npc": "npc/subtitles.zh-Hans.sqlite",
    "police_unified": "police/unified.subtitles.zh-Hans.sqlite",
    "radio": "radio/subtitles.zh-Hans.sqlite",
}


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


def install(root, staging, tag):
    resources = json.loads((root / "resources.json").read_bytes())["resources"]
    revisions = {row["id"]: row["revision"] for row in resources if row["id"] in CHANNELS}
    if revisions.keys() != CHANNELS.keys():
        raise ValueError("catalog")
    output = staging / "pack"
    output.mkdir()
    sizes, members = {}, {}
    with zipfile.ZipFile(staging / "patch.zip") as archive:
        if len(archive.filelist) > 4096:
            raise ValueError("too many entries")
        for name in CHANNELS.values():
            # Never use archive paths as output paths, even for renamed packages.
            suffix = "/gamesub/" + name.lower()
            items = [f for f in archive.infolist() if ("/" + f.filename.replace("\\", "/").lower()).endswith(suffix)]
            if len(items) != 1 or not 0 < items[0].file_size <= 1024**3:
                raise ValueError("missing or ambiguous database")
            members[name] = items[0]
            sizes[name] = items[0].file_size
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
    receipt = {"tag": tag, "sizes": sizes, "revisions": revisions}
    (output / "installation.json").write_text(json.dumps(receipt), encoding="utf-8")


if __name__ == "__main__":
    install(Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3])
