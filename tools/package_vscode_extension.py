#!/usr/bin/env python3
"""Package the VS Code extension for modders (mods_sdk/vscode) as a .vsix.

    python tools/package_vscode_extension.py [--version X.Y.Z[-rc.N]] [--out DIR]

Writes DIR/awakening_of_mono-<version>-vscode.vsix (default DIR: dist/ in the checkout, untracked) for VS Code's "Install
from VSIX". Without --version, the version is package.json's. VS Code takes only X.Y.Z, so the manifests inside leave the
pre-release part out; the file's name keeps it. The definition files (mods_sdk/annotations), the settings
(mods_sdk/template/.luarc.json), the licence and the icon come from their one place in the repository. The same files and
Python give the same bytes.
Exit: 0 ok / 2 failed.
"""
import argparse
import json
import os
import re
import sys
import zipfile
from xml.sax.saxutils import escape, quoteattr

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "mods_sdk", "vscode")
ANNOTATIONS = os.path.join(ROOT, "mods_sdk", "annotations")
NUMBER = r"(?:0|[1-9][0-9]*)"
IDENT = r"(?:%s|[0-9]*[A-Za-z-][0-9A-Za-z-]*)" % NUMBER
VERSION = re.compile(r"(%s\.%s\.%s)(?:-%s(?:\.%s)*)?" % (NUMBER, NUMBER, NUMBER, IDENT, IDENT))
CONTENT_TYPES = {".js": "application/javascript", ".json": "application/json", ".lua": "text/plain", ".md": "text/markdown",
                 ".png": "image/png", ".txt": "text/plain", ".vsixmanifest": "text/xml"}


def read(path):
    """The file's bytes; text with LF line ends, whatever the checkout has."""
    with open(path, "rb") as f:
        data = f.read()
    return data if path.endswith(".png") else data.replace(b"\r\n", b"\n")


def content_types():
    return ('<?xml version="1.0" encoding="utf-8"?>\n'
            '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">\n%s</Types>\n'
            % "".join('  <Default Extension="%s" ContentType="%s"/>\n' % x for x in sorted(CONTENT_TYPES.items())))


def vsix_manifest(package):
    url = package["homepage"]
    properties = (("Microsoft.VisualStudio.Code.Engine", package["engines"]["vscode"]),
                  ("Microsoft.VisualStudio.Code.ExtensionDependencies", ",".join(package["extensionDependencies"])),
                  ("Microsoft.VisualStudio.Code.ExtensionPack", ""),
                  ("Microsoft.VisualStudio.Code.ExtensionKind", "workspace"),
                  ("Microsoft.VisualStudio.Services.Links.Source", url),
                  ("Microsoft.VisualStudio.Services.GitHubFlavoredMarkdown", "true"))
    assets = (("Microsoft.VisualStudio.Code.Manifest", "package.json"),
              ("Microsoft.VisualStudio.Services.Content.Details", "README.md"),
              ("Microsoft.VisualStudio.Services.Content.License", "LICENSE.txt"),
              ("Microsoft.VisualStudio.Services.Icons.Default", package["icon"]))
    return """<?xml version="1.0" encoding="utf-8"?>
<PackageManifest Version="2.0.0" xmlns="http://schemas.microsoft.com/developer/vsx-schema/2011">
  <Metadata>
    <Identity Language="en-US" Id=%s Version=%s Publisher=%s/>
    <DisplayName>%s</DisplayName>
    <Description xml:space="preserve">%s</Description>
    <Categories>%s</Categories>
    <GalleryFlags>Public</GalleryFlags>
    <Properties>
%s    </Properties>
    <License>extension/LICENSE.txt</License>
    <Icon>extension/%s</Icon>
  </Metadata>
  <Installation>
    <InstallationTarget Id="Microsoft.VisualStudio.Code"/>
  </Installation>
  <Dependencies/>
  <Assets>
%s  </Assets>
</PackageManifest>
""" % (quoteattr(package["name"]), quoteattr(package["version"]), quoteattr(package["publisher"]),
       escape(package["displayName"]), escape(package["description"]), escape(",".join(package["categories"])),
       "".join("      <Property Id=%s Value=%s/>\n" % (quoteattr(k), quoteattr(v)) for k, v in properties),
       escape(package["icon"]),
       "".join('    <Asset Type="%s" Path="extension/%s" Addressable="true"/>\n' % x for x in assets))


def contents(version):
    """Every (path in the archive, bytes)."""
    package = json.loads(read(os.path.join(SRC, "package.json")))
    package["version"] = version
    out = [("[Content_Types].xml", content_types().encode()),
           ("extension.vsixmanifest", vsix_manifest(package).encode()),
           ("extension/package.json", (json.dumps(package, indent=2) + "\n").encode())]
    files = {"extension.js": os.path.join(SRC, "extension.js"),
             "README.md": os.path.join(SRC, "README.md"),
             "LICENSE.txt": os.path.join(ROOT, "LICENSE"),
             "luarc.json": os.path.join(ROOT, "mods_sdk", "template", ".luarc.json"),
             package["icon"]: os.path.join(ROOT, "tools", "data", "app_icon", "awakening_of_mono.png")}
    annotations = sorted(f for f in os.listdir(ANNOTATIONS) if f.endswith(".lua"))
    if not annotations:
        raise ValueError("mods_sdk/annotations holds no .lua file")
    files.update(("annotations/" + f, os.path.join(ANNOTATIONS, f)) for f in annotations)
    return out + [("extension/" + name, read(files[name])) for name in sorted(files)]


def build(version, out_dir):
    if version is None:
        version = json.loads(read(os.path.join(SRC, "package.json")))["version"]
    m = VERSION.fullmatch(version)
    if not m:
        raise ValueError("%r is not a version like 1.2.3 or 1.2.3-rc.1" % version)
    entries = contents(m.group(1))
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, "awakening_of_mono-%s-vscode.vsix" % version)
    with zipfile.ZipFile(path + ".tmp", "w") as z:
        for name, data in entries:
            info = zipfile.ZipInfo(name, date_time=(2026, 1, 1, 0, 0, 0))
            info.create_system = 0  # else it is the system the tool runs on
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, data)
    os.replace(path + ".tmp", path)
    return path, len(entries)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--version", help="the release's version, X.Y.Z or X.Y.Z-rc.N (default: package.json's)")
    ap.add_argument("--out", default=os.path.join(ROOT, "dist"))
    a = ap.parse_args()
    try:
        path, count = build(a.version, a.out)
    except (OSError, ValueError, KeyError) as e:
        print("package_vscode_extension: %s" % e, file=sys.stderr)
        return 2
    print("%s: %d files, %d bytes" % (path, count, os.path.getsize(path)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
