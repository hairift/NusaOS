export FONTCONFIG_FILE=/opt/nusa/font.conf
export XDG_RUNTIME_DIR=/tmp
feh --no-fehbg --bg-fill /opt/nusa/padar.png
if [ -f "$HOME/latarku.png" ]; then feh --no-fehbg --bg-fill "$HOME/latarku.png"; fi
exec jwm
