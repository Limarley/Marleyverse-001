#!/bin/bash
# Mac installer: puts the VST3 and the AU in /Library/Audio/Plug-Ins.
# Usage: build-pkg.sh <folder with the .vst3, the .component and LICENSE> <version> <output.pkg>
set -euo pipefail
src=$1 version=$2 out=$3
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/root/VST3" "$work/root/Components" "$work/res"
ditto "$src/Marleyverse-001.vst3" "$work/root/VST3/Marleyverse-001.vst3"
ditto "$src/Marleyverse-001.component" "$work/root/Components/Marleyverse-001.component"
pkgbuild --analyze --root "$work/root" "$work/components.plist" > /dev/null
# Always install to the folder the hosts scan, and replace any other version
python3 - "$work/components.plist" <<'PY'
import plistlib, sys
with open(sys.argv[1], 'rb') as f: items = plistlib.load(f)
assert len(items) == 2, items
for i in items: i.update(BundleIsRelocatable=False, BundleIsVersionChecked=False, BundleOverwriteAction='upgrade')
with open(sys.argv[1], 'wb') as f: plistlib.dump(items, f)
PY
pkgbuild --root "$work/root" --component-plist "$work/components.plist" --identifier com.marleyverse.marleyverse001.pkg \
  --version "$version" --ownership recommended --install-location /Library/Audio/Plug-Ins "$work/plugins.pkg"
cp "$here/welcome.html" "$here/conclusion.html" "$src/LICENSE" "$work/res/"
sed "s/@VERSION@/$version/g" "$here/distribution.xml" > "$work/distribution.xml"
productbuild --distribution "$work/distribution.xml" --package-path "$work" --resources "$work/res" "$out"
