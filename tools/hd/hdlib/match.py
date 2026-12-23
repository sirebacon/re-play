"""Finds each original's file in a pack. Knows nothing about what the files are (see kinds)."""
import hashlib
import multiprocessing
import os
from . import kinds

OFFERED = 4                     # the choices kept for the review page
_job = {}                       # what the forked or spawned workers share


def _init(job):
    _job.update(job)


def _fingerprint(path):
    return _job["kind"].fingerprint(path)


def _signature(path):
    fp = _fingerprint(path)
    return None if fp is None else _job["kind"].signature(fp)


def _digest(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def _match_one(i):
    kind = _job["kind"]
    key, path, fp = _job["originals"][i]
    item = {"kind": kind.name, "key": key, "candidates": []}
    if fp is None:
        raise ValueError(f"{path}: unreadable original")
    if kind.is_blank(fp):
        item["status"] = "blank"
        return item
    pack = _job["pack"]
    near = sorted(range(len(pack)), key=lambda j: (kind.distance(fp, pack[j][2]), pack[j][0]))[:kind.shortlist]
    found = sorted(((kind.score(fp, pack[j][2]), pack[j][0], pack[j][1], pack[j][2]) for j in near), key=lambda r: (-r[0], r[1]))
    found = [r for r in found if r[0] >= kind.offer][:OFFERED]
    close = len(found) > 1 and found[0][0] - found[1][0] < kind.margin
    if close and kind.prefer(path, found[0][2], found[1][2]):
        found[0], found[1] = found[1], found[0]
    item["candidates"] = [{"path": rel, "score": round(s, 4), "signature": kind.signature(f)} for s, rel, _, f in found]
    best = max((r[0] for r in found), default=0)
    item["status"] = ("none" if not found else "weak" if best < kind.likely else "lookalike" if close
                      else "likely" if best < kind.sure else "sure")
    return item


def _pool(jobs, job):
    return multiprocessing.Pool(jobs or max(1, (os.cpu_count() or 2) - 1), _init, (job,))


def signatures(kind, paths, jobs=None):
    """Each file's signature, or None for one that can't be read."""
    with _pool(jobs, {"kind": kind}) as p:
        return p.map(_signature, paths, 8)


def match_kind(project, kind, jobs=None):
    """([item], [unreadable pack file], pack files looked at)"""
    originals, rels = project.original_files(kind), project.pack_files(kind)
    if not originals:
        raise ValueError(f"no {kind.name} originals in {project.originals}")
    paths = [project.pack_path(r) for r in rels]
    with _pool(jobs, {"kind": kind}) as p:
        ofp = p.map(_fingerprint, [o[1] for o in originals], 8)
        digests = p.map(_digest, paths, 8)
        # The same file under two names is one choice, not a look-alike: the first name stands for it.
        first = {}
        for i, d in enumerate(digests):
            first.setdefault(d, i)
        keep = sorted(first.values())
        pfp = p.map(_fingerprint, [paths[i] for i in keep], 8)
    bad = [rels[i] for i, f in zip(keep, pfp) if f is None]
    job = {"kind": kind, "originals": [(k, p, f) for (k, p), f in zip(originals, ofp)],
           "pack": [(rels[i], paths[i], f) for i, f in zip(keep, pfp) if f is not None]}
    with _pool(jobs, job) as p:
        return p.map(_match_one, range(len(originals)), 8), bad, len(rels)




def match(project, jobs=None):
    items, summary = [], {}
    for name in project.kinds:
        got, bad, looked = match_kind(project, kinds.get(name), jobs)
        items += got
        summary[name] = {"files": looked, "unreadable": bad}
    project.save_matches({"format": 1, "kinds": summary, "items": items})
    return items
