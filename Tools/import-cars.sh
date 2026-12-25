# Import wszystkich aut z Tools/cars.sh: trzy procesy naraz. import-cars.sh [grupy aut, np. "s13x,kumo oni"]
cd "$(dirname "$0")"; n=0; for g in ${1:-s13x,kumo,shogun raijin,oni,kaiser vento,hannya}; do MANY=4 bash ue.sh "import_auta$n" -run=DriftImport -Only=cars -Car=$g -Game=x -nullrhi & n=$((n+1)); done; wait
