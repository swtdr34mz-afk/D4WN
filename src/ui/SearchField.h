/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* A search box that never gets in the way of PLAY: Space in an empty box is not a letter (nobody searches for a
   space), it goes on to the window and starts or stops the song. */
#pragma once
#include "../Common.h"

struct SearchField : public TextEditor
{
    bool keyPressed (const KeyPress& k) override
    {
        if (k.getKeyCode() == KeyPress::spaceKey && isEmpty()) return false;
        return TextEditor::keyPressed (k);
    }
};
