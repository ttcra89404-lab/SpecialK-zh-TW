#!/usr/bin/env python3
"""
掃描 SpecialK 原始碼中實際用到的中日韓字元 (CJK)，產生 ImGui 字集表
include/SpecialK/zh_tw_glyphs.h

每次新增 / 修改中文譯文後執行一次：
    python tools/zh_tw/gen_glyphs.py
"""
import pathlib, sys

ROOT   = pathlib.Path(__file__).resolve().parents[2]
OUT    = ROOT / "include" / "SpecialK" / "zh_tw_glyphs.h"
SCAN   = [ROOT / "src", ROOT / "include"]
EXTS   = {".cpp", ".h", ".inl"}
# 第三方程式庫不掃描（含大量與介面無關的字元）
SKIP   = {"imgui", "stb", "nlohmann", "EASTL", "lzma", "vulkan", "zlib",
          "glm", "ADL", "nvapi", "openxr", "DirectXTex", "Unicode"}

# 一律包含的區段：CJK 標點、全形字元
# 0x2000-0x206F：一般標點 (※ … — 等)，原本 GetGlyphRangesChineseSimplifiedCommon 也包含此區段
ALWAYS = [(0x2000, 0x206F), (0x3000, 0x303F), (0xFF00, 0xFFEF)]

def is_cjk(cp):
    return (0x4E00 <= cp <= 0x9FFF) or (0x3400 <= cp <= 0x4DBF) or \
           (0xF900 <= cp <= 0xFAFF)

chars = set()
for base in SCAN:
    for p in base.rglob("*"):
        if p.suffix not in EXTS or any(s in p.parts for s in SKIP):
            continue
        if p == OUT:
            continue
        text = p.read_bytes().decode("utf-8", errors="ignore")
        chars.update(ord(c) for c in text if is_cjk(ord(c)))

# 合併成連續區間
ranges, cps = [], sorted(chars)
for cp in cps:
    if ranges and ranges[-1][1] == cp - 1:
        ranges[-1][1] = cp
    else:
        ranges.append([cp, cp])

lines = [
    "// 由 tools/zh_tw/gen_glyphs.py 自動產生，請勿手動修改",
    f"// CJK 字元數：{len(cps)}",
    "#pragma once",
    "",
    "static const ImWchar SK_ZhTW_GlyphRanges [] =",
    "{",
]
for a, b in ALWAYS:
    lines.append(f"  0x{a:04X}, 0x{b:04X},")
for a, b in ranges:
    lines.append(f"  0x{a:04X}, 0x{b:04X}, // {''.join(chr(c) for c in range(a, b + 1))}")
lines += ["  0", "};", ""]

OUT.write_text("\n".join(lines), encoding="utf-8-sig", newline="\r\n")
print(f"{OUT.relative_to(ROOT)}: {len(cps)} 個字元, {len(ranges)} 個區間")
