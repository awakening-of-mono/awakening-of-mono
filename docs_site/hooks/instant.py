"""MkDocs hook: Material's instant navigation (navigation.instant in mkdocs.yml) only when site_url is set.

Material swaps in only the pages its sitemap.xml lists, and MkDocs lists pages there only under site_url (mkdocs serve
sets it to its own address). Without it no link is swapped, yet the feature still refetches and swaps the page on its
first link to a heading, so it is dropped and every link loads its page whole, as before.
"""


def on_config(config):
    if not config.site_url:
        features = config.theme['features']
        features[:] = [f for f in features if not f.startswith('navigation.instant')]
    return config
