# Zdjęcia z oryginału: oryg.sh "<parametry strony>" "<sekundy:kod|sekundy:zdjecie nazwa|...>"
. "$(dirname "${BASH_SOURCE[0]}")/sciezki.sh"; export MSYS2_ARG_CONV_EXCL="*"; cd "$(dirname "$0")/.."; G="${GAME:-$ORYGINAL}"; timeout ${LIMIT:-120} env -u ELECTRON_RUN_AS_NODE Intermediate/electron/dist/electron.exe Tools/oryg.cjs "$G" "$1" "$2"; echo "kod $?"
