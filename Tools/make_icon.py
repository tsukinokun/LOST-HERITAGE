"""金継ぎを終えた器から、アプリのアイコンを作る。

    python Tools/make_icon.py

Assets/UI/Bowl.png の最後の絵（器がすっかり継がれた姿）を、手帳の紙の色の札に置く。
16〜32 の小さな大きさは、器を大きく縁を太くした別の絵から縮める。
作る物は Assets/Icon/App.ico（premake5.lua の tsukino_icon で exe とウィンドウのアイコンになる）。
"""
import pathlib

from PIL import Image, ImageDraw

ROOT = pathlib.Path(__file__).resolve().parent.parent
SOURCE = ROOT / "Assets/UI/Bowl.png"
OUT = ROOT / "Assets/Icon/App.ico"
SIZES = [16, 24, 32, 48, 64, 128, 256]
PAPER = (236, 226, 204, 255)    # 手帳の紙
EDGE = (150, 120, 80, 255)      # 紙の縁
SHADE = (120, 90, 50, 255)      # 下へ向けて掛ける陰


def mended_bowl():
    """器の絵（5 列 2 段）の最後の1枚を、中身の大きさに切り抜いて返す"""
    sheet = Image.open(SOURCE).convert("RGBA")
    width, height = sheet.width // 5, sheet.height // 2
    bowl = sheet.crop((width * 4, height, width * 5, height * 2))
    return bowl.crop(bowl.getbbox())


def compose(bowl, size, pad, radius, border, fill):
    """角の丸い紙の札に、器を置いた絵を返す。fill は器の長い辺が占める割合"""
    icon = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    tile = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    ImageDraw.Draw(tile).rounded_rectangle((pad, pad, size - pad, size - pad), radius, fill=PAPER, outline=EDGE, width=border)
    # 紙の上は明るく、下は少し暗く
    shade = Image.new("L", (size, size), 0)
    draw = ImageDraw.Draw(shade)
    for y in range(size):
        draw.line((0, y, size, y), fill=int(40 * y / size))
    mask = Image.composite(shade, Image.new("L", (size, size), 0), tile.split()[3])
    icon.alpha_composite(Image.composite(Image.new("RGBA", (size, size), SHADE), tile, mask))

    scale = size * fill / max(bowl.size)
    picture = bowl.resize((int(bowl.width * scale), int(bowl.height * scale)), Image.LANCZOS)
    icon.alpha_composite(picture, ((size - picture.width) // 2, (size - picture.height) // 2 + size // 50))
    return icon


def main():
    bowl = mended_bowl()
    large = compose(bowl, 1024, 40, 190, 22, 0.78)
    small = compose(bowl, 1024, 8, 150, 60, 0.94)
    images = [(small if size <= 32 else large).resize((size, size), Image.LANCZOS) for size in SIZES]
    OUT.parent.mkdir(parents=True, exist_ok=True)
    images[-1].save(OUT, format="ICO", sizes=[(size, size) for size in SIZES], append_images=images[:-1])
    print(f"wrote {OUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
