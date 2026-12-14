# SPDX-License-Identifier: GPL-3.0-or-later
"""PlatformIO pre-build script: embed web/index.html into src/_index_html.h.

The frontend lives as a normal, editable HTML file in web/index.html.
This script regenerates the C header on every build so the firmware always
serves the current page. Do not edit src/_index_html.h by hand.
"""

import os
from datetime import datetime

import SCons.Script  # noqa: F401  (provided by PlatformIO)

Import("env")


def generate(source=None, target=None, env=None):
    root = env["PROJECT_DIR"] if env else os.getcwd()
    html_path = os.path.join(root, "web", "index.html")
    out_path = os.path.join(root, "src", "_index_html.h")

    with open(html_path, encoding="utf-8") as f:
        html = f.read()

    # Stamp the build time so the served page shows which firmware it came
    # from (guards against stale browser caches of the frontend).
    html = html.replace(
        "__BUILD__", datetime.now().strftime("%Y-%m-%d %H:%M"))

    if ')HTML"' in html:
        raise Exception("web/index.html contains the raw-string delimiter "
                        "')HTML\"' - please rename the delimiter")

    banner = ("// SPDX-License-Identifier: GPL-3.0-or-later\n"
              "// AUTO-GENERATED from web/index.html by tools/embed_html.py "
              "- do not edit.\n")
    body = (banner + '#pragma once\n#include <pgmspace.h>\n\n' +
            'static const char INDEX_HTML[] PROGMEM = R"HTML(\n' +
            html + ')HTML";\n')

    with open(out_path, "w", encoding="utf-8") as f:
        f.write(body)

    print("embed_html: %s (%d bytes) -> src/_index_html.h"
          % (html_path, len(html)))


# Run now: "pre:" scripts execute before any source file is compiled, so
# the generated header always exists by the time web.cpp is built.
generate(env=env)
