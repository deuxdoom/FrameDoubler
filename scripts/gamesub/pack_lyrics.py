"""Pack the original lines separately by track so only the current song is decoded."""

from contextlib import closing
from itertools import groupby
import json
from pathlib import Path
import re
import sqlite3
import subprocess
import sys
import tempfile


def pack(database, rcc, output):
    uri = database.resolve().as_uri() + "?mode=ro&immutable=1"
    with tempfile.TemporaryDirectory() as tmp, closing(sqlite3.connect(uri, uri=True)) as db:
        root = Path(tmp)
        if db.execute("SELECT value FROM meta WHERE key='resource_id'").fetchone() != ("music",):
            raise ValueError("Expected the GameSub music subtitle database")
        cues = db.execute("SELECT audio_id, a, b, src FROM subtitle_cue ORDER BY audio_id, a, rowid")
        files = []
        for track, rows in groupby(cues, lambda row: row[0]):
            if not re.fullmatch("[0-9a-f]{8}", track):
                raise ValueError("Invalid GameSub music ID")
            lines = [(start, end, (text or "").strip()) for _, start, end, text in rows]
            if not any(line[2] for line in lines):
                continue
            (root / track).write_text(json.dumps(lines, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")
            files.append(f"<file>{track}</file>")
        if not files:
            raise ValueError("Music database has no original lyrics")
        manifest = root / "lyrics.qrc"
        manifest.write_text('<RCC><qresource prefix="/gamesub/lyrics">' + "".join(files) + "</qresource></RCC>",
                            encoding="utf-8")
        subprocess.run([rcc, "--name", "gamesub_lyrics", "--compress-algo", "zlib", "--compress", "9",
                        "--threshold", "1", "-o", output, manifest], check=True)


if __name__ == "__main__":
    pack(Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3]))
