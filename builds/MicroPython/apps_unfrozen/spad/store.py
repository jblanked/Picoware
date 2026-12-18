# Plain-JSON song storage on the SD card. `st` is picoware's Storage (or a fake in tests).
#
# Two habits of the PicoCalc's card driver shape this file. The desktop simulator has
# neither, so tests/devicecard.py imitates both:
#  - A folder the PicoCalc creates is only set up for 16 slots. "." and ".." take
#    two, and every file or folder in it takes two more (three if its name is over 13
#    characters). With 6 short-named entries two slots stay empty, and the first of
#    them is the folder's end mark. A 7th entry uses that up: the driver then reads
#    on into whatever old data lies behind, and files can be lost. So whatever a song
#    can grow (sections, tabs, history) is spread over numbered sub-folders of at most
#    6 files each. songs/, ideas/ and exports/ hold more than that, so they must be
#    made on a computer (tools/install-to-sd.sh does it).
#  - Listing a folder also returns "." and "..", and removing ".." empties the
#    parent folder. Nothing a listing returns is removed unchecked: see _ls().
ROOT = "/picoware/songpad"
PER = 6             # entries a folder made by the PicoCalc holds safely
BUCKETS = "012345"  # sub-folders of a song's sections/ and tabs/ folders
FULL = PER * len(BUCKETS)  # sections, and tabs, one song can hold
DEFAULTS = {"anim": "smooth", "theme": 0, "uisound": 0, "click": 1, "inst": 1}


def _js():
    try:
        import ujson as js
    except ImportError:
        import json as js
    return js


def _rid(n=3):
    try:
        from os import urandom
        return "".join("%02x" % b for b in urandom(n))
    except Exception:
        import random
        return "".join("%02x" % random.randint(0, 255) for _ in range(n))


def _sig(text):
    import hashlib
    h = hashlib.sha256(text.encode()).digest()
    return "".join("%02x" % b for b in h[:8])


class Store:
    def __init__(self, st, root=ROOT):
        self.st = st
        self.root = root
        self._last = {}  # path -> last JSON written (skip identical writes, saves SD wear)
        self._mk(root)
        self._mk(root + "/songs")
        self._mk(root + "/ideas")
        self._mk(root + "/exports")

    def _mk(self, path):
        if not self.st.exists(path):
            parts = path.strip("/").split("/")
            cur = ""
            for p in parts:
                cur += "/" + p
                if not self.st.exists(cur):
                    self.st.mkdir(cur)

    def read_json(self, path, default=None):
        try:
            if not self.st.exists(path):
                return default
            raw = self.st.read(path)
            if isinstance(raw, bytes):
                raw = raw.decode()
            if not raw:
                return default
            return _js().loads(raw)
        except Exception:
            return default

    def write_json(self, path, obj):
        s = _js().dumps(obj)
        if self._last.get(path) == s:
            return True
        ok = bool(self.st.write(path, s))
        if ok:
            self._last[path] = s
        return ok

    def write_text(self, path, text):
        return bool(self.st.write(path, text))

    def _ls(self, path):
        """Names in a folder, without the "." and ".." the PicoCalc lists as well."""
        return [n for n in self.st.listdir(path) if n != "." and n != ".."]

    def _drop(self, path):
        """Remove one file (fine if it is not there)."""
        try:
            self.st.remove(path)
        except Exception:
            pass
        self._last.pop(path, None)

    def _wipe(self, d):
        """Remove one of a song's folders with all that is in it: files, and numbered
        sub-folders of files (nothing lies deeper)."""
        if not self.st.exists(d):
            return
        for name in self._ls(d):
            p = d + "/" + name
            if "." in name:  # a file: every file here ends in .json
                self._drop(p)
            else:
                for f in self._ls(p):
                    self._drop(p + "/" + f)
                self.st.rmdir(p)
        self.st.rmdir(d)

    # ---- songs -------------------------------------------------------
    def _sd(self, sid):
        return "%s/songs/%s" % (self.root, sid)

    def index(self):
        return self.read_json(self.root + "/index.json", [])

    def _save_index(self, idx):
        self.write_json(self.root + "/index.json", idx)

    def songs(self):
        """Index in display order: pinned songs first, then oldest to newest."""
        idx = self.index()
        return [e for e in idx if e.get("p")] + [e for e in idx if not e.get("p")]

    def set_pin(self, sid, on):
        idx = self.index()
        for e in idx:
            if e["id"] == sid:
                if on:
                    e["p"] = 1
                else:
                    e.pop("p", None)
        self._save_index(idx)

    # ---- settings + setlists (single files: no folders made on the device) ----
    def settings(self):
        cfg = dict(DEFAULTS)
        got = self.read_json(self.root + "/settings.json", {})
        if isinstance(got, dict):
            cfg.update(got)
        return cfg

    def save_settings(self, cfg):
        return self.write_json(self.root + "/settings.json", cfg)

    def sets(self):
        got = self.read_json(self.root + "/sets.json", [])
        return got if isinstance(got, list) else []

    def save_sets(self, sets):
        return self.write_json(self.root + "/sets.json", sets)

    def new_set(self, name):
        sets = self.sets()
        st = {"id": "l" + _rid(2), "name": name or "Set", "songs": []}
        sets.append(st)
        self.save_sets(sets)
        return st

    def new_song(self, title, key="C", mode="major"):
        idx = self.index()
        sid = "s" + _rid()
        while any(e["id"] == sid for e in idx):
            sid = "s" + _rid()
        song = {"v": 1, "id": sid, "title": title or "Untitled", "key": key, "mode": mode,
                "tempo": 100, "time": "4/4", "capo": 0, "order": [], "tabs": [],
                "tags": [], "rev": 1}
        d = self._sd(sid)
        self._mk(d)
        self._mk(d + "/sections")
        self._mk(d + "/tabs")
        self.write_json(d + "/song.json", song)
        idx.append({"id": sid, "t": song["title"]})
        self._save_index(idx)
        return song

    def load_song(self, sid):
        return self.read_json(self._sd(sid) + "/song.json")

    def save_song(self, song):
        song["rev"] = song.get("rev", 0) + 1
        ok = self.write_json(self._sd(song["id"]) + "/song.json", song)
        idx = self.index()
        for e in idx:
            if e["id"] == song["id"] and e["t"] != song["title"]:
                e["t"] = song["title"]
                self._save_index(idx)
        return ok

    def save_song_quiet(self, song):
        """Autosave path: same as save_song but only bumps rev when content changed."""
        return self.write_json(self._sd(song["id"]) + "/song.json", song)

    def delete_song(self, sid):
        d = self._sd(sid)
        for sub in ("sections", "tabs", "history"):
            self._wipe(d + "/" + sub)
        self._drop(d + "/song.json")
        self.st.rmdir(d)
        self._save_index([e for e in self.index() if e["id"] != sid])
        sets = self.sets()
        if any(sid in st["songs"] for st in sets):
            for st in sets:
                st["songs"] = [x for x in st["songs"] if x != sid]
            self.save_sets(sets)

    def duplicate_song(self, sid):
        """Copy a song with its sections and tabs (not its history). Returns the copy."""
        src = self.load_song(sid)
        if not src:
            return None
        new = self.new_song((src["title"] + " copy")[:40], src.get("key", "C"), src.get("mode", "major"))
        for k in ("tempo", "time", "capo", "tags"):
            if k in src:
                new[k] = src[k]
        # The copy gets ids of its own, so its files are laid out the safe way even
        # when the original is from before 1.4.
        ids = {}
        for cid in src["order"]:
            if cid in ids:
                continue
            sec = self.load_section(sid, cid)
            fresh = self._new_id(new["id"], "sections", "c") if sec else None
            if fresh:
                sec["id"] = ids[cid] = fresh
                self.save_section(new["id"], sec)
        new["order"] = [ids[c] for c in src["order"] if c in ids]  # repeats stay repeats
        new["tabs"] = []
        for tid in src["tabs"]:
            t = self.load_tab(sid, tid)
            fresh = self._new_id(new["id"], "tabs", "t") if t else None
            if fresh:
                t["id"] = fresh
                self.save_tab(new["id"], t)
                new["tabs"].append(fresh)
        self.save_song(new)
        return new

    # ---- sections / tabs --------------------------------------------
    def _item(self, song_id, kind, iid):
        """File of a section (kind "sections") or tab ("tabs"). Ids made since 1.4 are
        6 characters and the second one names their sub-folder; older ids are 5
        characters and their files sit directly in the folder."""
        d = "%s/%s" % (self._sd(song_id), kind)
        if len(iid) > 5:
            return "%s/%s/%s.json" % (d, iid[1], iid)
        return "%s/%s.json" % (d, iid)

    def _mk_for(self, song_id, kind, iid):
        """Make sure the sub-folder an id belongs in exists."""
        if len(iid) > 5:
            self._mk("%s/%s/%s" % (self._sd(song_id), kind, iid[1]))

    def _new_id(self, song_id, kind, letter):
        """A fresh id for a section or tab, in the first sub-folder that has room for
        one more file. None when every sub-folder is full (FULL files)."""
        d = "%s/%s/" % (self._sd(song_id), kind)
        for c in BUCKETS:
            if not self.st.exists(d + c):
                self._mk(d + c)
            elif len(self._ls(d + c)) >= PER:  # counts the files really there
                continue
            iid = letter + c + _rid(2)
            while self.st.exists(self._item(song_id, kind, iid)):
                iid = letter + c + _rid(2)
            return iid
        return None

    def new_section(self, song, typ="verse"):
        """A new, empty section at the end of the song. None if the song is full."""
        sid = self._new_id(song["id"], "sections", "c")
        if not sid:
            return None
        sec = {"id": sid, "type": typ, "label": typ[:1].upper() + typ[1:], "lines": [{"t": "", "c": []}]}
        self.save_section(song["id"], sec)
        song["order"].append(sid)
        return sec

    def load_section(self, song_id, sec_id):
        return self.read_json(self._item(song_id, "sections", sec_id))

    def save_section(self, song_id, sec):
        return self.write_json(self._item(song_id, "sections", sec["id"]), sec)

    def delete_section(self, song, sec_id):
        self._drop(self._item(song["id"], "sections", sec_id))
        song["order"] = [s for s in song["order"] if s != sec_id]

    def load_sections(self, song):
        out = {}
        for sid in song["order"]:
            if sid not in out:
                s = self.load_section(song["id"], sid)
                if s:
                    out[sid] = s
        return out

    def new_tab(self, song, tab):
        """Add `tab` to the song. None if the song is full."""
        tid = self._new_id(song["id"], "tabs", "t")
        if not tid:
            return None
        tab["id"] = tid
        tab.setdefault("name", tab["inst"][:1].upper() + tab["inst"][1:])
        self.save_tab(song["id"], tab)
        song["tabs"].append(tid)
        return tab

    def load_tab(self, song_id, tid):
        return self.read_json(self._item(song_id, "tabs", tid))

    def save_tab(self, song_id, tab):
        return self.write_json(self._item(song_id, "tabs", tab["id"]), tab)

    def delete_tab(self, song, tid):
        self._drop(self._item(song["id"], "tabs", tid))
        song["tabs"] = [t for t in song["tabs"] if t != tid]

    def load_tabs(self, song):
        out = {}
        for tid in song["tabs"]:
            t = self.load_tab(song["id"], tid)
            if t:
                out[tid] = t
        return out

    # ---- revision history ---------------------------------------------
    # history/index.json lists the revisions, oldest first. Their contents sit in a
    # ring of MAX_REV files, 5 to a sub-folder (history/0/r0.json ... history/3/
    # r19.json): revision number `seq` uses place seq % MAX_REV, so a new revision
    # overwrites the one that just dropped off the list and no folder ever grows.
    # Index entries written before 1.4 have no "r": each has a file of its own
    # (history/r<seq>.json), read from there until it drops off the list.
    MAX_REV = 20

    def _hd(self, sid):
        return self._sd(sid) + "/history"

    def _rev(self, sid, e):
        """File holding the revision that index entry `e` describes."""
        if e.get("r"):
            place = e["seq"] % self.MAX_REV
            return "%s/%d/r%d.json" % (self._hd(sid), place // 5, place)
        return "%s/r%d.json" % (self._hd(sid), e["seq"])

    def revisions(self, sid):
        """Newest first: [{'seq','ts','why','ns','nt'}]."""
        return list(reversed(self.read_json(self._hd(sid) + "/index.json", [])))

    def snapshot(self, song, secs, tabs_by_id, ts=0, why="auto"):
        """Save the whole song as a revision. Returns the seq, or 0 if nothing changed."""
        sid = song["id"]
        # compare ignoring the bumping rev counter
        probe = dict(song)
        probe.pop("rev", None)
        sig = _sig(_js().dumps({"song": probe, "secs": secs, "tabs": tabs_by_id}))
        hd = self._hd(sid)
        idx = self.read_json(hd + "/index.json", [])
        if idx and idx[-1].get("sig") == sig:
            return 0
        seq = (idx[-1]["seq"] + 1) if idx else 1
        e = {"seq": seq, "ts": ts, "why": why, "ns": len(secs), "nt": len(tabs_by_id),
             "sig": sig, "r": 1}
        p = self._rev(sid, e)
        self._mk(p[:p.rfind("/")])
        # not write_json: that keeps a copy of everything it writes, and these are big
        body = {"seq": seq, "song": song, "secs": secs, "tabs": tabs_by_id}
        if not self.write_text(p, _js().dumps(body)):
            return 0
        idx.append(e)
        while len(idx) > self.MAX_REV:
            old = idx.pop(0)
            if not old.get("r"):
                self._drop(self._rev(sid, old))
        self.write_json(hd + "/index.json", idx)
        return seq

    def restore(self, song, secs, tabs_by_id, seq, ts=0):
        """Roll the song back to revision `seq`. The current state is snapshotted first."""
        sid = song["id"]
        e = None
        for x in self.read_json(self._hd(sid) + "/index.json", []):
            if x["seq"] == seq:
                e = x
        body = self.read_json(self._rev(sid, e)) if e else None
        if not body or body.get("seq", seq) != seq:
            return None  # gone, or its place in the ring already holds a newer one
        self.snapshot(song, secs, tabs_by_id, ts, "before restore")
        new = body["song"]
        # Remove only the files this revision does not have, each by its own name.
        for cid in set(song["order"]):
            if cid not in body["secs"]:
                self._drop(self._item(sid, "sections", cid))
        for tid in song["tabs"]:
            if tid not in body["tabs"]:
                self._drop(self._item(sid, "tabs", tid))
        self.write_json(self._sd(sid) + "/song.json", new)
        for s in body["secs"].values():
            self._mk_for(sid, "sections", s["id"])
            self.save_section(sid, s)
        for t in body["tabs"].values():
            self._mk_for(sid, "tabs", t["id"])
            self.save_tab(sid, t)
        idx = self.index()
        for x in idx:
            if x["id"] == sid and x["t"] != new["title"]:
                x["t"] = new["title"]
                self._save_index(idx)
        return new, body["secs"], body["tabs"]

    # ---- ideas -------------------------------------------------------
    def _idea_file(self, ym):
        return "%s/ideas/ideas-%s.json" % (self.root, ym)

    def add_idea(self, text, ts, ym):
        f = self._idea_file(ym)
        items = self.read_json(f, [])
        items.append({"id": "i" + _rid(2), "ts": ts, "text": text})
        self.write_json(f, items)

    def delete_idea(self, idea_id):
        for n in self._ls(self.root + "/ideas"):
            if not n.startswith("ideas-"):
                continue
            f = "%s/ideas/%s" % (self.root, n)
            items = self.read_json(f, [])
            keep = [i for i in items if i.get("id") != idea_id]
            if len(keep) != len(items):
                self.write_json(f, keep)
                return True
        return False

    def list_ideas(self):
        """Newest first across all month files."""
        names = sorted(n for n in self._ls(self.root + "/ideas") if n.startswith("ideas-"))
        out = []
        for n in reversed(names):
            out.extend(reversed(self.read_json("%s/ideas/%s" % (self.root, n), [])))
        return out
