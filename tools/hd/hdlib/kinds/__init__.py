"""The kinds of asset a pack can replace. A module here with a KIND is a kind: adding a file adds one.

Nothing outside this folder knows what a kind's files are: the matcher, the review page, the map and the
check work only through Kind."""
import importlib
import pkgutil


class Kind:
    name = ""                   # the map's kind, as the game's HD code names it
    original_exts = ()          # what the originals exporter writes
    pack_exts = ()              # what a pack may hold, best first
    # The least score to take a match without asking, to suggest it, and to offer it at all.
    sure, likely, offer = 0.90, 0.80, 0.60
    margin = 0.01               # a runner-up this near the best is a look-alike: a person chooses
    shortlist = 12              # originals are scored in full against this many of the nearest

    def fingerprint(self, path):
        """What is compared, read once a file (in a worker process, so it must pickle). None: unreadable."""
        raise NotImplementedError

    def is_blank(self, fp):
        """An original with nothing to match (a black picture): it is kept."""
        return False

    def distance(self, a, b):
        """A cheap distance, for the shortlist."""
        raise NotImplementedError

    def score(self, a, b):
        """How alike two are: 1 the same, 0 or less unrelated."""
        raise NotImplementedError

    def prefer(self, original, first, second):
        """Of two look-alikes' paths, whether the second suits the original better. Only a suggestion."""
        return False

    def signature(self, fp):
        """A short text for one file, to notice later that a pack's update changed what it shows."""
        raise NotImplementedError

    def signature_near(self, a, b):
        return a == b

    def label(self, key):
        """A key as the review page says it."""
        return key

    def preview(self, path):
        """(mime type, bytes) a browser can show: image/*, video/*, audio/* or model/gltf-binary."""
        raise NotImplementedError


_kinds = {}


def register(kind):
    if not kind.name or kind.name in _kinds:
        raise ValueError(f"kind {kind.name!r}: no name, or already known")
    _kinds[kind.name] = kind


def get(name):
    if name not in _kinds:
        raise ValueError(f"no kind {name!r} (known: {', '.join(sorted(_kinds))})")
    return _kinds[name]


def names():
    return sorted(_kinds)


for _m in sorted(m.name for m in pkgutil.iter_modules(__path__)):
    _k = getattr(importlib.import_module(f"{__name__}.{_m}"), "KIND", None)
    if _k:
        register(_k)
