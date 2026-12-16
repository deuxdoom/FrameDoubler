"""Collect Chinese and Korean source strings into i18n/catalog.json, keeping existing translations.

usage: python -B scripts/i18n/extract.py [--check]

Sources (Simplified Chinese is the source language and the lookup key):
  * QML: the argument of every qsTr("...") in qml/FrameDoubler;
  * C++ UI: tr("...") / QCoreApplication::translate(..., "...") and the other Chinese literals in
    src/ui and apps/framedoubler-qml (fixed tables and wide-string messages shown through uiText());
  * engine messages: Chinese wide literals in src/** that reach the interface as status or error
    text. std::format slots ({}, {:.1f}) stay in the key; the runtime matches them as patterns.
Adjacent C++ literals ("a" "b") are joined, as the compiler does.

Entries no source uses any more are dropped. --check reports placeholder mismatches
({} count, %1..%9) and missing translations without writing anything.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CATALOG = ROOT / 'i18n/catalog.json'
LANGS = ('zh-CN', 'zh-TW', 'en', 'ja', 'ko', 'nl', 'de', 'es', 'fr', 'it', 'pt-BR', 'tr', 'ar', 'pl', 'ru')
HAN = re.compile('[\u3400-\u9fff]')
HANGUL = re.compile('[\uac00-\ud7a3]')
QT_ARGUMENT = re.compile(r'%(?:L)?[1-9][0-9]?(?![0-9])')
PERCENT_VALUE = re.compile(r'(?<![%0-9])([0-9]+)\s*%(?![0-9])')
ESC = {'n': '\n', 't': '\t', '"': '"', "'": "'", '\\': '\\', '0': '\0'}


def unescape(body):
    out, i = [], 0
    while i < len(body):
        c = body[i]
        if c == '\\' and i + 1 < len(body):
            nxt = body[i + 1]
            if nxt == 'u' and i + 5 < len(body):
                out.append(chr(int(body[i + 2:i + 6], 16)))
                i += 6
                continue
            out.append(ESC.get(nxt, nxt))
            i += 2
            continue
        out.append(c)
        i += 1
    return ''.join(out)


def qml_strings(text):
    """Yield (source, disambiguation) for every qsTr("...") / qsTr("...", "...")."""
    for m in re.finditer(r'(?:qsTr\(|qsTranslate\(\s*"[^"]+"\s*,)\s*(["\'])', text):
        q = m.group(1)
        i = j = m.end()
        while j < len(text) and text[j] != q:
            j += 2 if text[j] == '\\' else 1
        ctx = re.match(r'\s*,\s*"([^"]*)"\s*\)', text[j + 1:])
        yield unescape(text[i:j]), ctx.group(1) if ctx else ''


# tr("关闭", "off"): a C++ string with a disambiguation.
CPP_DISAMBIGUATED = re.compile(r'\btr\(\s*"((?:[^"\\]|\\.)*)"\s*,\s*"([^"]*)"\s*\)')


def cpp_literal_runs(text):
    """Yield (prefix_before_run, joined_value) for each run of adjacent string literals."""
    i, n = 0, len(text)
    tokens = []  # (start, end, value)
    while i < n:
        if text.startswith('//', i):
            j = text.find('\n', i)
            i = n if j < 0 else j
            continue
        if text.startswith('/*', i):
            j = text.find('*/', i + 2)
            i = n if j < 0 else j + 2
            continue
        if text[i] == "'" and i and text[i - 1].isdigit() and text[i + 1:i + 2].isdigit():
            i += 1  # digit separator in 1'000
            continue
        if text[i] == "'":
            j = i + 1
            while j < n and text[j] != "'":
                j += 2 if text[j] == '\\' else 1
            i = j + 1
            continue
        if text[i] == '"':
            start = i
            if i >= 1 and text[i - 1] == 'L':
                start = i - 1
            elif i >= 2 and text[i - 2:i] == 'u8':
                start = i - 2
            if text[start - 1:start] == 'R' or text[i - 1:i] == 'R':
                j = text.find(')"', i)
                i = n if j < 0 else j + 2
                continue
            j = i + 1
            while j < n and text[j] != '"':
                j += 2 if text[j] == '\\' else 1
            tokens.append((start, j + 1, unescape(text[i + 1:j])))
            i = j + 1
            continue
        i += 1
    run = []
    for tok in tokens:
        if run and re.fullmatch(r'\s*', text[run[-1][1]:tok[0]]):
            run.append(tok)
            continue
        if run:
            yield text[max(0, run[0][0] - 60):run[0][0]], ''.join(t[2] for t in run)
        run = [tok]
    if run:
        yield text[max(0, run[0][0] - 60):run[0][0]], ''.join(t[2] for t in run)


LOG_CALL = re.compile(r'(log::(info|warn|error|debug)|logUi|framedoubler::log::\w+)\(\s*"[^"]*",\s*(std::format\()?\s*$')


# Game identifiers, validation patterns and model instructions never appear as UI labels.
NON_UI = {
    'src/ui/GameCover.cpp': {'만자천홍', '파엠만자천홍', '파이어엠블렘만자천홍'},
    'src/ui/GameSubController.cpp': {'[가-힣]'},
    'src/ui/LiveGameCaptions.cpp': {'[가-힣]', ' 한국어 번역문만 출력하세요.'},
}
NATIVE_NAMES = {'日本語', '简', '简体中文', '繁', '繁體中文'}


def collect():
    found = {}

    def add(s, where, ctx=''):
        if s and s not in NON_UI.get(where, ()) and (HAN.search(s) or HANGUL.search(s)):
            found.setdefault((s, ctx), where)

    for f in sorted((ROOT / 'qml/FrameDoubler').rglob('*')):
        if f.suffix not in ('.qml', '.js'):
            continue
        for s, ctx in qml_strings(f.read_text(encoding='utf-8')):
            add(s, 'qml/' + f.name, ctx)
    cpp = list((ROOT / 'src/ui').rglob('*.cpp')) + list((ROOT / 'apps/framedoubler-qml').glob('*.cpp'))
    # The bridge's private state/default strings moved out of its translation
    # unit. Keep collecting exactly that source alongside its domain modules.
    cpp += [ROOT / 'src/ui/QmlPlayerBridge_p.h']
    # The live status words (正常 / 输出未达标 / ...) come from this header and
    # are shown through uiText() in the status bar.
    cpp += [ROOT / 'apps/framedoubler/ui/LiveStatusHistory.h']
    for d in ('engine', 'source', 'gfx', 'pipeline', 'sink', 'media', 'ngx', 'base'):
        cpp += list((ROOT / 'src' / d).rglob('*.cpp'))
        # Default member values (a status set in a class body) live in the headers.
        cpp += list((ROOT / 'include/framedoubler' / d).rglob('*.h'))
    for f in sorted(set(cpp)):
        rel = f.relative_to(ROOT).as_posix()
        source_text = f.read_text(encoding='utf-8', errors='replace')
        for m in CPP_DISAMBIGUATED.finditer(source_text):
            add(unescape(m.group(1)), rel, m.group(2))
        for before, value in cpp_literal_runs(source_text):
            # Log lines stay in the source language and are not catalogued.
            if LOG_CALL.search(before):
                continue
            add(value, rel)
    # These labels also occur after a separator or a signal name.
    for key in ('已导出的部分保留在：', '各段文件已保留：', '临时文件已保留：', '日志：',
                '{} → SDR色调映射', '{} → scRGB / 浮点'):
        add(key, 'src/ui/UiLanguage.cpp')
    return found


def placeholders(s):
    return len(re.findall(r'\{[^{}]*\}', s)), set(QT_ARGUMENT.findall(s))


def main():
    old = {}
    if CATALOG.exists():
        for e in json.loads(CATALOG.read_text(encoding='utf-8')).get('entries', []):
            old[(e['zh'], e.get('ctx', ''))] = e
    found = collect()
    entries = []
    for key in sorted(found):
        zh, ctx = key
        e = {'zh': zh}
        if ctx:
            e['ctx'] = ctx
        e['src'] = found[key]
        for lang in LANGS:
            e[lang] = old.get(key, {}).get(lang, '')
        if old.get(key, {}).get('note'):
            e['note'] = old[key]['note']
        entries.append(e)
    problems = 0
    missing = {lang: 0 for lang in LANGS}
    for e in entries:
        source = e['zh']
        braces, args = placeholders(source)
        for lang in LANGS:
            t = e[lang]
            if not t:
                if lang != 'zh-CN' or not HAN.search(source):
                    missing[lang] += 1
                    print(f'missing [{lang}] {e["src"]} {source[:72]!r}')
                continue
            if ((lang not in ('zh-CN', 'zh-TW', 'ja') and HAN.search(t) and source not in NATIVE_NAMES)
                    or (lang != 'ko' and HANGUL.search(t))):
                problems += 1
                print(f'unexpected script [{lang}] {source[:72]!r} -> {t[:72]!r}')
            translated_braces, translated_args = placeholders(t)
            if lang == 'tr':
                translated_args -= {'%' + n for n in PERCENT_VALUE.findall(source)} - args
            if (';;' in source and (t.count(';;') != source.count(';;')
                                    or re.findall(r'\(\*[^)]+\)', t) != re.findall(r'\(\*[^)]+\)', source))):
                problems += 1
                print(f'file filter mismatch [{lang}] {source!r} -> {t!r}')
            if translated_braces != braces or translated_args != args:
                problems += 1
                print(f'placeholder mismatch [{lang}] {e["zh"]!r} -> {t!r}')
    print(f'entries={len(entries)} dropped={sorted(set(old) - set(found))[:8]} missing={missing} translation problems={problems}')
    if '--check' in sys.argv:
        sys.exit(1 if problems or any(missing.values()) else 0)
    CATALOG.parent.mkdir(exist_ok=True)
    CATALOG.write_text(json.dumps({'entries': entries}, ensure_ascii=False, indent=1) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
