#include "core/pro.h"

namespace grafite {

// Grafite compilato senza la cartella pro/.
std::unique_ptr<ProModule> makePro(Application &) { return std::make_unique<ProModule>(); }

} // namespace grafite
