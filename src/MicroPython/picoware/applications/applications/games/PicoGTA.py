"""PicoGTA - Downloadable game with asset management."""

from micropython import const
from picoware.system.decorator import (
    storage_required,
    wifi_required,
    server_settings_required,
)
from pico_gta import PicoGTA

try:
    from zlib import crc32
except ImportError:
    crc32 = None

STATE_DOWNLOADING = const(0)
STATE_PLAYING = const(1)

_TOTAL_ASSETS = const(113)

# Pinned commit; upstream mesh edits break hardcoded ranges.
_ASSET_COMMIT = "72c78212861e16ee97dc503c7c65af89781fbe0c"

_ASSET_PATH = "picoware/apps/games/pico_gta/assets/"

_MAX_ATTEMPTS = const(3)

_pico_gta = None
_http = None
_loading = None
_asset_index = 0
_asset_current = None
_asset_attempts = 0
_state = STATE_DOWNLOADING
_username = None
_password = None


def __get_asset_manifest() -> dict:
    """Get the asset manifest mapping filenames to size and CRC32.

    Returns:
        dict: Asset manifest with filename keys and (size, crc32) tuples.
    """
    # Sizes and CRC32 catch truncated or corrupted downloads.
    return {
        "bullet.sprite3d": (3600, 3463370041),
        "garage.rgb565": (16384, 1668424939),
        "garage.sprite3d": (1120, 1919386123),
        "garage.uv": (672, 1515200616),
        "house.rgb565": (16384, 1687049445),
        "house.sprite3d": (1440, 2004884466),
        "house.uv": (864, 311165334),
        "man-cop.rgb565": (16384, 337037013),
        "man-cop.uv": (5328, 151404300),
        "man-night.rgb565": (16384, 3200830393),
        "man-night.uv": (5328, 151404300),
        "man-original.rgb565": (16384, 773648705),
        "man-original.uv": (5328, 151404300),
        "man-sport.rgb565": (16384, 1474053470),
        "man-sport.uv": (5328, 151404300),
        "man-summer.rgb565": (16384, 2796431490),
        "man-summer.uv": (5328, 151404300),
        "man.rgb565": (16384, 773648705),
        "man.sprite3d": (8880, 1442599888),
        "man.uv": (5328, 151404300),
        "menu-click.wav": (67248, 3946633348),
        "office.rgb565": (16384, 1831303032),
        "office.sprite3d": (6480, 444570968),
        "office.uv": (3888, 616952818),
        "pistol.wav": (177552, 203348802),
        "rifle.wav": (177552, 752538014),
        "road-flat-bend.sprite3d": (7840, 2381214078),
        "road-flat-hill-0.sprite3d": (7680, 537891770),
        "road-flat-hill-1.sprite3d": (9200, 3035032689),
        "road-flat-hill-2.sprite3d": (9200, 2106114607),
        "road-flat-hill-3.sprite3d": (7680, 4255863948),
        "road-flat-straight.sprite3d": (1040, 510299771),
        "run.wav": (98128, 3650011371),
        "shop.rgb565": (16384, 3032624969),
        "shop.sprite3d": (560, 3350151583),
        "shop.uv": (336, 543384049),
        "sub-machine-gun.wav": (177552, 3556555519),
        "traffic-light-green.rgb565": (8192, 484074483),
        "traffic-light-red.rgb565": (8192, 1560181206),
        "traffic-light-yellow.rgb565": (8192, 323966996),
        "traffic-light.sprite3d": (2160, 645378546),
        "traffic-light.uv": (1296, 2218680225),
        "vehicle-pickup-forest.rgb565": (8192, 3040545041),
        "vehicle-pickup-rust.rgb565": (8192, 308258419),
        "vehicle-pickup-sand.rgb565": (8192, 4266901102),
        "vehicle-pickup-white.rgb565": (8192, 3341874249),
        "vehicle-pickup.sprite3d": (16640, 1777950682),
        "vehicle-pickup.uv": (9984, 2580514020),
        "vehicle-police-car-black.rgb565": (32768, 2781209347),
        "vehicle-police-car-white.rgb565": (32768, 1580286042),
        "vehicle-police-car.sprite3d": (19920, 642174814),
        "vehicle-police-car.uv": (11952, 3842596913),
        "vehicle-police-suv-black.rgb565": (32768, 2999063701),
        "vehicle-police-suv-white.rgb565": (32768, 2562549122),
        "vehicle-police-suv.sprite3d": (19440, 1441393076),
        "vehicle-police-suv.uv": (11664, 2986753647),
        "vehicle-sedan-blue.rgb565": (8192, 348307655),
        "vehicle-sedan-ivory.rgb565": (8192, 2152039098),
        "vehicle-sedan-red.rgb565": (8192, 1256213972),
        "vehicle-sedan-taxi.rgb565": (8192, 1910323248),
        "vehicle-sedan.sprite3d": (15920, 1498151966),
        "vehicle-sedan.uv": (9552, 2797983834),
        "vehicle-sport-blue.rgb565": (8192, 2514537926),
        "vehicle-sport-green.rgb565": (8192, 2421714913),
        "vehicle-sport-red.rgb565": (8192, 2803197885),
        "vehicle-sport-yellow.rgb565": (8192, 2145676747),
        "vehicle-sport.sprite3d": (17600, 2808634898),
        "vehicle-sport.uv": (10560, 1422715810),
        "vehicle-van-blue.rgb565": (8192, 1112706779),
        "vehicle-van-green.rgb565": (8192, 3071225760),
        "vehicle-van-orange.rgb565": (8192, 3899923931),
        "vehicle-van-white.rgb565": (8192, 514751475),
        "vehicle-van.sprite3d": (19880, 1736217620),
        "vehicle-van.uv": (11928, 638801768),
        "walk.wav": (98128, 1806178152),
        "warehouse.rgb565": (16384, 3101769499),
        "warehouse.sprite3d": (640, 1378959292),
        "warehouse.uv": (384, 158876464),
        "weapon-assault-rifle-0.rgb565": (8192, 623274178),
        "weapon-assault-rifle-0.uv": (1440, 2030236699),
        "weapon-assault-rifle-1.rgb565": (8192, 2661239969),
        "weapon-assault-rifle-1.uv": (1440, 3507280347),
        "weapon-assault-rifle-2.rgb565": (8192, 2706529627),
        "weapon-assault-rifle-2.uv": (1440, 3127775166),
        "weapon-assault-rifle.sprite3d": (2400, 188772707),
        "weapon-pickup.wav": (67322, 1893288349),
        "weapon-pistol-0.rgb565": (8192, 623274178),
        "weapon-pistol-0.uv": (1440, 3080599513),
        "weapon-pistol-1.rgb565": (8192, 2661239969),
        "weapon-pistol-1.uv": (1440, 646417424),
        "weapon-pistol-2.rgb565": (8192, 2706529627),
        "weapon-pistol-2.uv": (1440, 3080599513),
        "weapon-pistol.sprite3d": (2400, 766580931),
        "weapon-submachine-gun-0.rgb565": (8192, 623274178),
        "weapon-submachine-gun-0.uv": (1440, 3334715858),
        "weapon-submachine-gun-1.rgb565": (8192, 2661239969),
        "weapon-submachine-gun-1.uv": (1440, 3334715858),
        "weapon-submachine-gun-2.rgb565": (8192, 2706529627),
        "weapon-submachine-gun-2.uv": (1440, 1858966546),
        "weapon-submachine-gun.sprite3d": (2400, 948128360),
        "woman-cop.rgb565": (16384, 789089786),
        "woman-cop.uv": (9216, 3780337695),
        "woman-night.rgb565": (16384, 3224126959),
        "woman-night.uv": (9216, 3780337695),
        "woman-original.rgb565": (16384, 3625368231),
        "woman-original.uv": (9216, 3780337695),
        "woman-sport.rgb565": (16384, 3350648190),
        "woman-sport.uv": (9216, 3780337695),
        "woman-summer.rgb565": (16384, 1128415559),
        "woman-summer.uv": (9216, 3780337695),
        "woman.rgb565": (16384, 3625368231),
        "woman.sprite3d": (15360, 615992614),
        "woman.uv": (9216, 3780337695),
    }

def __get_asset_info() -> dict:
    """Get the asset name, download link, and save paths.

    Returns:
        dict: Asset info with name, url, path, and tmp keys.
    """
    asset_list = __get_asset_list()
    current = asset_list[_asset_index]
    return {
        "name": current,
        "url": f"https://raw.githubusercontent.com/jblanked/PicoGTA/{_ASSET_COMMIT}/src/assets/{current}",
        "path": _ASSET_PATH + current,
        "tmp": _ASSET_PATH + current + ".tmp",
    }


def __next_asset(storage):
    """Find the next asset that is not already stored.

    Args:
        storage (Storage): The storage context.

    Returns:
        dict or None: Asset info to download, or None when all are stored.
    """
    global _asset_index
    asset_list = __get_asset_list()
    while _asset_index < len(asset_list):
        info = __get_asset_info()
        if not storage.exists(info["path"]):
            return info
        _asset_index += 1
    return None


def __verify_asset(storage, path) -> bool:
    """Check a downloaded file against the manifest.

    Args:
        storage (Storage): The storage context.
        path (str): Path of the downloaded temp file.

    Returns:
        bool: True when size and checksum match.
    """
    if not storage.exists(path):
        return False
    name = path.rsplit("/", 1)[-1]
    expected = __get_asset_manifest().get(name)
    if expected is None:
        return storage.size(path) > 0
    if storage.size(path) != expected[0]:
        return False
    if crc32 is None:
        return True  # no checksum support on this build
    return crc32(storage.read(path, "rb")) == expected[1]


def __get_asset_list() -> list:
    """Get the list of assets to download.

    Returns:
        list: Asset filenames to download.
    """
    return [
        "bullet.sprite3d",
        "garage.rgb565",
        "garage.sprite3d",
        "garage.uv",
        "house.rgb565",
        "house.sprite3d",
        "house.uv",
        "man-cop.rgb565",
        "man-cop.uv",
        "man-night.rgb565",
        "man-night.uv",
        "man-original.rgb565",
        "man-original.uv",
        "man-sport.rgb565",
        "man-sport.uv",
        "man-summer.rgb565",
        "man-summer.uv",
        "man.rgb565",
        "man.sprite3d",
        "man.uv",
        "menu-click.wav",
        "office.rgb565",
        "office.sprite3d",
        "office.uv",
        "pistol.wav",
        "rifle.wav",
        "road-flat-bend.sprite3d",
        "road-flat-hill-0.sprite3d",
        "road-flat-hill-1.sprite3d",
        "road-flat-hill-2.sprite3d",
        "road-flat-hill-3.sprite3d",
        "road-flat-straight.sprite3d",
        "run.wav",
        "shop.rgb565",
        "shop.sprite3d",
        "shop.uv",
        "sub-machine-gun.wav",
        "traffic-light-green.rgb565",
        "traffic-light-red.rgb565",
        "traffic-light-yellow.rgb565",
        "traffic-light.sprite3d",
        "traffic-light.uv",
        "vehicle-pickup-forest.rgb565",
        "vehicle-pickup-rust.rgb565",
        "vehicle-pickup-sand.rgb565",
        "vehicle-pickup-white.rgb565",
        "vehicle-pickup.sprite3d",
        "vehicle-pickup.uv",
        "vehicle-police-car-black.rgb565",
        "vehicle-police-car-white.rgb565",
        "vehicle-police-car.sprite3d",
        "vehicle-police-car.uv",
        "vehicle-police-suv-black.rgb565",
        "vehicle-police-suv-white.rgb565",
        "vehicle-police-suv.sprite3d",
        "vehicle-police-suv.uv",
        "vehicle-sedan-blue.rgb565",
        "vehicle-sedan-ivory.rgb565",
        "vehicle-sedan-red.rgb565",
        "vehicle-sedan-taxi.rgb565",
        "vehicle-sedan.sprite3d",
        "vehicle-sedan.uv",
        "vehicle-sport-blue.rgb565",
        "vehicle-sport-green.rgb565",
        "vehicle-sport-red.rgb565",
        "vehicle-sport-yellow.rgb565",
        "vehicle-sport.sprite3d",
        "vehicle-sport.uv",
        "vehicle-van-blue.rgb565",
        "vehicle-van-green.rgb565",
        "vehicle-van-orange.rgb565",
        "vehicle-van-white.rgb565",
        "vehicle-van.sprite3d",
        "vehicle-van.uv",
        "walk.wav",
        "warehouse.rgb565",
        "warehouse.sprite3d",
        "warehouse.uv",
        "weapon-assault-rifle-0.rgb565",
        "weapon-assault-rifle-0.uv",
        "weapon-assault-rifle-1.rgb565",
        "weapon-assault-rifle-1.uv",
        "weapon-assault-rifle-2.rgb565",
        "weapon-assault-rifle-2.uv",
        "weapon-assault-rifle.sprite3d",
        "weapon-pickup.wav",
        "weapon-pistol-0.rgb565",
        "weapon-pistol-0.uv",
        "weapon-pistol-1.rgb565",
        "weapon-pistol-1.uv",
        "weapon-pistol-2.rgb565",
        "weapon-pistol-2.uv",
        "weapon-pistol.sprite3d",
        "weapon-submachine-gun-0.rgb565",
        "weapon-submachine-gun-0.uv",
        "weapon-submachine-gun-1.rgb565",
        "weapon-submachine-gun-1.uv",
        "weapon-submachine-gun-2.rgb565",
        "weapon-submachine-gun-2.uv",
        "weapon-submachine-gun.sprite3d",
        "woman-cop.rgb565",
        "woman-cop.uv",
        "woman-night.rgb565",
        "woman-night.uv",
        "woman-original.rgb565",
        "woman-original.uv",
        "woman-sport.rgb565",
        "woman-sport.uv",
        "woman-summer.rgb565",
        "woman-summer.uv",
        "woman.rgb565",
        "woman.sprite3d",
        "woman.uv",
    ]

def __init_pico_gta(view_manager) -> bool:
    """Initialize the PicoGTA game.

    Returns:
        bool: True on success.
    """
    global _pico_gta

    _ = view_manager.audio  # start audio subsystem

    view_manager.low_power_mode_allowed = False

    # requires username, password
    _pico_gta = PicoGTA(_username, _password)

    return _pico_gta is not None


def __is_assets_loaded(view_manager) -> bool:
    """Check that all assets exist with the expected size.

    Mismatched files are deleted so they get refetched.

    Args:
        view_manager (ViewManager): The view manager context.

    Returns:
        bool: True if all assets are present and correctly sized.
    """
    d = view_manager.draw
    d.erase()
    d._text(10, 10, "Checking assets...", view_manager.foreground_color)
    d.swap()
    s = view_manager.storage
    if s is None:
        return False
    ok = True
    _asset_manifest = __get_asset_manifest()
    for asset in __get_asset_list():
        path = _ASSET_PATH + asset
        if not s.exists(path):
            ok = False
        elif s.size(path) != _asset_manifest[asset][0]:
            s.remove(path)
            ok = False
    return ok


@storage_required
@wifi_required
@server_settings_required
def start(view_manager) -> bool:
    """Start the app.

    Args:
        view_manager (ViewManager): The view manager context.

    Returns:
        bool: True on success.
    """
    global _state, _asset_index, _asset_current, _asset_attempts, _http, _username, _password, _loading

    from picoware.system.settings import Settings

    _settings = Settings(view_manager.storage)
    server_settings = _settings.server_settings
    _username = server_settings.get("username")
    _password = server_settings.get("password")

    if __is_assets_loaded(view_manager):
        d = view_manager.draw
        d.erase()
        d._text(10, 10, "Starting PicoGTA...", view_manager.foreground_color)
        d.swap()
        _state = STATE_PLAYING
        result = __init_pico_gta(view_manager)
        view_manager.collect()
        return result

    if view_manager.alert(
        "PicoGTA requires downloading assets on first run. This may take up to 15 minutes... Continue?",
    ):
        _state = STATE_DOWNLOADING
        _asset_index = 0
        _asset_current = None
        _asset_attempts = 0

        from picoware.system.http import HTTP
        from picoware.gui.loading import Loading

        _http = HTTP(view_manager=view_manager)

        storage = view_manager.storage
        storage.mkdir("picoware/apps/games/pico_gta")
        storage.mkdir(_ASSET_PATH)

        asset_info = __next_asset(storage)
        if asset_info is None:
            _state = STATE_PLAYING
            result = __init_pico_gta(view_manager)
            view_manager.collect()
            return result

        _loading = Loading(
            view_manager.draw,
            view_manager.foreground_color,
            view_manager.background_color,
        )
        _loading.set_text(f"Downloading {_asset_index}/{_TOTAL_ASSETS}...")
        _asset_current = asset_info

        return _http.get_async(
            asset_info["url"],
            save_to_file=asset_info["tmp"],
            storage=storage,
            headers={"User-Agent": "Raspberry Pi Pico W"},
        )

    return False  # exit app.. assets are required!


def run(view_manager) -> None:
    """Run the app.

    Args:
        view_manager (ViewManager): The view manager context.
    """

    global _state, _pico_gta, _loading, _asset_index, _asset_current, _asset_attempts

    # button = view_manager.button

    if _state == STATE_PLAYING:
        if _pico_gta is None:
            return

        while _pico_gta.is_active:
            _pico_gta.run()
            view_manager.thread_manager.run()
        view_manager.back()
        return

    if _state == STATE_DOWNLOADING:
        if not _http.is_request_complete():
            if _loading:
                _loading.animate(http=_http)
            return

        storage = view_manager.storage
        info = _asset_current
        if info is None:
            return

        # Verify before renaming; bad files are deleted and refetched
        stored = _http.is_successful and __verify_asset(storage, info["tmp"])
        if stored:
            stored = storage.rename(info["tmp"], info["path"])

        if not stored:
            storage.remove(info["tmp"])
            _asset_attempts += 1
            if _asset_attempts >= _MAX_ATTEMPTS:
                if _loading:
                    _loading.stop()
                    _loading = None
                view_manager.alert("Failed to download " + info["name"], False)
                view_manager.back()
                return
            _loading.set_text(
                f"Downloading {_asset_index}/{_TOTAL_ASSETS} (attempt {_asset_attempts + 1})...",
            )
            _http.get_async(
                info["url"],
                save_to_file=info["tmp"],
                storage=storage,
                headers={"User-Agent": "Raspberry Pi Pico W"},
            )
            return

        _asset_index += 1
        _asset_attempts = 0
        _asset_current = None

        asset_info = __next_asset(storage)
        if asset_info is None:
            # All assets stored — initialise game
            if _loading:
                _loading.stop()
                _loading = None
            _state = STATE_PLAYING
            if not __init_pico_gta(view_manager):
                view_manager.alert("Failed to initialize PicoGTA", False)
                view_manager.back()
            view_manager.collect()
            return

        from picoware.gui.loading import Loading

        if not _loading:
            _loading = Loading(
                view_manager.draw,
                view_manager.foreground_color,
                view_manager.background_color,
            )
        else:
            _loading.stop()
        _loading.set_text(f"Downloading {_asset_index}/{_TOTAL_ASSETS}...")
        _asset_current = asset_info
        _http.get_async(
            asset_info["url"],
            save_to_file=asset_info["tmp"],
            storage=storage,
            headers={"User-Agent": "Raspberry Pi Pico W"},
        )


def stop(view_manager) -> None:
    """Stop the app.

    Args:
        view_manager (ViewManager): The view manager context.
    """

    global _pico_gta, _http, _loading, _asset_index, _asset_current, _asset_attempts, _state, _username, _password

    if _pico_gta is not None:
        del _pico_gta
        _pico_gta = None

    if _http is not None:
        del _http
        _http = None

    if _loading is not None:
        _loading.stop()
        del _loading
        _loading = None

    _asset_index = 0
    _asset_current = None
    _asset_attempts = 0
    _state = STATE_DOWNLOADING
    _username = None
    _password = None

    view_manager.low_power_mode_allowed = True

    view_manager.collect()
