#!/usr/bin/env python3
"""Render the actual UI layout. Development-only: Pillow + rsvg-convert."""
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET
from PIL import Image, ImageDraw, ImageFont

root = Path(__file__).resolve().parent.parent
subprocess.run(["make", "preview"], cwd=root, check=True)
out = root / "docs/renders"
out.mkdir(exist_ok=True)
font_path="/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
def fix_centered_text(path):
    tree=ET.parse(path)
    for text in tree.iter("{http://www.w3.org/2000/svg}text"):
        if "data-center-y" not in text.attrib:
            continue
        size=float(text.attrib["font-size"])
        # Use the actual label's ink bounds relative to its baseline. librsvg
        # does not implement the dominant-baseline attribute used previously.
        face=font_path.replace(".ttf","-Bold.ttf") if text.get("font-weight")=="bold" else font_path
        font=ImageFont.truetype(face,round(size))
        width=float(text.attrib.pop("data-width"))
        actual=font.getlength(text.text or "")
        if 0 < width < actual:
            x=text.get("x")
            text.set("transform",f"translate({x} 0) scale({width/actual} 1)")
            text.set("x","0")
        _,top,_,bottom=font.getbbox(text.text or "",anchor="ls")
        cy=float(text.attrib.pop("data-center-y"))
        text.set("y",str(cy-(top+bottom)/2))
    ET.register_namespace("","http://www.w3.org/2000/svg")
    tree.write(path,encoding="unicode")
for path in (root/"docs/top.svg",root/"docs/bottom.svg"):
    fix_centered_text(path)
scenes = [("drive", 0, None), ("inputs", 1, None), ("wifi", 2, None), ("feed", 3, None),
          ("enabled", 0, "enabled"), ("alliance-open", 0, "alliance"),
          ("networks-open", 2, "networks"), ("password-show", 2, "show"), ("wifi-missing",2,"missing")]
# Include both good and degraded states from the same layout code.
states = [("blue", 0), ("enabled", 0), ("offline", 0), ("estop", 0),
          ("long", 2), ("busy", 2), ("scan-timeout", 2), ("wifi-off", 0)]
scenes.extend((name, page, name) for name, page in states if name != "enabled")
for name, page, popup in scenes:
    build = root / "build/previews" / name
    build.mkdir(parents=True, exist_ok=True)
    args = [str(root / "build/preview_ui"), str(build), str(page)]
    if popup:
        args.append(popup)
    subprocess.run(args, check=True)
    fix_centered_text(build / "top.svg")
    fix_centered_text(build / "bottom.svg")
    for screen in ("top", "bottom"):
        target=build / f"{screen}.png"
        if screen=="bottom" and (name=="enabled" or (name,page) not in states):
            target=out / (name + ".png")
        subprocess.run(["rsvg-convert", build / f"{screen}.svg", "-o", target], check=True)
status_sheet=Image.new("RGB", (824,504), "#050a10")
for i, (name, _) in enumerate(states[:4]):
    status_sheet.paste(Image.open(root / "build/previews" / name / "top.png"),
                       (8+(i%2)*408,8+(i//2)*248))
status_sheet.save(out / "status-states.png")
subprocess.run(["rsvg-convert", str(root / "docs/top.svg"), "-o", str(out / "status.png")], check=True)
font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 14)
def sheet(filename, items):
    result = Image.new("RGB", (664, ((len(items)+1)//2)*275), "#050a10")
    draw = ImageDraw.Draw(result)
    for i, (name, label) in enumerate(items):
        x, y = 8 + (i % 2) * 332, 8 + (i // 2) * 275
        draw.text((x, y), label, fill="#ecf4fa", font=font)
        result.paste(Image.open(out / (name + ".png")), (x, y + 25))
    result.save(out / filename)
sheet("screens-closed.png", [("drive", "Drive / alliance and team"), ("inputs", "Inputs"),
                             ("wifi", "Wi-Fi / selector closed"), ("feed", "Feed / live robot console"),
                             ("enabled", "Full-screen Disable"), ("wifi-missing", "Wi-Fi / no team network found")])
sheet("selectors-open.png", [("alliance-open", "Alliance selector open"), ("wifi-missing", "Wi-Fi / no team network found"),
                             ("networks-open", "Found networks selector"), ("password-show", "Wi-Fi / password visible")])
result = Image.new("RGB", (440, 520), "#050a10")
result.paste(Image.open(out / "status.png"), (20, 12))
result.paste(Image.open(out / "drive.png"), (60, 266))
result.save(root / "docs/ui-preview.png")
result = Image.new("RGB", (660, 760), "#050a10")
for name, xy in [("drive", (0, 0)), ("inputs", (340, 0)), ("enabled", (0, 260)), ("wifi", (340, 260)), ("feed", (0, 520)), ("wifi-missing", (340, 520))]:
    result.paste(Image.open(out / (name + ".png")), xy)
result.save(root / "docs/ui-states.png")
print(out)
