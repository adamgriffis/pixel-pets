#pragma once
// The kid who owns this device. Kept in NVS ("pets"/"owner") and set from
// the parent page (/pets). Never in the repository: a build can seed it from
// the git-ignored src/owner.local.h (copy owner.local.example.h). The
// simulator, which is public, uses a placeholder and its own page field.
#include "owner_text.h"

namespace owner {

const char* name();             // "" when not set
void        setName(const char* n);

}  // namespace owner
