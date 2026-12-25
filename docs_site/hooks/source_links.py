"""MkDocs hook: turns the generated `aom-src:<path>#<name>` links into links to the function's line on GitHub.

The committed pages carry only the file and the name, so they do not change when lines move; the line is found at
build time from the `// UPGRADED: mods -- <name> is hookable` mark, and the link is pinned to the commit built.
`extra.source_repo` in mkdocs.yml names the repository; empty, the links are dropped.
"""
import os
import re
import subprocess

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), '..', '..'))
LINK = re.compile(r'href="aom-src:([^"#]+)#([^"]+)"')
_lines = {}
_base = None


def on_config(config):
    global _base
    repo = (config.get('extra') or {}).get('source_repo') or ''
    if not repo:
        _base = ''
        return config
    try:
        ref = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    except (OSError, subprocess.CalledProcessError):
        ref = 'main'
    _base = '%s/blob/%s/' % (repo.rstrip('/'), ref)
    return config


def line_of(path, name):
    if path not in _lines:
        found = {}
        try:
            with open(os.path.join(ROOT, path), encoding='utf-8', errors='replace') as f:
                for i, text in enumerate(f, 1):
                    m = re.search(r'// UPGRADED: mods -- (\S+) is hookable', text)
                    if m:
                        found.setdefault(m.group(1), i + 1)
        except OSError:
            pass
        _lines[path] = found
    return _lines[path].get(name)


def on_page_markdown(markdown, page, config, files):
    if 'aom-src:' not in markdown:
        return markdown

    def repl(m):
        if not _base:
            return 'hidden'
        line = line_of(m.group(1), m.group(2))
        return 'href="%s%s%s"' % (_base, m.group(1), '#L%d' % line if line else '')

    return LINK.sub(repl, markdown)
