#!/usr/bin/env python3
"""What there is to translate on the site, and whether each language has it.

    python web/tools/i18n.py            writes web/lang/en.json (the list) and says what each language misses
    python web/tools/i18n.py --missing de    prints the missing phrases of one language as JSON

The keys are the English text, made the same way as web/lib/i18n.js makes them.
"""
import glob
import html.parser
import json
import os
import re
import sys

WEB = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LANGS = ['es', 'de', 'pl', 'cs', 'ru', 'it', 'fr', 'tr']
SKIP = {'script', 'style', 'code', 'pre', 'svg', 'textarea', 'noscript'}
VOID = {'area', 'base', 'br', 'col', 'embed', 'hr', 'img', 'input', 'link', 'meta', 'source', 'track', 'wbr'}
ATTRS = ['title', 'aria-label', 'alt', 'placeholder']
# the app categories: data (web/lib/appinfo.js, the apps' manifests), shown as headings
CATEGORIES = ['Home screens', 'Tools', 'Listen', 'Digital', 'Data', 'Games', 'Bluetooth', 'Other']


class Node:
    def __init__(self, tag, attrs):
        self.tag, self.attrs, self.kids = tag, attrs, []

    def skipped(self):
        return self.tag in SKIP or self.attrs.get('translate') == 'no'


class Tree(html.parser.HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.root = Node('root', {})
        self.stack = [self.root]

    def handle_starttag(self, tag, attrs):
        n = Node(tag, {k: v or '' for k, v in attrs})
        if tag in ('p', 'li', 'option') and self.stack[-1].tag == tag:
            self.stack.pop()
        self.stack[-1].kids.append(n)
        if tag not in VOID:
            self.stack.append(n)

    def handle_startendtag(self, tag, attrs):
        self.stack[-1].kids.append(Node(tag, {k: v or '' for k, v in attrs}))

    def handle_endtag(self, tag):
        for i in range(len(self.stack) - 1, 0, -1):
            if self.stack[i].tag == tag:
                del self.stack[i:]
                return

    def handle_data(self, data):
        self.stack[-1].kids.append(data)


def squash(s):
    # JavaScript's \s: the no-break space too, which Python's \s also covers
    return re.sub(r'\s+', ' ', s).strip()


def key_of(node):
    count = [0]

    def walk(n):
        out = ''
        for c in n.kids:
            if isinstance(c, str):
                out += c
            else:
                i = count[0]
                count[0] += 1
                inner = '' if c.skipped() else walk(c)
                out += '<%d>%s</%d>' % (i, inner, i) if inner else '<%d/>' % i
        return out
    return squash(walk(node))


def wordy(s):
    """Worth translating: it has a word that is not just a number or a unit."""
    return bool(re.search(r'[A-Za-z]{2}', re.sub(r'</?\d+/?>', '', s)))


def from_node(n, keys, top=False):
    if not top and n.skipped():
        return
    for a in ATTRS:
        v = squash(n.attrs.get(a, ''))
        if v and wordy(v):
            keys.setdefault(v)
    if any(isinstance(c, str) and c.strip() for c in n.kids):
        k = key_of(n)
        if wordy(k):
            keys.setdefault(k)
            return                                   # the whole sentence; its elements are inside the key
    for c in n.kids:
        if not isinstance(c, str):
            from_node(c, keys)


def find(n, tag):
    if n.tag == tag:
        return n
    for c in n.kids:
        if not isinstance(c, str):
            got = find(c, tag)
            if got:
                return got
    return None


def from_html(path, keys):
    t = Tree()
    with open(path, encoding='utf-8') as f:
        t.feed(f.read())
    title = find(t.root, 'title')
    if title:
        keys.setdefault(squash(''.join(title.kids)))
    from_node(find(t.root, 'body'), keys, top=True)


# t`text ${a}`, t('text'), t("text")
CALL = re.compile(r"""(?<![\w.$])t(?:`((?:\\.|\$\{(?:[^{}`]|\{[^{}]*\}|`[^`]*`)*\}|[^`\\])*)`|\(\s*'((?:\\.|[^'\\])*)'\s*[,)]|\(\s*"((?:\\.|[^"\\])*)"\s*[,)])""")
HOLE = re.compile(r'\$\{(?:[^{}`]|\{[^{}]*\}|`[^`]*`)*\}')


def unescape(s):
    return re.sub(r'\\(u[0-9a-fA-F]{4}|.)', lambda m: chr(int(m[1][1:], 16)) if len(m[1]) > 1 else
                  {'n': '\n', 't': '\t'}.get(m[1], m[1]), s)


def from_code(text, keys):
    for m in CALL.finditer(text):
        if m[1] is not None:
            n = iter(range(100))
            keys.setdefault(unescape(HOLE.sub(lambda _: '{%d}' % next(n), m[1])))
            from_code(m[1], keys)                  # a t('...') inside a ${} of this one
        else:
            keys.setdefault(unescape(m[2] if m[2] is not None else m[3]))


def from_js(path, keys):
    with open(path, encoding='utf-8') as f:
        from_code(f.read(), keys)


def phrases():
    keys = {}
    for p in sorted(glob.glob(os.path.join(WEB, '*.html'))):
        from_html(p, keys)
    for p in sorted(glob.glob(os.path.join(WEB, '*.js')) + glob.glob(os.path.join(WEB, 'lib', '*.js'))):
        if os.path.basename(p) not in ('i18n.js', 'wasi.js'):
            from_js(p, keys)
    for k in ['Language', *CATEGORIES]:
        keys.setdefault(k)
    return list(keys)


def load(code):
    path = os.path.join(WEB, 'lang', code + '.json')
    if not os.path.exists(path):
        return {}
    with open(path, encoding='utf-8') as f:
        return json.load(f)


def marks(s):
    return sorted(re.findall(r'\{\d+\}|</?\d+/?>', s))


def problems(code, keys):
    d = load(code)
    missing = [k for k in keys if not d.get(k)]
    broken = [k for k in keys if d.get(k) and marks(d[k]) != marks(k)]
    old = [k for k in d if k not in set(keys)]
    return missing, broken, old


def dump(path, value):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(value, f, ensure_ascii=False, indent=0)
        f.write('\n')


def main():
    keys = phrases()
    if len(sys.argv) > 2 and sys.argv[1] == '--missing':
        sys.stdout.reconfigure(encoding='utf-8')
        print(json.dumps(problems(sys.argv[2], keys)[0], ensure_ascii=False, indent=0))
        return
    dump(os.path.join(WEB, 'lang', 'en.json'), keys)
    print('%d phrases' % len(keys))
    for code in LANGS:
        missing, broken, old = problems(code, keys)
        print('%s: %d missing, %d broken, %d no longer used' % (code, len(missing), len(broken), len(old)))


if __name__ == '__main__':
    main()
