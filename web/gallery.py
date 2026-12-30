"""Build the static EMX level gallery and its upload archive."""
from html import escape
from pathlib import Path
from struct import unpack_from
from zipfile import ZipFile

from bundle import level_package
from catalog import LEVELS

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "web/gallery"
OUTPUT = ROOT / "dist/EMX-Gallery"
ASSETS = ROOT / "scroller/assets"


def size(data):
    return f"{len(data) / 1_000_000:.2f} MB"


def build():
    (OUTPUT / "levels").mkdir(parents=True, exist_ok=True)
    (OUTPUT / "images").mkdir(exist_ok=True)
    art = ASSETS / "img"
    cards = []
    template = (SOURCE / "card.html").read_text(encoding="utf-8")
    static = ["gallery.css", "gallery.js", "images/moonrise.jpg"]
    license_file = art / "FONT-LICENSE.txt"
    (OUTPUT / license_file.name).write_bytes(license_file.read_bytes())
    files = ["index.html", "emx-levels.zip", license_file.name]
    with ZipFile(OUTPUT / "emx-levels.zip", "w") as downloads:
        downloads.write(license_file, license_file.name)
        for stem, bg, title, description, alt in LEVELS:
            level = ASSETS / "levels" / f"{stem}.lvl"
            data = level.read_bytes()
            magic, length = unpack_from("<II", data)
            width, height = unpack_from("<II", data, 8 + length)
            if magic != 0x420 or len(data) != 16 + length + width * height * 12:
                raise ValueError(f"Invalid map {level}")
            # Each column-major tile has a one-byte collision type at offset 1.
            course = 3 in data[17 + length::12]
            package = level_package([
                level, art / "level.gfx", art / "hero.gfx", art / "enemy1.gfx",
                art / "shot.bmp", art / "DejaVuSans-Bold.ttf", art / f"backgrounds/bg{bg}.bmp",
                art / "bg1.gfx" if bg == 1 else None,
            ])
            name = f"{stem}.emxp"
            (OUTPUT / "levels" / name).write_bytes(package)
            downloads.writestr(name, package)
            files.append(f"levels/{name}")
            static.append(f"images/{stem}.jpg")
            cards.append(template.format(
                stem=stem, title=escape(title), description=escape(description), alt=escape(alt),
                kind="course" if course else "exploration", label="Course" if course else "Exploration",
                width=width // 80, height=height // 45, area=width * height, size=size(package),
            ))
    html = (SOURCE / "index.template.html").read_text(encoding="utf-8")
    html = html.replace("<!-- cards -->", "".join(cards))
    html = html.replace("{zip_size}", size((OUTPUT / "emx-levels.zip").read_bytes()))
    html = html.replace("{count}", str(len(cards)))
    (OUTPUT / "index.html").write_text(html, encoding="utf-8")
    for name in static:
        (OUTPUT / name).write_bytes((SOURCE / name).read_bytes())
    with ZipFile(OUTPUT.with_suffix(".zip"), "w") as archive:
        for name in files + static:
            archive.write(OUTPUT / name, name)
    print(f"Built {len(cards)} levels in {OUTPUT}")


if __name__ == "__main__":
    build()
