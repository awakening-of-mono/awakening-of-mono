"""MkDocs hook: the teaching pictures (assets/media/docs/learn) load when the reader scrolls near them.

An attribute list in the Markdown would do the same, but GitHub shows it as text.
"""
import re

IMG = re.compile(r'<img (?![^>]*\bloading=)(?=[^>]*/media/docs/learn/)')


def on_page_content(html, **_):
    return IMG.sub('<img loading="lazy" ', html)
