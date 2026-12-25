#pragma once
// The simulation from the start of a mission to its end.
#include "logic/units.h"

namespace hgn::logic {
bool start(Logic*);
void clear(Logic*);                               // gives back everything that it holds
bool after_loading(Logic*, void* stream);
bool step(Logic*);                                // false: it is not running
void forget_sight(Brain*);

bool save_names(Logic*, base::XIIIStream*);       // of the pictures
bool load_names(Logic*, base::XIIIStream*);
bool save_propagators(Logic*, base::XIIIStream*);
bool load_propagators(Logic*, base::XIIIStream*);
bool save_checkmarks(Logic*, base::XIIIStream*);
bool load_checkmarks(Logic*, base::XIIIStream*);
bool save_soon(Logic*, base::XIIIStream*);        // the events of the next steps
bool load_soon(Logic*, base::XIIIStream*);
bool save_map(Map*, base::XIIIStream*);           // only the lists of things
bool load_map(Map*, base::XIIIStream*);
void release(Map*);

// Exported for the program: they work on the one simulation that there is.
bool save_world(base::XIIIStream*);
bool load_world(base::XIIIStream*);               // instead of the present one; the listeners stay
bool begin_world();
bool end_world();
bool compute();
} // namespace hgn::logic
