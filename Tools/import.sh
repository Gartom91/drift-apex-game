# Szybki import siatek trasy: 4 procesy naraz, każdy bierze co czwartą siatkę. import.sh [folder gry]
cd "$(dirname "$0")"; for i in 0 1 2 3; do MANY=6 bash ue.sh "import_world$i" -run=DriftImport -Only=world -Part=$i -Of=4 -nullrhi & done; wait
