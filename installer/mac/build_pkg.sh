#!/usr/bin/env bash
# Builds CKT-<version>-mac.pkg from a finished Release build.
# Usage: installer/mac/build_pkg.sh <build-dir> <version>
# Optional environment (leave unset for an unsigned test installer):
#   CKT_APP_SIGN_ID        "Developer ID Application: <Name> (<TEAMID>)"
#   CKT_INSTALLER_SIGN_ID  "Developer ID Installer: <Name> (<TEAMID>)"
#   CKT_NOTARY_PROFILE     keychain profile made with `xcrun notarytool store-credentials`
set -euo pipefail

BUILD_DIR="${1:?build dir}"
VERSION="${2:?version}"
ART="$BUILD_DIR/CKT_artefacts/Release"
OUT="$BUILD_DIR/installer"
STAGE="$OUT/stage"
ID="com.mceastlandmedia.ckt"

rm -rf "$OUT"; mkdir -p "$STAGE/vst3" "$STAGE/au" "$STAGE/app" "$OUT/pkgs"

cp -R "$ART/VST3/CKT.vst3"       "$STAGE/vst3/"
cp -R "$ART/AU/CKT.component"    "$STAGE/au/"
cp -R "$ART/Standalone/CKT.app"  "$STAGE/app/"

if [[ -n "${CKT_APP_SIGN_ID:-}" ]]; then
  for b in "$STAGE/vst3/CKT.vst3" "$STAGE/au/CKT.component" "$STAGE/app/CKT.app"; do
    codesign --force --deep --timestamp --options runtime --sign "$CKT_APP_SIGN_ID" "$b"
    codesign --verify --deep --strict "$b"
  done
else
  # No Developer ID: sign "ad hoc" so Apple Silicon Macs will load the plugin (macOS still asks the user to approve the installer once).
  for b in "$STAGE/vst3/CKT.vst3" "$STAGE/au/CKT.component" "$STAGE/app/CKT.app"; do
    codesign --force --deep --sign - "$b"
  done
fi

pkgbuild --root "$STAGE/vst3" --identifier "$ID.vst3" --version "$VERSION" \
         --install-location "/Library/Audio/Plug-Ins/VST3" "$OUT/pkgs/CKT-VST3.pkg"
pkgbuild --root "$STAGE/au" --identifier "$ID.au" --version "$VERSION" \
         --install-location "/Library/Audio/Plug-Ins/Components" "$OUT/pkgs/CKT-AU.pkg"
pkgbuild --root "$STAGE/app" --identifier "$ID.app" --version "$VERSION" \
         --install-location "/Applications" "$OUT/pkgs/CKT-App.pkg"

cat > "$OUT/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>CKT ${VERSION}</title>
  <organization>com.mceastlandaudio</organization>
  <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <os-version min="11.0"/>
  <choices-outline>
    <line choice="vst3"/>
    <line choice="au"/>
    <line choice="app"/>
  </choices-outline>
  <choice id="vst3" title="CKT VST3 (Ableton Live and most DAWs)"><pkg-ref id="$ID.vst3"/></choice>
  <choice id="au"   title="CKT Audio Unit (Logic, GarageBand)"><pkg-ref id="$ID.au"/></choice>
  <choice id="app"  title="CKT Standalone app"><pkg-ref id="$ID.app"/></choice>
  <pkg-ref id="$ID.vst3" version="$VERSION">CKT-VST3.pkg</pkg-ref>
  <pkg-ref id="$ID.au"   version="$VERSION">CKT-AU.pkg</pkg-ref>
  <pkg-ref id="$ID.app"  version="$VERSION">CKT-App.pkg</pkg-ref>
</installer-gui-script>
XML

PKG="$OUT/CKT-${VERSION}-mac.pkg"
SIGN_ARGS=()
[[ -n "${CKT_INSTALLER_SIGN_ID:-}" ]] && SIGN_ARGS=(--sign "$CKT_INSTALLER_SIGN_ID")
productbuild --distribution "$OUT/distribution.xml" --package-path "$OUT/pkgs" ${SIGN_ARGS[@]+"${SIGN_ARGS[@]}"} "$PKG"

if [[ -n "${CKT_NOTARY_PROFILE:-}" && -n "${CKT_INSTALLER_SIGN_ID:-}" ]]; then
  xcrun notarytool submit "$PKG" --keychain-profile "$CKT_NOTARY_PROFILE" --wait
  xcrun stapler staple "$PKG"
fi

echo "Built $PKG"
