#pragma once
#include <string>
#include "Drift/Car.h"
namespace drift { /** Pomiary jednego auta na każdej nawierzchni, tabela w Markdown. */ DRIFTCORE_API std::string SurfaceTable(const std::string& car, int level, bool full = false); /* full: fizyka wersji UE, z bryłą na zawieszeniu */ }
