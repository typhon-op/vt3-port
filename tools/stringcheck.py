#!/usr/bin/env python3
"""Checks the launcher's string tables on the host, before aapt2 sees them.

Every locale must be complete and consistent with English: the same keys (except the brand names,
which are the same in every language by design), the same printf placeholders, no empty values, and
no apostrophe aapt2 would reject. A sentence left in English is reported too: that is what an
unfinished translation looks like, and it is invisible in the app until someone reads that screen.
Only prose is checked that way -- a label, a number, a controller letter or a product name may
legitimately read the same in every language, so those are left alone instead of being allowlisted
one by one.

    python3 tools/stringcheck.py            # summary, exit 0 only when everything passes
    python3 tools/stringcheck.py -v         # one line per problem

Wired into tools/hosttests.sh as the "strings" test.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RES = os.path.join(ROOT, "android", "game", "res")
LOCALES = ["ar", "de", "es", "fr", "it"]

# Names that are the product itself: the same in every language, so their absence from a translation
# is correct rather than missing.
BRAND = {"app_name", "title", "wordmark"}

# Values that are not words: numbers, sizes, controller letters, technical tokens. A translation that
# repeats them is right.
TOKEN = re.compile(r"^(?:[\d.%x×\s:+/-]*|[A-Z]{1,3}|[0-9]+p|[0-9]+x|SHA-256: %1\$s|ABI: %1\$s|"
                   r"Version: %1\$s|VT3\.exe|\.\.)$")

# What counts as prose rather than a label. Both parts matter: "Touchscreen controls: On" is three
# words and stays a label, and a one-word product name is short even when it is spelled out. A
# sentence someone actually reads has several words and some length to it.
PROSE_WORDS = 4
PROSE_CHARS = 30

# A printf placeholder: %s, %d, %1$s, %2$+.2f, %%, and the Android-escaped \' and \" forms.
PLACEHOLDER = re.compile(r"%(?:\d+\$)?[-+ 0-9.#]*[a-zA-Z%]")

# The translation is not expected: the string says so itself, or it is a brand name.
NOT_TRANSLATED = re.compile(r"<xliff|translatable=\"false\"")

checks = 0
fails = 0
verbose = "-v" in sys.argv


def report(ok, what):
    global checks, fails
    checks += 1
    if ok:
        return
    fails += 1
    if verbose or fails <= 40:
        print("FAIL " + what)


def load(path):
    """One locale's table: key -> (attributes, value)."""
    text = open(path, encoding="utf-8").read()
    return {k: (attrs, v) for k, attrs, v in
            re.findall(r'<string name="([^"]+)"([^>]*)>(.*?)</string>', text, re.S)}


def is_prose(value):
    """True when a value is a sentence to translate, not a label, a token or a name."""
    words = re.sub(r"<[^>]+>", " ", value).split()
    return len(words) >= PROSE_WORDS and len(value.strip()) >= PROSE_CHARS


def main():
    en_path = os.path.join(RES, "values", "strings.xml")
    en = {k: (attrs, v) for k, attrs, v in
          re.findall(r'<string name="([^"]+)"([^>]*)>(.*?)</string>',
                     open(en_path, encoding="utf-8").read(), re.S)}
    report(bool(en), "the English table parses")

    for key, (attrs, value) in en.items():
        report(value.strip() != "", "en: %s is not empty" % key)
        report(not re.search(r"(?<!\\)'", value), "en: %s has no bare apostrophe" % key)

    for loc in LOCALES:
        path = os.path.join(RES, "values-" + loc, "strings.xml")
        report(os.path.isfile(path), "%s: strings.xml exists" % loc)
        if not os.path.isfile(path):
            continue
        table = {k: (attrs, v) for k, attrs, v in
                 re.findall(r'<string name="([^"]+)"([^>]*)>(.*?)</string>',
                            open(path, encoding="utf-8").read(), re.S)}

        for key in en:
            if key in table or key in BRAND:
                continue
            report(False, "%s: %s is missing" % (loc, key))
        for key in table:
            report(key in en, "%s: %s is not in English (stale key)" % (loc, key))

        for key, (attrs, value) in table.items():
            if key not in en:
                continue
            report(value.strip() != "", "%s: %s is not empty" % (loc, key))
            report(not re.search(r"(?<!\\)'", value), "%s: %s has no bare apostrophe" % (loc, key))

            want = sorted(PLACEHOLDER.findall(en[key][1]))
            got = sorted(PLACEHOLDER.findall(value))
            report(want == got, "%s: %s keeps its placeholders (%s vs %s)"
                   % (loc, key, want, got))

            # A sentence left in English is an unfinished translation. A label, a token or a name
            # that reads the same in both languages is not checked, because it is allowed to.
            if key in BRAND or NOT_TRANSLATED.search(attrs) or TOKEN.match(en[key][1].strip()):
                continue
            if is_prose(en[key][1]) and value == en[key][1]:
                report(False, "%s: %s is still the English sentence" % (loc, key))

        # Arabic is the right-to-left locale: a translated sentence has to contain Arabic letters.
        if loc == "ar":
            for key, (attrs, value) in table.items():
                if key in BRAND or key not in en or NOT_TRANSLATED.search(attrs):
                    continue
                if TOKEN.match(en[key][1].strip()) or not is_prose(en[key][1]):
                    continue
                if not re.search(r"[\u0600-\u06FF]", value):
                    report(False, "ar: %s has no Arabic text" % key)

    print("%d checks, %d failure(s)" % (checks, fails))
    return 0 if fails == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
