"""Build one offline HTML player with a bundled EMXP v1 level."""
from base64 import b64encode
from pathlib import Path
from struct import pack
import json
import sys
import zlib

from catalog import LEVELS


def level_package(resources):
    """EMXP v1 stores eight length-prefixed entries. Only the stars are optional."""
    if len(resources) != 8:
        raise ValueError("Expected eight package entries")
    payload = bytearray([1])
    for index, resource in enumerate(resources):
        data = Path(resource).read_bytes() if resource is not None else b""
        if not data and index != 7:
            raise ValueError(f"Empty package entry {index}")
        payload.extend(pack(">I", len(data)))
        payload.extend(data)
    if len(payload) > 96 * 1024 * 1024:
        raise ValueError("Package exceeds the 96 MiB player limit")
    return b"EMXP" + pack(">I", len(payload)) + zlib.compress(payload)


def build_player(output, runtime, *resources):
    package = level_package(resources)
    base = Path(__file__).parent
    html = (base / "index.html").read_text(encoding="utf-8")
    license_text = Path(resources[5]).with_name("FONT-LICENSE.txt").read_bytes()
    license_url = "data:text/plain;charset=utf-8;base64," + b64encode(license_text).decode("ascii")
    html = html.replace('href="FONT-LICENSE.txt"', f'href="{license_url}"')
    style = (base / "style.css").read_text(encoding="utf-8")
    html = html.replace('<link rel="stylesheet" href="style.css">', f"<style>{style}</style>")
    # Embed fixed paths so a query value can only select a published package.
    paths = [(stem, f"levels/{stem}.emxp") for stem, *_ in LEVELS]
    scripts = {
        "scene.js": (base / "scene.js").read_text(encoding="utf-8"),
        "viewer.js": Path(runtime).read_text(encoding="utf-8"),
        "starfall.js": (f"const publishedLevels = new Map({json.dumps(paths)});\n"
                        'const starfall = "' + b64encode(package).decode("ascii") + '";'),
        "player.js": (base / "player.js").read_text(encoding="utf-8"),
    }
    for name, source in scripts.items():
        if "</script" in source.lower() or "\0" in source:
            raise ValueError(f"{name} cannot be embedded directly in HTML")
        html = html.replace(f'<script src="{name}"></script>', f"<script>{source}</script>")

    target = Path(output)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(html, encoding="utf-8")


if __name__ == "__main__":
    build_player(*sys.argv[1:])
