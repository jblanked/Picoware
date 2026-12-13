"""Check the offline guide without a network connection or third-party packages."""
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import unquote, urlsplit

root = Path(__file__).resolve().parents[1] / "help"
pages = sorted(root.glob("*.html"))
ids = {}
links = []
images = set()


class Article(HTMLParser):
    def handle_starttag(self, tag, attrs):
        values = dict(attrs)
        if "id" in values:
            ids[page].add(values["id"])
        if tag in ("a", "img"):
            target = urlsplit(values["href" if tag == "a" else "src"])
            assert not target.scheme and not target.netloc, (page, target)
            path = (page.parent / unquote(target.path)).resolve() if target.path else page
            assert root in path.parents and path.is_file(), (page, target)
            if tag == "img":
                assert path.read_bytes().startswith(b"\x89PNG\r\n\x1a\n"), path
                images.add(path)
            else:
                links.append((page, path, target.fragment))


for page in pages:
    ids[page] = set()
    Article().feed(page.read_text(encoding="utf-8"))
for source, dest, fragment in links:
    assert not fragment or fragment in ids[dest], (source, dest, fragment)
assert set(pages[1:]) <= {dest for source, dest, _ in links if source == pages[0]}
print(len(pages), "articles,", len(links), "links,", len(images), "images")
