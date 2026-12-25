// Porównanie z oryginałem: odtwarza nagrane wejścia (Tools/reference.mjs) i mierzy różnice. Ten sam kod działa w konsoli i w Unrealu.
#pragma once
#include <string>
#include <vector>
#include "Drift/Maths.h"
namespace drift {
/** Części porównania, niezależne od siebie: plac, trasy, teren, powrot, przejazdy, uszkodzenia. */
DRIFTCORE_API const std::vector<std::string>& CompareParts();
/** Raport jednej części w Markdown. ok: czy wszystko mieści się w tolerancji. */
DRIFTCORE_API std::string ComparePart(const std::string& file, const std::string& part, bool& ok);
/** Wszystkie części naraz, każda w osobnym wątku. */
DRIFTCORE_API std::string CompareWithOriginal(const std::string& file, bool& ok);
}
