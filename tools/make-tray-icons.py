#!/usr/bin/env python3
"""Draws Headroom's battery tray icons into icons/, colored and monochrome.

The headset is "Headset" by Supreme Dreams from Noun Project, CC BY 3.0
(https://creativecommons.org/licenses/by/3.0/), as in the app icon. Both ear
cups hold a small battery that shows the level; a bolt in it means charging. The monochrome
("-symbolic") icons are recolored by Plasma to the panel's text color through
the "current-color-scheme" stylesheet, with low battery in its warning red.
Run again after changing the shapes.
"""
from pathlib import Path

ICONS = Path(__file__).resolve().parent.parent / "icons"

# The headset's outline with the openings of both ear cups (its sound bars left
# out), in the Noun Project file's units: about 96 wide, centered on (50, 50)
FRAME = "M91.1050 48.7770c1.5977 0.38281 3.0312 1.207 4.168 2.3438c1.5938 1.5938 2.5781 3.7852 2.5781 6.1875v24.535c0 2.4023 -0.98437 4.5938 -2.582 6.1875c-1.5938 1.5938 -3.7852 2.5781 -6.1875 2.5781h-2.8984c-1.6133 0 -3.082 -0.66016 -4.1484 -1.7227c-0.59375 -0.59375 -1.0625 -1.3164 -1.3594 -2.1172c-2.2812 -0.35547 -4.3281 -1.4375 -5.8906 -3.0039c-1.9297 -1.9297 -3.1289 -4.5977 -3.1289 -7.5273v-17.043c0 -2.9297 1.1992 -5.5977 3.1289 -7.5273c1.4688 -1.4688 3.3594 -2.5117 5.4727 -2.9297c-0.45312 -7.6211 -3.7539 -14.512 -8.8516 -19.609c-5.4961 -5.4961 -13.074 -8.9062 -21.41 -8.9062c-8.3359 0 -15.914 3.4141 -21.41 8.9062c-5.0977 5.0977 -8.3984 11.984 -8.8516 19.609c2.1133 0.41797 4.0039 1.4609 5.4727 2.9297c1.9297 1.9297 3.1289 4.5977 3.1289 7.5273v17.043c0 2.9297 -1.1992 5.5977 -3.1289 7.5273c-1.5547 1.5547 -3.582 2.6328 -5.8398 2.9961c-0.28516 0.82422 -0.75781 1.5625 -1.3633 2.168c-1.0352 1.0352 -2.4648 1.6797 -4.0352 1.6797h-3.0547c-2.4102 0 -4.6055 -0.98438 -6.1914 -2.5742c-1.5859 -1.5859 -2.5742 -3.7812 -2.5742 -6.1914v-24.535c0 -2.3477 0.94141 -4.4922 2.4609 -6.0703l0.10938 -0.12109c1.1289 -1.1289 2.5664 -1.957 4.1719 -2.3359c0.45312 -10.617 4.9805 -20.227 12.047 -27.293c7.457 -7.457 17.742 -12.086 29.059 -12.086s21.602 4.6289 29.059 12.086c7.0664 7.0664 11.594 16.676 12.047 27.297zM89.1441 52.5426h-4.8281v32.195c0 0.51172 0.21094 0.98047 0.55078 1.3203c0.33984 0.33984 0.80859 0.55078 1.3203 0.55078h2.8984c1.3164 0 2.5078 -0.53516 3.3633 -1.3945c0.86719 -0.86719 1.4023 -2.0586 1.4023 -3.3711v-24.535c0 -1.3125 -0.53516 -2.5039 -1.3945 -3.3633c-0.83984 -0.83984 -1.9883 -1.3711 -3.3125 -1.4023zM10.9061 52.5426c-1.3711 0.027343 -2.5195 0.55859 -3.4023 1.4375c-0.85547 0.89453 -1.3555 2.0547 -1.3555 3.3242v24.535c0 1.3086 0.53516 2.5 1.3984 3.3633s2.0547 1.3984 3.3633 1.3984h3.0547c0.46875 0 0.89844 -0.19531 1.2109 -0.50391c0.30078 -0.30078 0.49219 -0.71094 0.50391 -1.2109v-32.352h-4.7734z"

# The battery between the ear cups, where the app icon has sound bars
BODY = (37, 51, 63, 88)  # left, top, right, bottom
WALL = 4.2
NUB = (45, 46, 55, 51)
GAP = 2.6  # between the wall and the level

BOLT = "M53.5 55 L42.5 72 H49.2 L46.5 85 L57.5 67.5 H50.8 Z"

# Fills 22x22 with the headset
PLACE = 'transform="translate(0.5 0.5) scale(0.21)"'

# Colored icons: a gray headset that reads on light and dark panels
GRAY = "#8a8a94"
BLUE, ORANGE, RED, GREEN = "#3daee9", "#f67400", "#da4453", "#27ae60"


def battery(level, charging, frame_attributes, fill_attributes):
    """Battery outline and nub, and either its level or, when charging, a bolt."""
    left, top, right, bottom = BODY
    half = WALL / 2
    out = (f'    <rect {frame_attributes} fill="none" stroke-width="{WALL}" x="{left + half}" y="{top + half}" '
           f'width="{right - left - WALL}" height="{bottom - top - WALL}" rx="3.5"/>\n'
           f'    <rect {frame_attributes.replace("stroke=", "fill=")} x="{NUB[0]}" y="{NUB[1]}" '
           f'width="{NUB[2] - NUB[0]}" height="{NUB[3] - NUB[1]}" rx="1.5"/>\n')
    if charging:
        return out + f'    <path {fill_attributes} d="{BOLT}"/>\n'
    if level > 0:
        inner_top = top + WALL + GAP
        inner_bottom = bottom - WALL - GAP
        height = (inner_bottom - inner_top) * level / 100
        out += (f'    <rect {fill_attributes} x="{left + WALL + GAP}" y="{inner_bottom - height:.2f}" '
                f'width="{right - left - 2 * (WALL + GAP):.2f}" height="{height:.2f}" rx="1.2"/>\n')
    return out


def symbolic(level, charging):
    low = level <= 10 and not charging
    fill_class = "ColorScheme-NegativeText" if low else "ColorScheme-Text"
    shown = max(level, 8) if level > 0 else 0
    body = ('<svg xmlns="http://www.w3.org/2000/svg" width="22" height="22" viewBox="0 0 22 22">\n'
            '  <!-- "Headset" by Supreme Dreams from Noun Project, CC BY 3.0 -->\n'
            '  <defs>\n'
            '    <style id="current-color-scheme" type="text/css">.ColorScheme-Text { color:#232629; } '
            '.ColorScheme-NegativeText { color:#da4453; }</style>\n'
            '  </defs>\n'
            f'  <g {PLACE}>\n'
            f'    <path class="ColorScheme-Text" fill="currentColor" d="{FRAME}"/>\n')
    body += battery(shown, charging, 'class="ColorScheme-Text" stroke="currentColor"',
                    f'class="{fill_class}" fill="currentColor"')
    return body + "  </g>\n</svg>\n"


def colored(level, charging):
    if charging:
        color = GREEN
    elif level <= 10:
        color = RED
    elif level <= 20:
        color = ORANGE
    else:
        color = BLUE
    shown = max(level, 8) if level > 0 else 0
    body = ('<svg xmlns="http://www.w3.org/2000/svg" width="22" height="22" viewBox="0 0 22 22">\n'
            '  <!-- "Headset" by Supreme Dreams from Noun Project, CC BY 3.0 -->\n'
            f'  <g {PLACE}>\n'
            f'    <path fill="{GRAY}" d="{FRAME}"/>\n')
    body += battery(shown, charging, f'stroke="{GRAY}"', f'fill="{color}"')
    return body + "  </g>\n</svg>\n"


count = 0
for level in range(0, 101, 10):
    for charging in (False, True):
        name = f"sc-status-headroom-battery-{level:03d}{'-charging' if charging else ''}"
        (ICONS / f"{name}.svg").write_text(colored(level, charging))
        (ICONS / f"{name}-symbolic.svg").write_text(symbolic(level, charging))
        count += 2
print("wrote", count, "icons")
