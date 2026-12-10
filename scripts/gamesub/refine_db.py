"""Refine Korean GameSub cues with an offline llama.cpp translation model."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import closing, contextmanager
from http.client import HTTPConnection, HTTPException
import json
from pathlib import Path
import re
import shutil
import socket
import sqlite3
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parent))
from translate_db import HANGUL, HAN, KO_PROFANITY, PLACEHOLDER, PROFANITY, digest, source_language, track_languages


NUMBER = re.compile(r"(?<![0-9A-Za-z])(?:\d+(?:,\d{3})*(?:[.:/-]\d+)*|\.\d+)(?![0-9A-Za-z])")
GLOSSARY = {"New Guernsey": "뉴건지", "mosh pit": "모시 피트", "snare roll": "스네어 롤",
            "spit game": "작업 걸다", "out-of-pocket": "선 넘는"}
STYLES = {
    "radio": "진행자와 출연자의 말투 차이, 방송 광고의 과장, 농담과 풍자를 살려.",
    "music": "가사의 화자, 비유, 반복, 랩 은어를 살려. 운율을 억지로 맞추지 마.",
    "npc": "주변 인물이 실제로 말하듯 써. 농담의 결말, 풍자의 대상, 빈정거림과 은어·욕설의 강도를 살려.",
    "police": "경찰 무전이야. 짧게 끝맺어. 호출 부호, 방향, 차종, 색과 숫자는 그대로 유지해.",
}
PROSE_VERSION = 4


def request(port, text, kind, track=""):
    instruction = (f"다음 게임 대사를 자연스러운 한국어 자막으로 번역해. {STYLES[kind]} "
                   "조사와 어순은 한국어에 맞추고, 완결된 문장은 서술어로 끝내. "
                   "원문이 끊겼으면 빠진 내용을 덧붙이지 말고 뜻이 이어지게 써. "
                   "고유명사, 숫자, 자리표시자를 유지하고 인물이나 상황을 지어내지 마. "
                   "번역할 대사의 한국어 번역문만 출력해.")
    user = [instruction]
    glossary = [f"{term} → {korean}" for term, korean in GLOSSARY.items() if term.lower() in text.lower()]
    if glossary:
        user.append("용어 참고: " + ", ".join(glossary))
    if track:
        user.append("가사에 포함하지 않을 곡 정보: " + track)
    user.append(f"번역할 대사: {text}")
    data = {"messages": [{"role": "user", "content": "\n".join(user)}], "temperature": 0,
            "chat_template_kwargs": {"enable_thinking": False}, "max_tokens": min(256, max(48, len(text) * 2))}
    for attempt in range(3):
        with closing(HTTPConnection("127.0.0.1", port, timeout=90)) as connection:
            try:
                connection.request("POST", "/v1/chat/completions", json.dumps(data).encode(), {"Content-Type": "application/json"})
                response = connection.getresponse()
                body = response.read()
                if response.status == 200:
                    choice = json.loads(body)["choices"][0]
                    return choice["message"]["content"].strip() if choice["finish_reason"] == "stop" else ""
            except (OSError, HTTPException):
                pass
        time.sleep(attempt + 1)
    raise RuntimeError("The local translator failed to answer")


@contextmanager
def model_server(exe, model, directory, jobs):
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        port = probe.getsockname()[1]
    args = [exe, "--model", model, "--host", "127.0.0.1", "--port", str(port), "--offline", "--no-webui",
            "--n-gpu-layers", "99", "--ctx-size", str(jobs * 768), "--parallel", str(jobs), "--flash-attn", "on"]
    with (directory / "translator.log").open("wb") as log:
        process = subprocess.Popen(args, cwd=exe.parent, stdout=log, stderr=subprocess.STDOUT,
                                   creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            deadline = time.monotonic() + 120
            while process.poll() is None and time.monotonic() < deadline:
                try:
                    with closing(HTTPConnection("127.0.0.1", port, timeout=2)) as connection:
                        connection.request("GET", "/health")
                        if connection.getresponse().status == 200:
                            break
                except OSError:
                    pass
                time.sleep(0.25)
            else:
                raise RuntimeError("The local translator failed to load. See translator.log")
            yield port
        finally:
            process.terminate()
            process.wait(timeout=10)


def acceptable(text, original, previous):
    return (bool(HANGUL.search(text)) and not HAN.search(text) and not text.startswith(("번역:", "번역문:", "<"))
            and "⁇" not in text and "�" not in text
            and len(text) <= max(48, 2 * len(original))
            and sorted(PLACEHOLDER.findall(text)) == sorted(PLACEHOLDER.findall(original))
            and protected_numbers(text) == protected_numbers(original)
            and (not PROFANITY.search(original) or bool(KO_PROFANITY.search(text)) or not KO_PROFANITY.search(previous)))


def protected_numbers(text):
    values = (token.replace(",", "") for token in NUMBER.findall(text))
    return sorted("0" + token if token.startswith(".") else token for token in values)


def prepare_db(draft, target, upstream, model_sha):
    if not target.exists():
        target.parent.mkdir(parents=True, exist_ok=True)
        pending = target.with_suffix(".partial")
        shutil.copyfile(draft, pending)
        pending.replace(target)
    out = sqlite3.connect(target, uri=True)
    try:
        expected = dict(out.execute("SELECT key,value FROM meta"))
        if expected.get("fd_source_sha256") != digest(upstream):
            raise ValueError("The Korean DB does not match the upstream source")
        if expected.get("fd_refinement_model", model_sha) != model_sha:
            raise ValueError("The selected refinement model differs from the one used for this DB")
        with out:
            out.execute("""CREATE TABLE IF NOT EXISTS fd_refinement(
                cue INTEGER PRIMARY KEY, accepted INTEGER NOT NULL, prose INTEGER NOT NULL DEFAULT 3)""")
            if not any(column[1] == "prose" for column in out.execute("PRAGMA table_info(fd_refinement)")):
                out.execute("ALTER TABLE fd_refinement ADD COLUMN prose INTEGER NOT NULL DEFAULT 3")
            out.execute("INSERT OR REPLACE INTO meta VALUES ('fd_refinement_model',?)", (model_sha,))
        return out
    except BaseException:
        out.close()
        raise


def sync_npc_group_cues(out, fingerprints):
    if not fingerprints.is_file():
        raise FileNotFoundError(f"Cannot link NPC group cues without {fingerprints}")
    out.execute("ATTACH DATABASE ? AS fingerprints", (fingerprints.as_uri() + "?mode=ro&immutable=1",))
    try:
        with out:
            cursor = out.execute("""
                WITH numbered AS (
                    SELECT c.rowid,c.a,c.b,c.zh,t.n,row_number() OVER (PARTITION BY t.n ORDER BY c.a,c.b,c.rowid) AS cue_number
                    FROM original.subtitle_cue AS c JOIN fingerprints.tracks AS t ON t.id=c.audio_id
                ), unique_text AS (
                    SELECT n,zh,min(rowid) AS rowid FROM numbered GROUP BY n,zh HAVING count(*)=1
                ), links AS (
                    SELECT g.rowid,coalesce(n.rowid,same_timing.rowid,u.rowid) AS source_row,
                           same_timing.rowid IS NOT NULL AS same_interval
                    FROM original.npc_group_cue AS g
                    JOIN main.npc_group_cue AS ko ON ko.rowid=g.rowid
                    LEFT JOIN numbered AS n ON n.n=g.n AND n.cue_number=g.cue_number AND n.zh=g.zh
                    LEFT JOIN unique_text AS u ON u.n=g.n AND u.zh=g.zh
                    LEFT JOIN numbered AS same_timing ON same_timing.n=g.n AND same_timing.cue_number=g.cue_number
                      AND same_timing.a=g.a AND same_timing.b=g.b
                      AND (instr(ko.zh,'⁇')>0 OR instr(ko.zh,'�')>0)
                    WHERE trim(g.zh)<>''
                ), replacements AS (
                    SELECT links.rowid,k.zh FROM links
                    JOIN main.subtitle_cue AS k ON k.rowid=links.source_row
                    LEFT JOIN main.fd_refinement AS done ON done.cue=links.source_row
                    WHERE (done.accepted=1 OR (links.same_interval AND k.zh GLOB '*[가-힣]*'))
                          AND instr(k.zh,'⁇')=0 AND instr(k.zh,'�')=0
                )
                UPDATE main.npc_group_cue AS g SET zh=r.zh FROM replacements AS r
                WHERE g.rowid=r.rowid AND g.zh<>r.zh
            """)
            cursor.close()
            changed, = out.execute("SELECT changes()").fetchone()
        print(f"npc: synchronized {changed:,} group cues with their reviewed originals", flush=True)
    finally:
        out.execute("DETACH DATABASE fingerprints")


def refine(port, pool, kind, upstream, out, limit, tracks, review_only, repair_symbols=False, refresh_prose=False):
    languages = track_languages(upstream)
    song_titles = {}
    library = upstream.with_name("tracks.sqlite")
    if kind == "music" and library.is_file():
        with closing(sqlite3.connect(library.as_uri() + "?mode=ro&immutable=1", uri=True)) as library_db:
            song_titles = dict(library_db.execute("SELECT id,title FROM tracks"))
    out.execute("ATTACH DATABASE ? AS original", (upstream.as_uri() + "?mode=ro&immutable=1",))
    sql = """
        SELECT text.rowid,ko.zh,text.audio_id,text.src,text.zh FROM original.subtitle_cue AS text
        JOIN main.subtitle_cue ko ON ko.rowid=text.rowid
        LEFT JOIN main.fd_refinement done ON done.cue=text.rowid
        LEFT JOIN main.fd_review review ON review.table_name='subtitle_cue' AND review.row_id=text.rowid
        WHERE
    """
    if repair_symbols:
        sql += f" (instr(ko.zh,'⁇')>0 OR instr(ko.zh,'�')>0) AND coalesce(done.prose,0)<{PROSE_VERSION}"
    elif refresh_prose:
        sql += f" coalesce(done.prose,0)<{PROSE_VERSION}"
    else:
        sql += " done.cue IS NULL"
    if review_only:
        sql += " AND review.reason IS NOT NULL"
    if tracks:
        out.execute("CREATE TEMP TABLE selected_audio(id TEXT PRIMARY KEY)")
        with out:
            out.executemany("INSERT INTO selected_audio VALUES (?)", ((track,) for track in tracks))
        sql += " AND text.audio_id IN (SELECT id FROM selected_audio)"
    sql += " ORDER BY review.reason IS NULL,text.rowid"
    rows = out.execute(sql)

    def translate(row):
        rid, old, audio_id, en, zh = row
        _, text = source_language(en, zh, languages.get(audio_id, ""))
        if not text:
            return rid, ""
        candidate = request(port, text, kind, song_titles.get(audio_id, ""))
        return rid, candidate if acceptable(candidate, text, old) else ""

    processed = accepted = 0
    while limit is None or processed < limit:
        batch = rows.fetchmany(256)
        if not batch:
            break
        if limit is not None:
            batch = batch[:limit - processed]
        if not batch:
            continue
        completed = list(pool.map(translate, batch))
        translated = [(text, rid) for rid, text in completed if text]
        with out:
            out.executemany("UPDATE subtitle_cue SET zh=? WHERE rowid=?", translated)
            out.executemany(
                """INSERT INTO fd_refinement(cue,accepted,prose) VALUES (?,?,?)
                   ON CONFLICT(cue) DO UPDATE SET accepted=max(fd_refinement.accepted,excluded.accepted),prose=excluded.prose""",
                ((rid, bool(text), PROSE_VERSION) for rid, text in completed))
        processed += len(completed)
        accepted += len(translated)
        print(f"{kind}: reviewed {processed:,}, accepted {accepted:,}", flush=True)
    rows.close()
    if kind == "npc":
        sync_npc_group_cues(out, upstream.with_name("fingerprints.sqlite"))
    if out.execute("PRAGMA main.quick_check").fetchone() != ("ok",):
        raise RuntimeError(f"SQLite quick_check failed for {kind}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model", type=Path, required=True)
    parser.add_argument("--server", type=Path, required=True)
    parser.add_argument("--draft-db", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--source", nargs=2, action="append", required=True, metavar=("CHANNEL", "SQLITE"))
    parser.add_argument("--jobs", type=int, default=16)
    parser.add_argument("--limit", type=int)
    parser.add_argument("--track", action="append", default=[])
    parser.add_argument("--review-only", action="store_true", help="Refine only cues flagged by the initial translation pass")
    scope = parser.add_mutually_exclusive_group()
    scope.add_argument("--repair-symbols", action="store_true", help="Refine remaining cues with replacement symbols")
    scope.add_argument("--refresh-prose", action="store_true", help="Revisit cues with the current Korean style")
    args = parser.parse_args()
    if not 1 <= args.jobs <= 64 or (args.limit is not None and args.limit < 1):
        parser.error("choose 1–64 jobs and a positive limit")
    if args.out.resolve() == args.draft_db.resolve() or any(kind not in STYLES for kind, _ in args.source):
        parser.error("choose a separate output directory and known channels")
    args.out.mkdir(parents=True, exist_ok=True)
    identity = digest(args.model) + ":3"
    with model_server(args.server.resolve(), args.model.resolve(), args.out, args.jobs) as port, \
            ThreadPoolExecutor(args.jobs) as pool:
        for kind, source in args.source:
            name = Path(kind) / "subtitles.ko.sqlite"
            upstream = Path(source).resolve()
            with closing(prepare_db(args.draft_db / name, args.out / name, upstream, identity)) as database:
                refine(port, pool, kind, upstream, database, args.limit, set(args.track),
                       args.review_only, args.repair_symbols, args.refresh_prose)


if __name__ == "__main__":
    main()
