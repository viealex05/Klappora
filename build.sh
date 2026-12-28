#!/bin/bash
# Baut Klappora und packt build/Klappora-<Version>.zip fuer die Speicherkarte.
# Nutzt ein installiertes BlocksDS, sonst dessen Docker-Abbild.
set -e
cd "$(dirname "$0")"
V=$(cat VERSION)
if [ -d "${BLOCKSDS:-/opt/wonderful/thirdparty/blocksds/core}" ]; then
    make -j"$(nproc)"
else
    docker run --rm -v "$PWD":/work skylyrac/blocksds:slim-v2.1.0 \
        bash -c "apt-get update -qq && apt-get install -yqq --no-install-recommends python3 >/dev/null && make -j\$(nproc) && chown -R $(id -u):$(id -g) build"
fi
P=build/paket
rm -rf "$P" "build/Klappora-$V.zip"
mkdir -p "$P"
cp -r sdkarte/. "$P/"
cp build/SCFW.SC build/BOOT.NDS "$P/"
cp build/BOOT.NDS "$P/_klappora/klappora.nds"   # Reserve, falls BOOT.NDS ueberschrieben wird
cp LICENSE "$P/_klappora/LICENSE.txt"
cp README.de.md "$P/_klappora/LIESMICH.txt"
cp README.md "$P/_klappora/README.txt"
cp LIZENZEN.md "$P/_klappora/LIZENZEN.txt"
cp -r lizenzen "$P/_klappora/"
python3 -c 'import lzma, sys; sys.stdout.buffer.write(lzma.open("daten/usrcheat.dat.xz").read())' > "$P/_klappora/usrcheat.dat"
cp daten/usrcheat.txt "$P/_klappora/cheats.txt"
(cd "$P" && python3 -m zipfile -c "../Klappora-$V.zip" SCFW.SC BOOT.NDS _klappora)
echo "  FERTIG  build/Klappora-$V.zip"
