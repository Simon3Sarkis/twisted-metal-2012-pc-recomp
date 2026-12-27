// Twisted Metal's own look for the setup window (shared/ui/native_setup.h: Skin): burnt sheet metal, torn bars of red paint, the letters of the settings program. The Linux setup is painted by the same formulas (art.h)
#pragma once
#include "../shared/ui/native_setup.h"
#include <memory>
namespace tmx::ui { std::shared_ptr<const rex::ui::setup::Skin> skin_now(); }      // always the same one; painted for each size when it is asked for, on the window's thread
