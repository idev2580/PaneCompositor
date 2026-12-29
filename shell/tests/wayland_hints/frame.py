# SPDX-License-Identifier: LicenseRef-MITNC-1.0
"""Cross-check the shell's Wayland requests against the composited frame."""
import re

from PIL import ImageChops


def geometry(log, offset, output, bottom, height):
    current = log[offset:]
    role = r'get_layer_surface\(new id (zwlr_layer_surface_v1#\d+), (wl_surface#\d+), (wl_output#\d+), 3, "pane-button-hint"'
    [(layer, surface, screen)] = re.findall(role, current)
    assert f'{screen}.name("{output}")' in log, screen
    assert layer + ".set_keyboard_interactivity(0)" in current
    assert layer + ".set_exclusive_zone(-1)" in current
    assert layer + f".set_anchor({6 if bottom else 5})" in current
    [(w, h)] = re.findall(layer + r"\.set_size\((\d+), (\d+)\)", current)
    [(top, right, lower, x)] = re.findall(layer + r"\.set_margin\((\d+), (\d+), (\d+), (\d+)\)", current)
    assert (top, right, lower) == (("0", "0", "48") if bottom else ("48", "0", "0"))

    # Recreating a layer role need not recreate the underlying wl_surface.
    # Only carry state forward inside the current surface's lifetime (IDs recycle).
    history = log[log.rindex("create_surface(new id " + surface + ")"):]
    assert surface + ".destroy()" not in history
    requests = list(re.finditer(surface + r"\.set_input_region\((.*?)\)", history))
    assert requests, surface
    assert requests[0].start() < history.index(surface + ".attach(wl_buffer"), "late input region"
    for request in requests:
        region = request[1]
        assert re.fullmatch(r"wl_region#\d+", region), region
        start = history.rindex("create_region(new id " + region + ")", 0, request.start())
        assert region + ".add(" not in history[start:request.start()]
        assert surface + ".commit()" in history[request.end():]
    assert re.search(surface + r"\.attach\(wl_buffer#\d+.*?\n.*?" + surface + r"\.commit\(\)", current, re.S)
    print(output, surface, region, "empty region", "set" if surface + ".set_input_region(" in current else "retained",
          flush=True)
    y = height - 48 - int(h) if bottom else 48
    return int(x), y, int(x) + int(w), y + int(h)


def verify(before, shown, box, bottom, long_label):
    x, y, right, lower = box
    assert 0 <= x < right <= shown.width and 0 <= y < lower <= shown.height, box
    content = (0, 0 if bottom else 44, shown.width, shown.height - (44 if bottom else 0))
    diff = ImageChops.difference(before, shown).crop(content).getbbox()
    assert diff == (x, y - content[1], right, lower - content[1]), (box, diff)
    # Exclude borders: look for actual light glyphs on the dark hint background.
    rows = []
    for row in range(y + 4, lower - 4):
        pixels = [min(shown.getpixel((col, row))) for col in range(x + 5, right - 5)]
        if min(pixels) < 90 and max(pixels) > 180:
            rows.append(row)
    assert rows and rows[-1] - rows[0] >= (18 if long_label else 5), (box, rows)
    return content
