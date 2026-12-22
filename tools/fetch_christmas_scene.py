"""Cache the original PointSanta scene for local Waveshare and desktop builds."""
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.request import urlopen

REVISION = "269de1a2f16a0ca6ddf21e520cf44a18a4d9bfb3"
CACHE = Path(__file__).resolve().parents[1] / "artifacts" / "upstream" / "PointSanta"
SOURCES = ("ArtData.cpp", "Scene.cpp", "SceneArt.cpp")
HEADERS = ("ArtData.h", "Scene.h", "SceneArt.h", "Motion.h", "Shake.h")


def fetch_scene():
    CACHE.mkdir(parents=True, exist_ok=True)
    base_url = f"https://raw.githubusercontent.com/superhq221/holo-christmas-tree/{REVISION}/PointSanta"
    marker = CACHE / REVISION
    files = SOURCES + HEADERS
    if marker.is_file() and all((CACHE / name).is_file() for name in files):
        return CACHE
    with TemporaryDirectory(dir=CACHE) as staging:
        stage = Path(staging)
        for name in files:
            with urlopen(f"{base_url}/{name}", timeout=20) as response:
                (stage / name).write_bytes(response.read())
        marker.unlink(missing_ok=True)
        for name in files:
            (stage / name).replace(CACHE / name)
        marker.touch()
    return CACHE


if __name__ == "__main__":
    print(fetch_scene())
