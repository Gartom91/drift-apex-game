# Ścieżki zależne od komputera. Własne wpisz do Tools/sciezki.local.sh (nie trafia do repozytorium): SILNIK to folder silnika, ORYGINAL to folder z grą 1.1.1, z której powstają dane tras.
_S="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; [ -f "$_S/sciezki.local.sh" ] && . "$_S/sciezki.local.sh"; SILNIK="${SILNIK:-/c/Program Files/Epic Games/UE_5.8}"; ORYGINAL="${ORYGINAL:-C:/UE5/DriftApex-oryginal}"
# ZEN: prawdziwe miejsce pamięci podręcznej silnika, gdy leży na innym dysku za skrótem katalogu (Tools/engine.cmd). Użycie: env "${ZEN[@]}" program
_Z="$(cygpath -u "$LOCALAPPDATA")/UnrealEngine/Common/Zen"; ZEN=(); [ -L "$_Z" ] && ZEN=("UE-ZenDataPath=$(cygpath -w "$(readlink -f "$_Z")/Data")")
