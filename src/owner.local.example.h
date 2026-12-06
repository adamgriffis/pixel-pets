// Copy to src/owner.local.h (git-ignored) to give device builds a default
// owner name. The parent page (/pets) can change it later; the name saved on
// the device wins over this default. Never commit owner.local.h.
#pragma once
#define PIXEL_PETS_OWNER "Your kid's name"
