# dbound/savefile.py - saving and loading on the SD card, with a backup (pure Python: the host
# tests run it against a fake card). A save first keeps the previous save as save.bak if that
# file is whole, then writes save.json and checks its size, so at every moment one complete
# save is on the card even if the power dies mid-write. Loading tries save.json, then save.bak.
# On the PicoCalc, overwriting a file deletes it and creates it again in the same folder slots,
# so these two files never use more than their own two slots (see docs/HARDWARE.md).
from json import dumps
from dbound.world import World

DIR = "picoware/dustbound"
SAVE = DIR + "/save.json"
BAK = DIR + "/save.bak"


def whole(s):
    return s[:1] == "{" and s[-1:] == "}"


def write(st, d):
    """Picoware Storage st, save dict d -> True when save.json holds all of it."""
    if not st.exists(DIR):
        st.mkdir(DIR)
    s = dumps(d)
    if st.exists(SAVE):
        n = st.size(SAVE)
        old = st.read(SAVE)
        if whole(old) and not (st.write(BAK, old) and st.size(BAK) == n):
            return False                # the backup didn't land: save.json is still the good one
        old = None
    return bool(st.write(SAVE, s)) and st.size(SAVE) == len(s.encode())     # size() is in bytes


def exists(st):
    return bool(st.exists(SAVE) or st.exists(BAK))


def read(st, log=None):
    """-> (World, True if it came from the backup), or (None, False). log(where, error) is
    told about each file that could not be loaded."""
    for path in (SAVE, BAK):
        try:
            if not st.exists(path):
                continue
            d = st.deserialize(path)         # {} when the file isn't valid JSON
            if not d:
                raise ValueError("not a save file")
            w = World.from_dict(d)
            if w.moved and log:
                log("load " + path, ValueError("position %s not on the map: moved to the clinic" % w.moved))
            return w, path == BAK
        except Exception as e:
            if log:
                log("load " + path, e)
    return None, False
