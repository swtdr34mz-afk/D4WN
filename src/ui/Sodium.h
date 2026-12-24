/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
#pragma once
#include "Theme.h"
namespace sodium   /* BEAT's colours: one lamp, everything else is ash */
{
    const Colour ROOM (0xff060504), LIT (theme::calm() ? 0xffcf9450 : 0xffffa333), HOT (theme::calm() ? 0xffe2cda4 : 0xffffe2a8), ASH (0xffd8c9b0), COLD (0xff8a7862);
    inline Colour ash (float a) { return ASH.withAlpha (a); }
}
