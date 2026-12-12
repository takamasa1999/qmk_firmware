"""Draw the layers of keymap.c as layout.svg (shown in README.md).

Run after changing the keymap:
    python3 keyboards/crkbd/keymaps/takamasa1999/draw_layout.py
"""

import re
from pathlib import Path

HERE = Path(__file__).resolve().parent

LABELS = {
    "XXXXXXX": "なし", "_______": "下",
    "EISU_CAPS": "英数+Caps", "ESC_EISU": "Esc+英数", "TO_EISU": "英数", "TO_KANA": "かな",
    "KC_VOLU": "音+", "KC_VOLD": "音−", "KC_MUTE": "消音", "KC_BRIU": "明+", "KC_BRID": "明−",
    "RM_VALU": "光+", "RM_VALD": "光−",
    "KC_DEL": "Del", "KC_ESC": "Esc", "KC_TAB": "Tab", "KC_ENT": "Enter", "KC_BSPC": "BS", "KC_SPC": "Space",
    "KC_LSFT": "Shift", "KC_RSFT": "Shift", "KC_LCTL": "Ctrl", "KC_RCTL": "Ctrl",
    "KC_LALT": "Opt", "KC_RALT": "Opt", "KC_LGUI": "Cmd", "KC_RGUI": "Cmd",
    "KC_LEFT": "←", "KC_DOWN": "↓", "KC_UP": "↑", "KC_RGHT": "→",
    "KC_HOME": "Home", "KC_END": "End", "KC_PGUP": "PgUp", "KC_PGDN": "PgDn",
    "KC_MINS": "-", "KC_EQL": "=", "KC_LBRC": "[", "KC_RBRC": "]", "KC_BSLS": "\\", "KC_GRV": "`",
    "KC_SCLN": ";", "KC_QUOT": "'", "KC_COMM": ",", "KC_DOT": ".", "KC_SLSH": "/",
    "KC_TILD": "~", "KC_EXLM": "!", "KC_AT": "@", "KC_HASH": "#", "KC_DLR": "$", "KC_PERC": "%",
    "KC_CIRC": "^", "KC_AMPR": "&", "KC_ASTR": "*", "KC_LPRN": "(", "KC_RPRN": ")",
    "KC_UNDS": "_", "KC_PLUS": "+", "KC_LCBR": "{", "KC_RCBR": "}", "KC_PIPE": "|",
}
MODS = {"LCTL": "Ctrl", "RCTL": "Ctrl", "LALT": "Opt", "RALT": "Opt",
        "LGUI": "Cmd", "RGUI": "Cmd", "LSFT": "Shift", "RSFT": "Shift"}
PLAIN_MODS = {"Ctrl", "Opt", "Cmd", "Shift"}
LAYERS = {
    "_BASE": ("ふだんの層", None, None),
    "_SYM": ("記号の層", "記号層", "#eeedfe #534ab7 #3c3489"),  # lit purple
    "_NUM": ("数字の層", "数字層", "#eaf3de #3b6d11 #27500a"),  # lit green
    "_NAV": ("移動の層", "移動層", "#ffffff #444441 #2c2c2a"),  # lit white
}
FONT = "'Hiragino Sans','Noto Sans JP','Noto Sans CJK JP',Helvetica,Arial,sans-serif"

KEY_W, KEY_H, GAP, HALF_GAP, MARGIN = 46, 40, 4, 40, 20


def label(code, defines):
    """(tap label, hold label) of a keycode, e.g. HM_A -> ("A", "Ctrl")."""
    if code in LABELS:
        return LABELS[code], ""
    code = defines.get(code, code)
    if code in LABELS:
        return LABELS[code], ""
    m = re.fullmatch(r"(\w+)_T\((\w+)\)", code)  # mod-tap
    if m:
        return label(m.group(2), defines)[0], MODS[m.group(1)]
    m = re.fullmatch(r"LT\((\w+),\s*(\w+)\)", code)  # layer-tap
    if m:
        return label(m.group(2), defines)[0], LAYERS[m.group(1)][1]
    m = re.fullmatch(r"KC_(F?\d+|[A-Z])", code)
    if m:
        return m.group(1), ""
    raise SystemExit(f"no label for {code}")


def read_layers():
    src = re.sub(r"//[^\n]*", "", (HERE / "keymap.c").read_text(encoding="utf-8"))
    defines = dict(re.findall(r"#define\s+(\w+)\s+(\w+\([^)]*\)|\w+)", src))
    layers = []
    for name, body in re.findall(r"\[(_\w+)\]\s*=\s*LAYOUT_split_3x6_3_ex2\((.*?)\)\s*,?\s*(?=\[_|\};)", src, re.S):
        codes = [c.strip() for c in re.split(r",(?![^(]*\))", body) if c.strip()]
        assert len(codes) == 46, (name, len(codes))
        keys = [label(c, defines) for c in codes]
        # Left rows run outer -> inner, right rows inner -> outer (as written).
        layers.append((name, {
            "L": [keys[0:7], keys[14:21], keys[28:34]],
            "R": [keys[7:14], keys[21:28], keys[34:40]],
            "TL": keys[40:43], "TR": keys[43:46],
        }))
    return layers


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def fit(s, size):
    """Largest font size up to `size` that fits `s` in a key (wide chars count 1 em)."""
    ems = sum(1.0 if ord(ch) > 0x2E80 else 0.7 for ch in s)
    return max(9, min(size, int((KEY_W - 6) / ems)))


def key_svg(x, y, tap, hold, style, extra=""):
    fill, stroke, text, dash, width = style
    if "+" in tap[1:] and len(tap) > 3 and not hold:  # "英数+Caps" -> "英数" over "+Caps"
        tap, hold = tap.split("+", 1)[0], "+" + tap.split("+", 1)[1]
    parts = [f'<rect x="{x}" y="{y}" width="{KEY_W}" height="{KEY_H}" rx="5" fill="{fill}" '
             f'stroke="{stroke}" stroke-width="{width}"{dash}/>']
    ty = y + KEY_H / 2 - (6 if hold else 0)
    parts.append(f'<text x="{x + KEY_W / 2}" y="{ty}" font-size="{fit(tap, 14)}" fill="{text}" '
                 f'text-anchor="middle" dominant-baseline="central">{esc(tap)}</text>')
    if hold:
        parts.append(f'<text x="{x + KEY_W / 2}" y="{y + KEY_H - 9}" font-size="{fit(hold, 10)}" fill="{text}" '
                     f'text-anchor="middle" dominant-baseline="central">{esc(hold)}</text>')
    return "".join(parts) + extra


def style_for(name, tap, hold, held):
    none = ("#f1efe8", "#d3d1c7", "#888780", ' stroke-dasharray="3 3"', 1)
    plain = ("#ffffff", "#b4b2a9", "#2c2c2a", "", 1)
    mod = ("#faece7", "#d85a30", "#712b13", "", 1)
    if held:
        return ("#d3d1c7", "#5f5e5a", "#444441", "", 1)
    if tap == "なし":
        return none
    if tap in ("光+", "光−"):
        return ("#faeeda", "#ba7517", "#633806", "", 1)
    if name == "_BASE":
        return mod if hold in PLAIN_MODS else plain
    if tap in PLAIN_MODS and not hold:
        return mod  # works on every layer, not lit
    fill, stroke, text = LAYERS[name][2].split()
    return (fill, stroke, text, "", 2 if name == "_NAV" else 1)


def main():
    layers = read_layers()
    base = dict(layers)["_BASE"]
    # The thumb that holds each layer, from the base layer's layer-taps.
    held_at = {}
    for side in ("TL", "TR"):
        for i, (_, hold) in enumerate(base[side]):
            for name, (_, layer_label, _) in LAYERS.items():
                if hold and hold == layer_label:
                    held_at[name] = (side, i)

    half_w = 7 * KEY_W + 6 * GAP
    width = MARGIN * 2 + half_w * 2 + HALF_GAP
    block_h = 30 + 4 * (KEY_H + GAP) + 18
    legend_h = 90
    height = MARGIN * 2 + block_h * len(layers) + legend_h
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
           f'viewBox="0 0 {width} {height}" font-family="{FONT}">',
           f'<rect width="{width}" height="{height}" fill="#ffffff"/>']

    y0 = MARGIN
    for name, keys in layers:
        title, _, _ = LAYERS[name]
        held = held_at.get(name)
        if held:
            thumb = base[held[0]][held[1]][0]
            title += f"（{thumb} を押している間）"
        out.append(f'<text x="{MARGIN}" y="{y0 + 16}" font-size="16" font-weight="600" fill="#2c2c2a">{esc(title)}</text>')
        top = y0 + 30
        for side in ("L", "R"):
            x0 = MARGIN if side == "L" else MARGIN + half_w + HALF_GAP
            for r, row in enumerate(keys[side]):
                for c, (tap, hold) in enumerate(row):
                    col = c if (side == "L" or r < 2) else c + 1  # right bottom row starts one column in
                    x = x0 + col * (KEY_W + GAP)
                    y = top + r * (KEY_H + GAP)
                    out.append(key_svg(x, y, tap, hold, style_for(name, tap, hold, False)))
            th = "TL" if side == "L" else "TR"
            for i, (tap, hold) in enumerate(keys[th]):
                col = 4 + i if side == "L" else i
                x = x0 + col * (KEY_W + GAP)
                y = top + 3 * (KEY_H + GAP) + 6
                is_held = held == (th, i)
                extra = ""
                if name == "_BASE" and tap in ("英数", "かな"):
                    color = "#185fa5" if tap == "英数" else "#a32d2d"
                    extra = f'<rect x="{x + 4}" y="{y + KEY_H - 4}" width="{KEY_W - 8}" height="3" rx="1.5" fill="{color}"/>'
                out.append(key_svg(x, y, "押す間" if is_held else tap, "" if is_held else hold,
                                   style_for(name, tap, hold, is_held), extra))
        y0 += block_h

    legend = [
        "オレンジ: 修飾キー（Ctrl / Opt / Cmd / Shift。長押しで効くものは小さい字。押している間オレンジに明るく光る）",
        "紫・緑・白の枠: 記号・数字・移動の層を出している間に、その色で光るキー　なし: 何も出ない",
        "英数・かなの下線: 英語のとき英数が青、日本語のときかなが赤、Caps Lock 中は両方黄色に光る",
        "光+ / 光−: LED の明るさ。同時に押すと OS を切り替え（挿したときは自動で判別）",
        "Windows / Linux / Android では Ctrl と Cmd（Windows キー）が入れ替わる",
    ]
    for i, line in enumerate(legend):
        out.append(f'<text x="{MARGIN}" y="{y0 + 10 + i * 17}" font-size="12" fill="#5f5e5a">{esc(line)}</text>')
    out.append("</svg>")
    (HERE / "layout.svg").write_text("\n".join(out) + "\n", encoding="utf-8")
    print("wrote", HERE / "layout.svg")


main()
