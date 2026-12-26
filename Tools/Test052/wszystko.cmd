@echo off
rem Wszystkie testy poprawek fizyki 0.5.2; log w Intermediate\Test052\wszystko.log. Kod wyjscia != 0, gdy cokolwiek zawiodlo.
setlocal & cd /d "%~dp0..\.."
if not exist Intermediate\Test052 mkdir Intermediate\Test052
set "L=Intermediate\Test052\wszystko.log" & set "BAD=0"
echo === test052 (rdzen: a b c d e f g) > "%L%"
call Tools\Test052\test052.cmd >> "%L%" 2>&1 || set "BAD=1"
echo === regresje (s r p) >> "%L%"
call Tools\Test052\regresje.cmd >> "%L%" 2>&1 || set "BAD=1"
echo === determinizm miedzy procesami: dwa uruchomienia "d", te same skroty >> "%L%"
Intermediate\Test052\biezace\test052.exe d > Intermediate\Test052\d1.txt 2>&1 & Intermediate\Test052\biezace\test052.exe d > Intermediate\Test052\d2.txt 2>&1
findstr /b DIGEST Intermediate\Test052\d1.txt > Intermediate\Test052\g1.txt & findstr /b DIGEST Intermediate\Test052\d2.txt > Intermediate\Test052\g2.txt
fc Intermediate\Test052\g1.txt Intermediate\Test052\g2.txt >> "%L%" 2>&1 && (echo ZGODNE >> "%L%") || set "BAD=1"
echo === dax-valid.mjs >> "%L%"
node Tools\Test052\dax-valid.mjs >> "%L%" 2>&1 || set "BAD=1"
echo === zrodla.mjs >> "%L%"
node Tools\Test052\zrodla.mjs >> "%L%" 2>&1 || set "BAD=1"
echo === compare (biezace vs HEAD) >> "%L%"
call Tools\Test052\compare.cmd >> "%L%" 2>&1 || set "BAD=1"
echo === KONIEC, BAD=%BAD% >> "%L%"
type "%L%"
exit /b %BAD%
