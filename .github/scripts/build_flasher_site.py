#!/usr/bin/env python3
# Assembles the web flasher site: copies flasher/ (without its tests) and puts every
# release's firmware files next to it, with firmware/index.json listing them.
# The .bin files are copied because GitHub release downloads have no CORS header,
# so a browser page cannot fetch them from github.com directly.
#
# usage: python build_flasher_site.py <flasher_dir> <out_dir>
# env:   GITHUB_REPOSITORY (default TA8BMO/OpenGD77-TA8BMO), GITHUB_TOKEN (optional)

import hashlib
import json
import os
import re
import shutil
import sys
import urllib.request

# v2.0 on: one file per model and menu language (..._PLUS_10W_TR.bin); before, one per model.
# v2.0.6 on: also the Baofeng DM-1701 (OpenDM1701_TA8BMO_v2.0.6_DM-1701_TR.bin), in trial.
# A trial version is a release marked "pre-release" on GitHub, or tagged like v2.1-beta1. It may have files for
# some models or languages only, and is listed apart ("trials"), so nothing takes it for the newest release.
ASSET_RE = re.compile(r"^Open(?:MDUV380|DM1701)_TA8BMO_(v[0-9.]+(?:-(?:beta|deneme|rc)[0-9]+)?)_(MD-UV390_PLUS_10W|MD-UV390_5W|DM-1701)(?:_(TR|EN|ES|RU|DE|FR|PT|PL|IT))?\.bin$")
MODEL_KEYS = {"MD-UV390_PLUS_10W": "10W", "MD-UV390_5W": "5W", "DM-1701": "DM1701"}
MD_MODELS = ["10W", "5W"]  # a release needs these; the DM-1701 files are extra
LANG_ORDER = ["TR", "EN", "ES", "RU", "DE", "FR", "PT", "PL", "IT"]


def fetch(url, accept="application/vnd.github+json"):
    req = urllib.request.Request(url, headers={"Accept": accept, "User-Agent": "ta8bmo-flasher-build"})
    token = os.environ.get("GITHUB_TOKEN")
    if token:
        req.add_header("Authorization", "Bearer " + token)
    with urllib.request.urlopen(req) as res:
        return res.read()


def main(flasher_dir, out_dir):
    repo = os.environ.get("GITHUB_REPOSITORY", "TA8BMO/OpenGD77-TA8BMO")
    shutil.rmtree(out_dir, ignore_errors=True)
    shutil.copytree(flasher_dir, out_dir, ignore=shutil.ignore_patterns("test", "serve_cps.py", "__pycache__"))
    os.makedirs(os.path.join(out_dir, "firmware"), exist_ok=True)

    releases = json.loads(fetch("https://api.github.com/repos/%s/releases?per_page=100" % repo))
    listed = []
    trials = []
    for rel in releases:
        if rel["draft"]:
            continue
        trial = rel["prerelease"] or "-" in rel["tag_name"]
        assets = {}
        for asset in rel["assets"]:
            m = ASSET_RE.match(asset["name"])
            if not m or m.group(1) != rel["tag_name"]:
                continue
            # the file prefix must belong to the model in the name
            if asset["name"].startswith("OpenDM1701") != (m.group(2) == "DM-1701"):
                continue
            data = fetch(asset["url"], accept="application/octet-stream")
            rel_path = "firmware/%s/%s" % (rel["tag_name"], asset["name"])
            os.makedirs(os.path.join(out_dir, os.path.dirname(rel_path)), exist_ok=True)
            with open(os.path.join(out_dir, rel_path), "wb") as f:
                f.write(data)
            model = MODEL_KEYS[m.group(2)]
            assets[model if not m.group(3) else "%s:%s" % (model, m.group(3))] = {
                "path": rel_path,
                "name": asset["name"],
                "size": len(data),
                "sha256": hashlib.sha256(data).hexdigest(),
            }
        # A language counts only when both MD-UV380/390 models have it; in a trial, when any model has it.
        if trial:
            langs = [l for l in LANG_ORDER if any(k.endswith(":" + l) for k in assets)]
        else:
            langs = [l for l in LANG_ORDER if all(("%s:%s" % (m, l)) in assets for m in MD_MODELS)]
        entry = {"tag": rel["tag_name"], "published": rel["published_at"], "url": rel["html_url"], "assets": assets}
        if langs:
            entry["languages"] = langs
        if langs or all(m in assets for m in MD_MODELS):
            (trials if trial else listed).append(entry)
            print("%s%s: %s" % (rel["tag_name"], " (trial)" if trial else "", ", ".join(sorted(assets))))
        else:
            print("%s: skipped, missing firmware files" % rel["tag_name"])

    listed.sort(key=lambda r: r["published"], reverse=True)
    trials.sort(key=lambda r: r["published"], reverse=True)
    with open(os.path.join(out_dir, "firmware", "index.json"), "w", newline="\n") as f:
        json.dump({"repository": repo, "releases": listed, "trials": trials}, f, indent=1)


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
