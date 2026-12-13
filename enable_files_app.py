#!/usr/bin/env python3
"""Make the game's Documents folder visible in the iOS Files app.
usage: python3 enable_files_app.py in.ipa out.ipa"""
import sys, zipfile, plistlib, re
src, dst = sys.argv[1:3]
pat = re.compile(r"^Payload/[^/]+\.app/Info\.plist$")
with zipfile.ZipFile(src) as zi, zipfile.ZipFile(dst, "w", zipfile.ZIP_DEFLATED) as zo:
    done = False
    for it in zi.infolist():
        data = zi.read(it.filename)
        if pat.match(it.filename):
            pl = plistlib.loads(data)
            pl["UIFileSharingEnabled"] = True
            pl["LSSupportsOpeningDocumentsInPlace"] = True
            data = plistlib.dumps(pl, fmt=plistlib.FMT_BINARY)
            done = True
        zo.writestr(it, data)
    if not done:
        sys.exit("Info.plist not found in IPA")
print("ok ->", dst)
