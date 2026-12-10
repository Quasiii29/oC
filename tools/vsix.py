#!/usr/bin/env python3
"""Packages editors/vscode as a .vsix, the file VS Code installs extensions from, with Python's
standard library only (the layout @vscode/vsce writes: a zip with the extension under extension/,
a manifest and a content-types list). Usage: vsix.py OUT.vsix"""
import json
import sys
import zipfile
from pathlib import Path
from xml.sax.saxutils import escape

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "editors" / "vscode"

MANIFEST = """<?xml version="1.0" encoding="utf-8"?>
<PackageManifest Version="2.0.0" xmlns="http://schemas.microsoft.com/developer/vsx-schema/2011" xmlns:d="http://schemas.microsoft.com/developer/vsx-schema-design/2011">
  <Metadata>
    <Identity Language="en-US" Id="{name}" Version="{version}" Publisher="{publisher}" />
    <DisplayName>{display}</DisplayName>
    <Description xml:space="preserve">{description}</Description>
    <Tags></Tags>
    <Categories>{categories}</Categories>
    <GalleryFlags>Public</GalleryFlags>
    <Properties>
      <Property Id="Microsoft.VisualStudio.Code.Engine" Value="{engine}" />
      <Property Id="Microsoft.VisualStudio.Code.ExtensionDependencies" Value="" />
      <Property Id="Microsoft.VisualStudio.Code.ExtensionPack" Value="" />
      <Property Id="Microsoft.VisualStudio.Code.ExtensionKind" Value="workspace" />
      <Property Id="Microsoft.VisualStudio.Code.LocalizedLanguages" Value="" />
      <Property Id="Microsoft.VisualStudio.Services.GitHubFlavoredMarkdown" Value="true" />
      <Property Id="Microsoft.VisualStudio.Services.Content.Pricing" Value="Free" />
    </Properties>
    <License>extension/LICENSE.txt</License>
  </Metadata>
  <Installation>
    <InstallationTarget Id="Microsoft.VisualStudio.Code" />
  </Installation>
  <Dependencies />
  <Assets>
    <Asset Type="Microsoft.VisualStudio.Code.Manifest" Path="extension/package.json" Addressable="true" />
    <Asset Type="Microsoft.VisualStudio.Services.Content.Details" Path="extension/README.md" Addressable="true" />
    <Asset Type="Microsoft.VisualStudio.Services.Content.License" Path="extension/LICENSE.txt" Addressable="true" />
  </Assets>
</PackageManifest>
"""


def main():
    if len(sys.argv) != 2:
        sys.exit("usage: vsix.py OUT.vsix")
    pkg = json.loads((SRC / "package.json").read_text(encoding="utf-8"))
    files = {"extension/" + p.relative_to(SRC).as_posix(): p.read_bytes()
             for p in sorted(SRC.rglob("*")) if p.is_file() and p.suffix != ".vsix"}
    files["extension/LICENSE.txt"] = (ROOT / "LICENSE-MIT").read_bytes()
    suffixes = sorted({Path(name).suffix for name in files} | {".vsixmanifest"})
    types = "".join('<Default Extension="%s" ContentType="%s"/>' % (s, {
        ".json": "application/json", ".js": "application/javascript", ".md": "text/markdown",
        ".txt": "text/plain", ".vsixmanifest": "text/xml"}.get(s, "application/octet-stream")) for s in suffixes)
    manifest = MANIFEST.format(
        name=escape(pkg["name"]), version=escape(pkg["version"]), publisher=escape(pkg["publisher"]),
        display=escape(pkg.get("displayName", pkg["name"])), description=escape(pkg.get("description", "")),
        categories=escape(",".join(pkg.get("categories", []))), engine=escape(pkg["engines"]["vscode"]))
    with zipfile.ZipFile(sys.argv[1], "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("extension.vsixmanifest", manifest)
        z.writestr("[Content_Types].xml", '<?xml version="1.0" encoding="utf-8"?>\n'
                   '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">%s</Types>' % types)
        for name, data in files.items():
            z.writestr(name, data)


if __name__ == "__main__":
    main()
