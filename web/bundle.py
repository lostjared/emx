"""Build one offline HTML player with a bundled EMXP v1 level."""
from base64 import b64encode
from pathlib import Path
from struct import pack
import sys
import zlib

output, runtime, *resources = sys.argv[1:]
payload = bytearray([1])
for resource in resources:
    data = Path(resource).read_bytes()
    payload.extend(pack(">I", len(data)))
    payload.extend(data)

package = b"EMXP" + pack(">I", len(payload)) + zlib.compress(payload)
base = Path(__file__).parent
html = (base / "index.html").read_text(encoding="utf-8")
style = (base / "style.css").read_text(encoding="utf-8")
html = html.replace('<link rel="stylesheet" href="style.css">', f"<style>{style}</style>")
scripts = {
    "scene.js": (base / "scene.js").read_text(encoding="utf-8"),
    "viewer.js": Path(runtime).read_text(encoding="utf-8"),
    "starfall.js": 'const starfall = "' + b64encode(package).decode("ascii") + '";',
    "player.js": (base / "player.js").read_text(encoding="utf-8"),
}
for name, source in scripts.items():
    if "</script" in source.lower() or "\0" in source:
        raise ValueError(f"{name} cannot be embedded directly in HTML")
    html = html.replace(f'<script src="{name}"></script>', f"<script>{source}</script>")

target = Path(output)
target.parent.mkdir(parents=True, exist_ok=True)
target.write_text(html, encoding="utf-8")
