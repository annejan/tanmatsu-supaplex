# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The app repository package brings the freeware game data along, as
# "assets": the launcher downloads them to /sd/apps/com.annejan.supaplex/,
# where the game finds them (port/sp_tanmatsu.c).
#
# Usage:
#   python3 tools/bundle.py                 # write the asset list into metadata/metadata.json
#   python3 tools/bundle.py <app folder>    # also copy the data to <app folder>/data/
#
# <app folder> is the app's folder in a checkout of the app repository, such
# as ../app-repository/com.annejan.supaplex. The files are the same ones that
# "make install-data" copies: upstream's resources folder without its
# documents.
import fnmatch
import json
import os
import shutil
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RESOURCES = os.path.join(ROOT, "components/opensupaplex/open-supaplex/resources")
METADATA = os.path.join(ROOT, "metadata/metadata.json")
PATTERNS = ["*.DAT", "*.BIN", "LEVEL.LST", "LEVELS.D??", "LEVEL.L??"]


def data_files():
    names = sorted(os.listdir(RESOURCES))
    files = [n for n in names if any(fnmatch.fnmatchcase(n, p) for p in PATTERNS)]
    files += ["audio/" + n for n in sorted(os.listdir(os.path.join(RESOURCES, "audio")))]
    return files


def main():
    files = data_files()
    with open(METADATA) as f:
        metadata = json.load(f)
    metadata["application"][0]["assets"] = [{"source_file": "data/" + n, "target_file": n} for n in files]
    with open(METADATA, "w") as f:
        json.dump(metadata, f, indent=2, ensure_ascii=False)
        f.write("\n")
    size = sum(os.path.getsize(os.path.join(RESOURCES, n)) for n in files)
    print(f"{len(files)} assets, {size} bytes, in {os.path.relpath(METADATA, ROOT)}")

    if len(sys.argv) > 1:
        out = os.path.join(sys.argv[1], "data")
        if os.path.isdir(out):
            shutil.rmtree(out)
        for n in files:
            os.makedirs(os.path.dirname(os.path.join(out, n)), exist_ok=True)
            shutil.copyfile(os.path.join(RESOURCES, n), os.path.join(out, n))
        print(f"copied to {out}")


if __name__ == "__main__":
    main()
