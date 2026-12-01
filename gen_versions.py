"""Generate data/versions.txt: the curated open-licensed and public-domain catalog index.

Contains NO Bible text — only metadata and URLs pointing to open-licensed/public-domain
files hosted in seven1m/open-bibles.
Line format: url|Language|Version|sizeKB|popular(0/1)
"""

CATALOG = [
    ("eng-kjv.osis.xml", "English", "KJV (King James)", 5100, 1),
    ("eng-bsb.usfx.xml", "English", "BSB (Berean Standard)", 5200, 1),
    ("eng-web.usfx.xml", "English", "WEB (World English)", 5400, 1),
    ("eng-asv.zefania.xml", "English", "ASV (1901)", 5100, 1),
    ("eng-gb-webbe.usfx.xml", "English", "WEB British Edition", 5400, 1),
    ("eng-bbe.usfx.xml", "English", "BBE (Basic English)", 4800, 1),
    ("eng-darby.zefania.xml", "English", "Darby Bible", 4900, 1),
    ("eng-us-oeb.osis.xml", "English", "Open English Bible (US)", 3600, 0),
    ("eng-gb-oeb.osis.xml", "English", "Open English Bible (UK)", 3600, 0),
    ("eng-dra.usfx.xml", "Catholic Bibles", "Douay-Rheims (English)", 16339, 1),
    ("lat-clementine.usfx.xml", "Catholic Bibles", "Clementine Vulgate (Latin)", 4543, 1),
    ("spa-rv1909.usfx.xml", "Spanish", "Reina-Valera 1909", 5200, 1),
    ("spa-bes.usfx.xml", "Spanish", "Biblia en Espanol Sencillo", 5100, 0),
    ("spa-vbl.usfx.xml", "Spanish", "Version Biblia Libre", 5000, 0),
    ("spa-pddpt.usfx.xml", "Spanish", "Palabra de Dios para ti", 4900, 0),
    ("por-almeida.usfx.xml", "Portuguese", "Almeida", 5100, 1),
    ("por-arc1911.usfx.xml", "Portuguese", "Almeida 1911", 5100, 0),
    ("por-bdl.usfx.xml", "Portuguese", "Biblia Livre (Brazil)", 5000, 0),
    ("deu-luther1912.osis.xml", "German", "Luther 1912", 5200, 1),
    ("dut-statenvertaling.zefania.xml", "Dutch", "Statenvertaling", 5300, 0),
    ("rus-synodal.zefania.xml", "Russian", "Synodal Translation", 7200, 1),
    ("ron-rccv.usfx.xml", "Romanian", "Cornilescu", 5100, 0),
    ("cze-bkr.zefania.xml", "Czech", "Bible Kralicka", 5000, 0),
    ("dan-danish.osis.xml", "Danish", "Danish Bible", 4900, 0),
    ("fin-biblia.osis.xml", "Finnish", "Biblia", 5000, 0),
    ("hun-karoli.osis.xml", "Hungarian", "Karoli", 5100, 0),
    ("nor-norwegian.osis.xml", "Norwegian", "Norwegian Bible", 4900, 0),
    ("swe-swedish.osis.xml", "Swedish", "Swedish Bible", 4900, 0),
    ("swa-swahili.osis.xml", "Swahili", "Swahili Union", 4800, 0),
    ("vie-cadman.osis.xml", "Vietnamese", "Cadman (1934)", 5200, 0),
    ("chi-cuv.usfx.xml", "Chinese", "CUV (Traditional)", 5600, 1),
    ("chi-cuv-simp.usfx.xml", "Chinese", "CUV (Simplified)", 5600, 0),
]

BASE = "https://raw.githubusercontent.com/seven1m/open-bibles/master/"


def main():
    with open("data/versions.txt", "w", encoding="utf-8", newline="\n") as f:
        for fname, lang, ver, kb, pop in CATALOG:
            f.write(f"{BASE}{fname}|{lang}|{ver}|{kb}|{pop}\n")
    print(len(CATALOG), "versions,", sum(r[4] for r in CATALOG), "popular")


if __name__ == "__main__":
    main()
