#!/usr/bin/env python3
"""Print a shields.io endpoint JSON badge for a Cobertura coverage XML file."""
import json
import sys
import xml.etree.ElementTree as ET


def color(pct):
    for limit, name in ((90, "brightgreen"), (80, "green"), (70, "yellowgreen"),
                        (60, "yellow"), (50, "orange")):
        if pct >= limit:
            return name
    return "red"


def main(path):
    pct = float(ET.parse(path).getroot().attrib["line-rate"]) * 100
    print(json.dumps({
        "schemaVersion": 1,
        "label": "coverage",
        "message": f"{pct:.0f}%",
        "color": color(pct),
    }))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(f"usage: {sys.argv[0]} COVERAGE_XML")
    main(sys.argv[1])
