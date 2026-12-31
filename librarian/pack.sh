#!/bin/sh
# pack.sh FILES NAME VERSION ELECTRON: the librarian as a desktop app in out/M-Librarian-NAME.zip, around Electron's own
# build for FILES (win32-x64, linux-x64, darwin-arm64). Run it in the top folder.
set -eu
files=$1 name=$2 version=$3 electron=$4
from=https://github.com/electron/electron/releases/download/v$electron
zip=electron-v$electron-$files.zip
rm -rf work && mkdir -p work out
curl -sfL -o "work/$zip" "$from/$zip"
curl -sfL "$from/SHASUMS256.txt" | grep "\*$zip\$" > work/sum
(cd work && if command -v sha256sum > /dev/null; then sha256sum -c sum; else shasum -a 256 -c sum; fi)
dir="work/M Librarian"
mkdir "$dir"
if [ "$files" = darwin-arm64 ]; then ditto -xk "work/$zip" "$dir"; else unzip -q "work/$zip" -d "$dir"; fi
icons=web/look/icons
case $files in
  win32-*) mv "$dir/electron.exe" "$dir/M Librarian.exe"; resources="$dir/resources";;
  linux-*) mv "$dir/electron" "$dir/m-librarian"; resources="$dir/resources";;
  darwin-*) mv "$dir/Electron.app" "$dir/M Librarian.app"; resources="$dir/M Librarian.app/Contents/Resources";;
esac
rm -f "$resources/default_app.asar"
mkdir "$resources/app"
cp librarian/app/main.js site/index.html site/patcher.html "$resources/app/"
cp web/look/icons/icon-512.png "$resources/app/icon.png"
mv "$resources/app/index.html" "$resources/app/m-librarian.html"
sed "s/\"version\":\"[^\"]*\"/\"version\":\"$version\"/" librarian/app/package.json > "$resources/app/package.json"
cp LICENSE "$dir/LICENSE M Librarian.txt"
case $files in
  win32-*)            # the icon and the names in the .exe itself
    (cd work && npm install --silent --no-audit --no-fund --prefix tools resedit@2.0.3 > /dev/null)
    NODE_PATH=work/tools/node_modules node librarian/exe_icon.cjs "$dir/M Librarian.exe" "$icons/icon.ico" "$version";;
  darwin-*)
    mkdir work/icon.iconset
    for size in 16 32 128 256; do
      sips -z $size $size "$icons/icon-512.png" --out "work/icon.iconset/icon_${size}x$size.png" > /dev/null
      sips -z $((size * 2)) $((size * 2)) "$icons/icon-512.png" --out "work/icon.iconset/icon_${size}x$size@2x.png" > /dev/null
    done
    iconutil -c icns work/icon.iconset -o "$resources/electron.icns"
    plist="$dir/M Librarian.app/Contents/Info.plist"
    for key in CFBundleName CFBundleDisplayName; do plutil -replace $key -string "M Librarian" "$plist"; done
    plutil -replace CFBundleIdentifier -string io.github.de-pattern.m-librarian "$plist"
    plutil -replace CFBundleShortVersionString -string "$version" "$plist";;
esac
if [ "$files" = darwin-arm64 ]; then
  codesign --force --deep --sign - "$dir/M Librarian.app"
  ditto -ck --keepParent "$dir" "out/M-Librarian-$name.zip"
else
  (cd work && zip -qr9 "../out/M-Librarian-$name.zip" "M Librarian")
fi
