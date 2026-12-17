#!/usr/bin/env python3
"""Checks the translations of the web interface and the firmware.

Usage:  python3 scripts/i18n_check.py [--keys]

Web interface (web/i18n/<code>.json): lists texts of web/index.html that a dictionary lacks and
entries that are no longer used. Texts are found in:
  * elements with data-t (their inner HTML, whitespace collapsed)
  * placeholder, aria-label, title and alt attributes
  * the first argument of t(...) in the script (every string literal in it)
  * the time zone labels (TZ), market categories (CAT) and the screen names and descriptions
    from src/screens/registry.cpp, which the page translates at run time
--keys prints all texts (to start a new language file).

Firmware (src/i18n/lang_<code>.cpp): lists ids that a language does not translate. Those fall
back to English, which is fine for a start but shown here as a reminder.

Widgets (src/widgets/<name>/*.cpp): lists, per widget and firmware language, the texts it does
not translate (also a reminder only), and reports widgets whose English list does not start
with NAME and DESC (an error; the build fails on it too).

Exit code 1 if a web dictionary misses texts.
"""
import glob
import json
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
HTML = os.path.join(ROOT, "web", "index.html")


def norm(s):
    return re.sub(r"\s+", " ", s).strip()


class Collector:
    """Minimal HTML scan: inner HTML of data-t elements and translatable attributes."""

    def __init__(self, html):
        self.keys = set()
        markup, script = html.split("<script>", 1)
        markup = re.sub(r"<!--.*?-->", "", markup, flags=re.S)
        self.scan_markup(markup)
        self.scan_script(script)

    def scan_markup(self, html):
        for m in re.finditer(r"<(\w+)([^>]*?)\sdata-t(?:=\"[^\"]*\")?([^>]*)>", html):
            tag = m.group(1)
            # find the matching close tag (data-t elements contain no element of the same name)
            end = html.find(f"</{tag}>", m.end())
            self.keys.add(norm(html[m.end():end]))
        for m in re.finditer(r'\s(?:placeholder|aria-label|title|alt)="([^"$]*)"', html):
            if m.group(1):
                self.keys.add(m.group(1))

    def scan_script(self, js):
        # first argument of every t( call; nested calls are found on their own
        for m in re.finditer(r"(?<![\w.$])t\(", js):
            i, depth, q, arg = m.end(), 0, None, ""
            while i < len(js):
                c = js[i]
                if q:
                    if c == "\\":
                        arg += js[i:i + 2]
                        i += 2
                        continue
                    if c == q:
                        q = None
                elif c in "\"'`":
                    q = c
                elif c in "([{":
                    depth += 1
                elif c in ")]}":
                    if depth == 0:
                        break
                    depth -= 1
                elif c == "," and depth == 0:
                    break
                arg += c
                i += 1
            arg = re.sub(r"(?<![\w.$])t\([^()]*\)", "", arg)  # nested t(...) is counted separately
            for s in re.findall(r'"((?:[^"\\]|\\.)*)"', arg):
                self.keys.add(s.encode().decode("unicode_escape").encode("latin-1").decode("utf-8"))
        tz = re.search(r"const TZ=\[(.*?)\];", js, re.S).group(1)
        self.keys.update(re.findall(r'\["[^"]*","[^"]*","([^"]*)"\]', tz))
        cat = re.search(r"const CAT=\{(.*?)\};", js).group(1)
        self.keys.update(re.findall(r':"([^"]*)"', cat))
        reg = open(os.path.join(ROOT, "src", "screens", "registry.cpp"), encoding="utf-8").read()
        for name, desc in re.findall(r'\{"\w+",\s*"([^"]*)",\s*"([^"]*)",', reg):
            self.keys.update([name, desc])
        self.keys.discard("")


def firmware_report():
    master = open(os.path.join(ROOT, "src", "i18n", "strings.h"), encoding="utf-8").read()
    ids = re.findall(r"X\((\w+),", master)
    for path in sorted(glob.glob(os.path.join(ROOT, "src", "i18n", "lang_*.cpp"))):
        code = os.path.basename(path)[5:-4]
        if code == "en":
            continue
        text = open(path, encoding="utf-8").read()
        have = set(re.findall(r"X\((\w+),", text))
        missing = [i for i in ids if i not in have]
        unknown = sorted(have - set(ids))
        print(f"firmware {code}: {len(ids) - len(missing)}/{len(ids)} translated")
        for i in missing:
            print(f"  missing  {i}")
        for i in unknown:
            print(f"  unknown  {i}")


def widget_report():
    """Returns False if a widget breaks a rule."""
    langs = [os.path.basename(p)[5:-4] for p in sorted(glob.glob(os.path.join(ROOT, "src", "i18n", "lang_*.cpp")))]
    ok = True
    for path in sorted(glob.glob(os.path.join(ROOT, "src", "widgets", "*", "*.cpp"))):
        src = open(path, encoding="utf-8").read()
        en = re.search(r"WIDGET_TEXTS\((\w+)\)", src)
        if not en:
            continue
        name = os.path.relpath(path, ROOT)
        # body of every "#define LIST(X) ..." (continued lines)
        lists = {}
        for m in re.finditer(r"#define (\w+)\(X\)((?:[^\n]*\\\n)*[^\n]*)", src):
            lists[m.group(1)] = re.findall(r"X\((\w+),", m.group(2))
        ids = lists.get(en.group(1), [])
        if ids[:2] != ["NAME", "DESC"]:
            print(f"widget {name}: the English list must start with NAME and DESC")
            ok = False
        tr = {c: lists.get(l, []) for c, l in re.findall(r"WIDGET_TRANSLATION\((\w+),\s*(\w+)\)", src)}
        for code in langs:
            if code == "en":
                continue
            have = tr.get(code, [])
            missing = [i for i in ids if i not in have]
            print(f"widget {name} {code}: {len(ids) - len(missing)}/{len(ids)} translated")
            for i in missing:
                print(f"  missing  {i}")
    return ok


def main():
    keys = Collector(open(HTML, encoding="utf-8").read()).keys
    if "--keys" in sys.argv:
        print(json.dumps({k: "" for k in sorted(keys, key=str.lower)}, ensure_ascii=False, indent=2))
        return 0
    bad = False
    for path in sorted(glob.glob(os.path.join(ROOT, "web", "i18n", "*.json"))):
        code = os.path.basename(path)[:-5]
        d = {k: v for k, v in json.load(open(path, encoding="utf-8")).items() if not k.startswith("_")}
        missing = sorted(k for k in keys if not d.get(k))
        unused = sorted(k for k in d if k not in keys)
        print(f"web {code}: {len(keys) - len(missing)}/{len(keys)} translated, {len(unused)} unused")
        for k in missing:
            print(f"  missing  {k}")
        for k in unused:
            print(f"  unused   {k}")
        bad |= bool(missing)
    firmware_report()
    bad |= not widget_report()
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
