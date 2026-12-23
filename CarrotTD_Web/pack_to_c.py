#!/usr/bin/env python3
"""Pack CarrotTD_Web/index.html into CarrotTD_F103VE/User/APP/wifi_battle_html.h
as a pure-ASCII C89 byte array so Keil ARMCC V5.06 never has UTF-8/GBK or string-length issues.
"""
import os
import re

BASE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(BASE, "index.html")
DST = os.path.normpath(os.path.join(BASE, "..", "CarrotTD_F103VE", "User", "APP", "wifi_battle_html.h"))

with open(SRC, "r", encoding="utf-8") as f:
    html = f.read()

# Light, safe minification: strip leading/trailing whitespace per line and blank lines
lines = [ln.strip() for ln in html.splitlines() if ln.strip()]
compact = "\n".join(lines)
data = compact.encode("utf-8")

out = []
out.append("#ifndef __WIFI_BATTLE_HTML_H__")
out.append("#define __WIFI_BATTLE_HTML_H__")
out.append("")
out.append("#include <stdint.h>")
out.append("")
out.append("/* Auto-generated from CarrotTD_Web/index.html (UTF-8, %d bytes) */" % len(data))
out.append("#define WIFI_HTML_PAGE_LEN  (%du)" % len(data))
out.append("")
out.append("static const uint8_t s_html_page[%d] = {" % len(data))

for i in range(0, len(data), 16):
    chunk = data[i:i + 16]
    hex_str = ", ".join("0x%02Xu" % b for b in chunk)
    comma = "," if (i + 16) < len(data) else ""
    out.append("    %s%s" % (hex_str, comma))

out.append("};")
out.append("")
out.append("#endif /* __WIFI_BATTLE_HTML_H__ */")
out.append("")

with open(DST, "w", encoding="ascii", newline="\n") as f:
    f.write("\n".join(out))

print("Packed %s -> %s (%d bytes)" % (SRC, DST, len(data)))
