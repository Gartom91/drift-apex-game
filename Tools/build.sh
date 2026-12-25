# Kompilacja z zawsze świeżym dziennikiem i skrótem błędów: build.sh [game]
cd "$(dirname "$0")/.."; rm -f Intermediate/build.log; cmd //c "Tools\\build.cmd $1" > Intermediate/build.log 2>&1; python Tools/errors.py Intermediate/build.log 30 | grep -v C4996 | tail -12; grep -q "Result: Succeeded" Intermediate/build.log
