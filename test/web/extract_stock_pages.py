#!/usr/bin/env python3
"""Unpacks the web pages of the stock interface from a precompiled backend library.

The pages of Home, Settings and Stats exist only inside libBackend_<board>.a, as
gzip blobs. The browser test needs them to check the menu wrapper against the real
thing. They are not part of this repository, so nothing unpacked here is committed.

    python3 extract_stock_pages.py <libBackend_xxx.a | version> <output directory>

Given a version such as 0.0.6, the esp8266 library of that release is downloaded.
"""
import os
import sys
import urllib.request
import zlib

# web_embedder.py walks the directory in this order, the css first
NAMES = [
    "css/hyperk.css", "stats.html",
    "settings_wifi.js", "settings_wifi.html",
    "settings_ota.js", "settings_ota.html",
    "settings_network.js", "settings_network.html",
    "settings_light_preset.js", "settings_light_preset.html",
    "settings_led_hardware.js", "settings_led_hardware.html",
    "settings.html", "index.html",
]
TITLES = {"stats.html": "Stats - Hyperk", "settings.html": "Settings - Hyperk", "index.html": "<title>Hyperk</title>"}


def main():
    source, target = sys.argv[1], sys.argv[2]
    if os.path.exists(source):
        data = open(source, "rb").read()
    else:
        url = "https://github.com/awawa-dev/Hyperk-Backend/releases/download/%s/libBackend_esp8266.a" % source
        print("downloading", url)
        data = urllib.request.urlopen(url, timeout=60).read()

    blobs = []
    at = 0
    while True:
        at = data.find(b"\x1f\x8b\x08", at)
        if at < 0:
            break
        try:
            text = zlib.decompressobj(31).decompress(data[at:at + 400000])
            if len(text) > 50:
                blobs.append(text)
        except zlib.error:
            pass
        at += 1

    if len(blobs) != len(NAMES):
        sys.exit("expected %d embedded files, found %d: the stock interface changed, adjust NAMES" % (len(NAMES), len(blobs)))

    for name, text in zip(NAMES, blobs):
        if name in TITLES and TITLES[name].encode() not in text:
            sys.exit("%s does not look like the expected page, adjust NAMES" % name)
        path = os.path.join(target, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        open(path, "wb").write(text)
    print("unpacked %d files to %s" % (len(blobs), target))


if __name__ == "__main__":
    main()
