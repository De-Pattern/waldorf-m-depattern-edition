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
case $files in
  win32-*) mv "$dir/electron.exe" "$dir/M Librarian.exe"; resources="$dir/resources";;
  linux-*) mv "$dir/electron" "$dir/m-librarian"; resources="$dir/resources";;
  darwin-*) mv "$dir/Electron.app" "$dir/M Librarian.app"; resources="$dir/M Librarian.app/Contents/Resources";;
esac
rm -f "$resources/default_app.asar"
mkdir "$resources/app"
cp librarian/app/main.js site/index.html "$resources/app/"
mv "$resources/app/index.html" "$resources/app/m-librarian.html"
sed "s/\"version\":\"[^\"]*\"/\"version\":\"$version\"/" librarian/app/package.json > "$resources/app/package.json"
cp LICENSE "$dir/LICENSE M Librarian.txt"
if [ "$files" = darwin-arm64 ]; then
  codesign --force --deep --sign - "$dir/M Librarian.app"
  ditto -ck --keepParent "$dir" "out/M-Librarian-$name.zip"
else
  (cd work && zip -qr9 "../out/M-Librarian-$name.zip" "M Librarian")
fi
