#!/bin/sh
# install-cage.sh - put a built pocket-cage on a Linux touch tablet (the W3-810), beside any pocket-tank.
#
#   w3tank/install-cage.sh [binary] [prefix]
#
# binary: the build to install (default sim/cagesim-w3tank: `make CAGE=1 W3TANK=1` in sim/).
# prefix: where it goes (default /opt/pocket-cage; run with sudo for /opt).
#
# Lays out what the sim reads from its working directory, as /opt/pocket-tank does:
#   <prefix>/sim/pocket-cage          the program
#   <prefix>/sim/pocket-cage.sh       the launcher: full screen, SDL's software renderer (the Atom's GPU has no GL driver)
#   <prefix>/model/out/               the 14M model and its tokenizer
#   <prefix>/assets/sounds/           the sound bank
#   <prefix>/pocket-cage.png          the menu's icon (a budgie on its perch: tools/make_cage_icon.sh)
# and a menu entry (Games) for the user who runs it: ~/.local/share/applications, or /usr/share/applications under sudo.
# The saves are the user's own: ~/.cache/pocket-cage/.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
BIN=${1:-$ROOT/sim/cagesim-w3tank}
PREFIX=${2:-/opt/pocket-cage}
[ -x "$BIN" ] || { echo "install-cage: no program at $BIN (cd sim && make CAGE=1 W3TANK=1)"; exit 1; }
for f in "$ROOT/model/out/model_q4.bin" "$ROOT/model/out/tokenizer.bin" "$ROOT/assets/sounds/sounds.bin"; do
    [ -f "$f" ] || { echo "install-cage: $f is missing"; exit 1; }
done
mkdir -p "$PREFIX/sim" "$PREFIX/model/out" "$PREFIX/assets/sounds"
cp "$BIN" "$PREFIX/sim/pocket-cage"
cp "$ROOT/model/out/model_q4.bin" "$ROOT/model/out/tokenizer.bin" "$PREFIX/model/out/"
cp "$ROOT/assets/sounds/sounds.bin" "$PREFIX/assets/sounds/"
cp "$ROOT/w3tank/pocket-cage.png" "$PREFIX/pocket-cage.png"
cat > "$PREFIX/sim/pocket-cage.sh" <<EOF
#!/bin/sh
# pocket-cage, full screen: turned to stand up on a landscape screen (pass --turn 3 to turn it the other way)
cd "$PREFIX/sim" && SDL_RENDER_DRIVER=software exec ./pocket-cage --fullscreen "\$@"
EOF
chmod 755 "$PREFIX/sim/pocket-cage" "$PREFIX/sim/pocket-cage.sh"
if [ "$(id -u)" = 0 ]; then APPS=/usr/share/applications; else APPS=$HOME/.local/share/applications; fi
mkdir -p "$APPS"
cat > "$APPS/pocket-cage.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Pocket Cage
Comment=Birds in a cage, kept by a tiny language model
Exec=$PREFIX/sim/pocket-cage.sh
Icon=$PREFIX/pocket-cage.png
Terminal=false
Categories=Game;Simulation;
EOF
echo "install-cage: $PREFIX/sim/pocket-cage.sh, and Pocket Cage under Games ($APPS)"
