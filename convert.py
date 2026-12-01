"""Convert standard <book>/<chapter>/<verse> Bible XML files into a compact text file for the Vita app.

Output line format:  <book 1-66> <chapter> <verse> <text>
Usage: python convert.py in.xml out.txt
"""
import sys
import unicodedata
import xml.etree.ElementTree as ET

REPL = {"\u2018": "'", "\u2019": "'", "\u201c": '"', "\u201d": '"', "\u2014": " - ",
        "\u2013": "-", "\u2026": "...", "\u00a0": " "}


def clean(s):
    for k, v in REPL.items():
        s = s.replace(k, v)
    s = unicodedata.normalize("NFKD", s).encode("ascii", "ignore").decode("ascii")
    return " ".join(s.split())


def main(src, dst):
    root = ET.parse(src).getroot()
    n = 0
    with open(dst, "w", newline="\n") as out:
        for book in root.iter("book"):
            b = int(book.get("number"))
            for ch in book.iter("chapter"):
                c = int(ch.get("number"))
                for v in ch.iter("verse"):
                    out.write("%d %d %d %s\n" % (b, c, int(v.get("number")), clean(v.text or "")))
                    n += 1
    print(dst, n, "verses")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
