#!/bin/bash
# Web build, everything a web server needs will be in build-web/dist
#
# usage: web/build.sh [Release|Debug|RelWithDebInfo]
#
# EMSDK - path of the Emscripten SDK (https://emscripten.org), ~/git/vendor/emsdk by default

set -e

TYPE="${1:-Release}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/build-web"
DIST="$OUT/dist"
EMSDK="${EMSDK:-$HOME/git/vendor/emsdk}"
RESOURCES="$ROOT/Demo/Resources"
JOBS="$(nproc)"

mkdir -p "$DIST" "$OUT/trees/Resources/Models"


# ---------------------------------------------------------------- Data

# The collision trees, so that the game doesn't have to make them while loading.
# They are for the level's terrains and for the models that have LoadBSP=1.
make_trees() {
	local tool="$OUT/CollisionTrees" trees="$OUT/trees/Resources/Models"
	"${CXX:-c++}" -O2 -w -I"$ROOT/VectorLib" -I"$ROOT/GameRunTime" -I"$ROOT/GameRunTimeLib" \
		"$ROOT"/web/CollisionTrees.cpp "$ROOT"/VectorLib/{VectorLib,GBSFiles,GCMFiles}.cpp "$ROOT"/GameRunTimeLib/{PlatformDependent,Benchmark}.cpp \
		-o "$tool"
	{
		tr -d '\r' < "$RESOURCES/Scripts/GameResources.cfg" |
			sed -n -e '/Archivo=/{s|.*/||;s|\.ase$||;h;}' -e '/LoadBSP=1/{g;p;}'
		basename -s .gcm "$RESOURCES"/Models/{Level*Terrain,Background}.gcm
	} | sort -u | while read -r name; do
		[ "$trees/$name.gbs" -nt "$RESOURCES/Models/$name.gcm" ] || echo "$name"
	done | xargs -P"$JOBS" -I{} "$tool" "$RESOURCES/Models/{}.gcm" "$trees/{}.gbs" > /dev/null
}

# One package with what the game needs, without the sources of the models and pictures, and without the editors.
# The same files always give the same package, so browsers can keep it.
pack_data() {
	make_trees
	# web/Player has keys that browsers don't use themselves, like Ctrl+W.
	cd "$ROOT/Demo"
	find Resources/{GUI,Models,Scripts,Shaders,Sounds,Textures} Resources/*.ges Player/HighScores.cfg -type f \
		\( -name '*.cfg' -o -name '*.ges' -o -name '*.gcm' -o -name '*.png' -o -name '*.ogg' -o -name '*.c' \) \
		! -name FormationEditorTerrain.gcm ! -name WaterA.png ! -name GameGUI_LR.cfg > "$OUT/files"
	(cd "$OUT/trees" && find Resources -type f) > "$OUT/treefiles"
	tar --create --file="$OUT/data.tar" --format=ustar --sort=name --mtime=@0 --owner=0 --group=0 --numeric-owner --mode=644 \
		--files-from=<(sort "$OUT/files") -C "$OUT/trees" --files-from=<(sort "$OUT/treefiles") \
		-C "$ROOT/web" Player/PlayerProfiles.cfg
	if ! cmp -s "$OUT/data.tar" "$OUT/packed.tar" || [ ! -f "$DIST/data.tar.gz" ]; then
		gzip -9 -n -c "$OUT/data.tar" > "$OUT/data.tar.gz"
		mv "$OUT/data.tar.gz" "$DIST/data.tar.gz"
		cp "$OUT/data.tar" "$OUT/packed.tar"
	fi
}

pack_data &
PACKING=$!


# ---------------------------------------------------------------- Program

# shellcheck disable=SC1091
source "$EMSDK/emsdk_env.sh" 2> /dev/null
emcmake cmake -S "$ROOT" -B "$OUT/$TYPE" -DCMAKE_BUILD_TYPE="$TYPE" > /dev/null
cmake --build "$OUT/$TYPE" -j"$JOBS"
cp "$OUT/$TYPE"/Demo/Bin/Release/GameEngine.{js,wasm} "$DIST/"

wait "$PACKING"


# ---------------------------------------------------------------- Page

# The hashes make browsers keep the files until there are new ones.
hash() { cat "$@" | sha256sum | cut -c1-16; }
sed -e "s/@DATA_HASH@/$(hash "$DIST/data.tar.gz")/" \
    -e "s/@DATA_SIZE@/$(stat -c %s "$OUT/data.tar")/" \
    -e "s/@GAME_HASH@/$(hash "$DIST"/GameEngine.{js,wasm})/" \
    "$ROOT/web/page.js" > "$DIST/page.js"
SIZE="$(( ($(stat -c %s "$DIST/data.tar.gz" "$DIST"/GameEngine.{js,wasm} | paste -sd+) + 500000) / 1000000 ))"
sed -e "s/@DOWNLOAD_SIZE@/$SIZE/" "$ROOT/web/index.html" > "$DIST/index.html"
cp "$ROOT"/web/{touch.js,icon.png} "$ROOT/License.txt" "$DIST/"
echo "Done, see $DIST"
