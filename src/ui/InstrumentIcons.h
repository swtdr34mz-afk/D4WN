/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* Tiles for the instruments (right zone), the way Arturia shows its instruments: each one its own colour and a
 * 2-3 character code (F1, DRO, HZR ...), a small sign for what it is, the name under it. */
#pragma once
#include "../Card.h"
#include "../Session.h"
#include "DotFont.h"
#include "Theme.h"

namespace icons
{
enum Kind { keys, desk, drums, patch, other };

struct Look { Kind kind; uint32 body, accent; };

/* our instruments, those without a card (Card.h): their shape and colours; anything else gets a shape from its category and a colour from its name.
   No new names in here: a new plugin brings its card */
inline Look listLook (const String& nameIn, bool isDrum)
{
    const String n = nameIn.toUpperCase();
    struct E { const char* key; Kind k; uint32 body, accent; };
    static const E table[] = {
        { "ENDEGEL", drums, 0xff2e3236, 0xffffcf5c }, { "HERZRASEN", drums, 0xff1d1f24, 0xffff4d4d }, { "DRUMFRUIT", drums, 0xff2b2f35, 0xffff8a1f },
        { "HEXENKESSEL", drums, 0xff1a1a1a, 0xffffd400 }, { "HD-0815", drums, 0xff15171a, 0xffe8e8e8 },
        { "PILSNER", patch, 0xff202326, 0xfff2c14e }, { "T000R", drums, 0xff2a2a2d, 0xffff6a00 },
        { "COLLAPSE", drums, 0xff101418, 0xff5de8e0 }, { "FRANZ", drums, 0xff2c3138, 0xff9ad04a },
        { "DAUERWELLE", drums, 0xff1b1430, 0xffff3cac }, { "DAMPF", patch, 0xff23262a, 0xffc0c4c8 },
        { "PROBLEM 6", keys, 0xff1c1c1e, 0xffd84a3a }, { "PROBLEM 12", keys, 0xff161618, 0xffffb000 },
        { "REEVES", keys, 0xff19191b, 0xffff3b30 }, { "F1VE", keys, 0xff2d5ca8, 0xff00d4ff },
        { "TREEGONE", keys, 0xff121214, 0xffd8c49a }, { "OBERB", keys, 0xff1d2026, 0xff3fa0ff },
        { "SUPER GEMEIN", keys, 0xff202022, 0xffff2f6d }, { "HERRIN", desk, 0xff0e0e0e, 0xffc81e1e },
        { "SUPERLOVA", desk, 0xffb8d43a, 0xff1a1a1a }, { "PIPAPO", desk, 0xff1f2e5a, 0xff9fd3ff },
        { "KONSEQUENT", keys, 0xff1a1a1a, 0xff8b5a2b }, { "MATRATZE", patch, 0xff1b1b1d, 0xff8b5a2b },
        { "CRUISE", keys, 0xff262a2f, 0xffffc857 }, { "OASE", keys, 0xff2a2d33, 0xff2fd0a0 },
        { "DURST", keys, 0xff15151a, 0xff7a5cff }, { "JEIN", desk, 0xff1f2124, 0xff3dd6ff },
        { "YR-1998", desk, 0xff3a3d44, 0xffff5a1f }, { "SCH1T", keys, 0xff141414, 0xff4cff6a },
        { "UNFASSBAR", desk, 0xff1a1c20, 0xff00e0ff }, { "DR34MLESS", desk, 0xff141418, 0xff4a7dff },
        { "KIRRE", desk, 0xff1b1d22, 0xffff9500 }, { "SCHULTZ", desk, 0xff23252a, 0xffff4040 },
        { "SÜDPOL", keys, 0xffb3261e, 0xfff0f0f0 }, { "SUEDPOL", keys, 0xffb3261e, 0xfff0f0f0 },
        { "HOLYMOLY", keys, 0xff1d1f24, 0xff9b59ff }, { "HARTERMIST", desk, 0xff2b2f36, 0xffff4d2e },
        { "DOPPELKOPF", desk, 0xff26292e, 0xffffd34d }, { "HOLZWEG", patch, 0xff2a2a2a, 0xffb07a45 },
        { "U-BOOT", patch, 0xff262626, 0xff4fc3f7 }, { "SAUNA", patch, 0xff2b211a, 0xffff7043 },
        { "DROHNE", desk, 0xff191b1f, 0xffb388ff }, { "SOLARIUM", desk, 0xff1e1f22, 0xffffb300 },
        { "FIKH", desk, 0xff0d0d0f, 0xffff1a1a }, { "BA-55", desk, 0xffd9d9d9, 0xffff3b30 },
        { "FR4NKY", patch, 0xff1d2a1d, 0xff7cff4f }, { "4AM", desk, 0xff23262b, 0xff00d4ff }, { "EXTERNAL SYNTH", keys, 0xff10161b, 0xffff8a1f },
        { "T0X1C", patch, 0xff0b0c0d, 0xffc6f432 },
        { "NACHTEULE", keys, 0xff1a1714, 0xffffb454 }, { "HEULSUSE", keys, 0xff1b1e26, 0xff8fb7ff },
        { "GRAIN PIANO", keys, 0xff17191d, 0xffffe2a8 }, { "PUSTEKUCHEN", desk, 0xff1d2420, 0xff8ee6b0 },
        { "BLECHLE", desk, 0xff241e12, 0xffffc53d }, { "GELSCHLAG", keys, 0xff101012, 0xfff2ead8 },
        { "KLAPPERSCHLANGE", desk, 0xff231d14, 0xffd9e05a }, { "SAITENSPRUNG", desk, 0xff241712, 0xffe8894a },
        { "HEILANDZACK", keys, 0xff231a12, 0xffe3c27a }, { "HEISSE LUFT", desk, 0xff1b1c1e, 0xffd9a441 },
        { "PEQUOD", desk, 0xff0c0d10, 0xffff6a1f }, { "KAVIAR", desk, 0xff0c0d10, 0xffff6a1f },   /* (its name in 1.0) */
        { "STENWIND", desk, 0xff2a180c, 0xffffa632 },   /* WUESTENWIND, with UE or with the umlaut */
        { "SAMPLER", drums, 0xff23262b, 0xffff4d6d },
    };
    for (auto& e : table) if (n.contains (e.key)) return { e.k, e.body, e.accent };
    const auto h = (uint32) n.hashCode();
    return { isDrum ? drums : desk, 0xff1f2226, Colour::fromHSV ((float) (h % 360) / 360.0f, 0.65f, 0.95f, 1.0f).getARGB() };
}

inline Look lookOf (const String& name, bool isDrum)
{
    auto l = listLook (name, isDrum);
    if (auto* c = card::of (name))
    {
        if (c->body != 0) l.body = c->body;
        if (c->accent != 0) l.accent = c->accent;
        l.kind = c->kind == "drums" ? drums : c->kind == "keys" ? keys : c->kind == "modular" ? patch : desk;
    }
    return l;
}

/* the shelves on the right (and the sections of the instrument menu), by name: these four are always there, a plugin's card can bring more */
inline const char* const synthShelf = "SYNTH";
inline const char* const instrShelf = "INSTR";
inline const char* const drumShelf = "DRUM";
inline const char* const fxShelf = "FX";

/* INSTR: what plays like a real instrument - pianos, wind, brass, strings. Ours by name (their VST3 category only says
   "Synth"; HEULSUSE stays a synth), everybody else's by category */
inline String shelfOf (const PluginDescription& d)
{
    if (auto* c = Session::isSwtd (d) ? card::of (d.name) : nullptr)
    {
        const bool forPlaying = c->shelf == synthShelf || c->shelf == instrShelf || c->shelf == drumShelf;
        if (d.isInstrument ? c->shelf != fxShelf : ! forPlaying) return c->shelf;   /* (an instrument among the effects, or the other way round: a slip) */
    }
    if (! d.isInstrument) return fxShelf;
    const String n = d.name.toUpperCase();
    if (d.manufacturerName.containsIgnoreCase ("swtd"))
        for (auto* k : { "NACHTEULE", "GRAIN PIANO", "PUSTEKUCHEN", "BLECHLE", "GELSCHLAG", "KLAPPERSCHLANGE", "SAITENSPRUNG", "HEILANDZACK", "HEISSE LUFT", "PEQUOD", "KAVIAR", "STENWIND" })
            if (n.contains (k)) return instrShelf;
    if (d.manufacturerName.containsIgnoreCase ("swtd"))   /* an Audio Unit has no category "Drum": ours by name (#550) */
        for (auto* k : { "DICHT", "HEXER", "PILSNER", "DAMPF" }) if (n.contains (k)) return drumShelf;
    if (d.category.containsIgnoreCase ("drum") || lookOf (d.name, false).kind == drums) return drumShelf;
    if (d.category.containsIgnoreCase ("piano") || d.category.containsIgnoreCase ("sampler")) return instrShelf;
    return synthShelf;
}

/* all shelves for these plugins: SYNTH, INSTR, DRUM, the ones only a card knows, FX */
inline StringArray shelvesOf (const Array<PluginDescription>& all)
{
    StringArray more;
    for (auto& d : all) more.addIfNotAlreadyThere (shelfOf (d));
    for (auto* k : { synthShelf, instrShelf, drumShelf, fxShelf }) more.removeString (k);
    more.sort (false);
    StringArray out { synthShelf, instrShelf, drumShelf };
    out.addArray (more); out.add (fxShelf);
    return out;
}

/* the short name printed on the tile: the first word, up to 10 letters */
inline String shortName (const String& n)
{
    if (auto* c = card::of (n); c != nullptr && c->tile.isNotEmpty()) return c->tile;
    auto s = n.toUpperCase().upToFirstOccurrenceOf (" (", false, false);
    if (s.contains ("ENDEGEL")) return String::fromUTF8 ("ENDE GEL\xc3\x84NDE");   /* two words: ENDE on top, GELÄNDE under it */
    /* long names made of words: where they break onto two lines */
    if (s.contains ("GELENKBUSFAHRER")) return "GELENK BUSFAHRER";
    if (s.contains ("DRECKSCHLEUDER")) return "DRECK SCHLEUDER";
    if (s.contains ("OBERBUERGERMEISTER") || s.contains (String::fromUTF8 ("OBERB\xc3\x9cRGERMEISTER"))) return String::fromUTF8 ("OBERB\xc3\x9cRGER MEISTER");
    return s.length() > 22 ? s.substring (0, 22) : s;   /* two lines of eleven */
}

/* the code on the tile, Arturia style: 2-3 characters that stay in the head */
inline String code (const String& nameIn)
{
    if (auto* c = card::of (nameIn); c != nullptr && c->code.isNotEmpty()) return c->code;
    const String n = nameIn.toUpperCase();
    static const std::pair<const char*, const char*> table[] = {
        { "FR4NKY", "FR4" }, { "F1VE", "F1" }, { "DROHNE", "DRO" }, { "DOPPELKOPF", "DPK" }, { "BA-55", "55" },
        { "ENDEGEL", "END" }, { "HERZRASEN", "HZR" }, { "DRUMFRUIT", "DF" }, { "HEXENKESSEL", "HXK" }, { "T000R", "T0" }, { "FRANZ", "FB" },
        { "COLLAPSE", "CLP" }, { "PROBLEM 12", "P12" }, { "PROBLEM 6", "P6" }, { "TREEGONE", "TG" }, { "SUPERLOVA", "SL" },
        { "PIPAPO", "PIP" }, { "HERRIN", "HRN" }, { "SÜDPOL", "1A" }, { "SUEDPOL", "1A" }, { "HOLZWEG", "HW" },
        { "U-BOOT", "UB" }, { "SAUNA", "SAU" }, { "4AM", "4AM" }, { "EXTERNAL SYNTH", "EXT" }, { "JEIN", "JN" }, { "DR34MLESS", "DR3" },
        { "SCHULTZ", "SZ" }, { "KIRRE", "KIR" }, { "MATRATZE", "MAT" }, { "SUPER GEMEIN", "SG" }, { "YR-1998", "YR" },
        { "UNFASSBAR", "UM" }, { "OASE", "OA" }, { "OBERB", "OB" }, { "KONSEQUENT", "K73" }, { "DURST", "DU" },
        { "SCH1T", "SH1" }, { "HARTERMIST", "HMT" }, { "CRUISE", "CRU" }, { "HOLYMOLY", "HMY" }, { "DAMPF", "DMP" },
        { "PILSNER", "P23" }, { "HD-0815", "HD" }, { "SOLARIUM", "SOL" }, { "DAUERWELLE", "DW" }, { "REEVES", "RV" },
        { "FIKH", "FIK" }, { "SAMPLER", "SMP" }, { "TIMEZONE", "TZ" }, { "SCHALL", "S&R" }, { "STR34M1X", "STR" },
    };
    for (auto& [k, c] : table) if (n.contains (k)) return c;
    /* anything else: the first letters of the first two words, or the first two letters */
    auto words = StringArray::fromTokens (n.upToFirstOccurrenceOf (" (", false, false), " -_", {});
    words.removeEmptyStrings();
    if (words.size() >= 2) return words[0].substring (0, 1) + words[1].substring (0, 1);
    return n.removeCharacters (" -_").substring (0, 2);
}

/* a tile: black and square; the code in SWTD dot type in the instrument's colour, the name under it in small dots */
inline void draw (Graphics& g, Rectangle<float> r, const String& name, bool isDrum, bool hover)
{
    const auto lk = lookOf (name, isDrum);
    Colour acc (theme::lamp (Colour (lk.accent)));
    if ((acc.getPerceivedBrightness() > 0.85f || acc.getPerceivedBrightness() < 0.2f) && Colour (lk.body).getPerceivedBrightness() > 0.3f) acc = Colour (lk.body);
    /* a touch calmer than the panel colour, so a wall of tiles does not glare */
    acc = acc.withMultipliedSaturation (0.85f).withMultipliedBrightness (acc.getPerceivedBrightness() > 0.7f ? 0.9f : 1.0f);

    g.setColour (Colour (hover ? 0xff121417 : 0xff08090b));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (hover ? acc.withAlpha (0.75f) : acc.withAlpha (0.22f));
    g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, hover ? 1.4f : 1.0f);

    /* the code, as big as it fits */
    const auto c = code (name);
    auto top = r.reduced (8).withTrimmedBottom (r.getHeight() * 0.26f);
    /* the same size on every tile: sized for three characters, whether the code has two or three */
    const float pitch = jmin (top.getHeight() / 8.0f, top.getWidth() / ((float) jmax (3, c.length()) * 6.0f + 1.0f));
    dots::draw (g, c, top, pitch, acc, true, true);

    /* the sign, small top-left, in dots too */
    {
        const float p2 = jmax (1.6f, r.getWidth() / 70.0f), x = r.getX() + 9, y = r.getY() + 9;
        g.setColour (acc.withAlpha (0.55f));
        auto dot = [&] (int cx, int cy) { g.fillEllipse (x + (float) cx * p2, y + (float) cy * p2, p2 * 0.75f, p2 * 0.75f); };
        if (lk.kind == drums)      { for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) dot (i * 2, j * 2); }
        else if (lk.kind == keys)  { for (int i = 0; i < 7; ++i) { dot (i, 3); dot (i, 4); } dot (1, 1); dot (2, 1); dot (4, 1); dot (5, 1); }
        else if (lk.kind == patch) { const int pts[][2] = { {0,4},{1,2},{2,1},{3,1},{4,2},{5,4},{6,5} }; for (auto& q : pts) dot (q[0], q[1]); }
        else                       { const int pts[][2] = { {2,0},{3,0},{1,1},{4,1},{1,2},{4,2},{2,3},{3,3},{2,1},{2,2} }; for (auto& q : pts) dot (q[0], q[1]); }
    }

    /* the name: small dots, the same size on every tile (eleven letters fit a line); a longer name goes on two */
    const String n = shortName (name).toUpperCase();
    auto bottom = r.withTop (r.getBottom() - r.getHeight() * 0.24f).reduced (6, 2);
    const float np = jmin (1.9f, bottom.getHeight() / 9.0f, bottom.getWidth() / dots::width ("WWWWWWWWWWW", 1.0f));
    auto fits = [&] (const String& t) { return dots::width (t, np) <= bottom.getWidth(); };
    auto cut = [&] (String t) { while (t.length() > 1 && ! fits (t)) t = t.dropLastCharacters (1); return t; };
    StringArray lines;
    if (fits (n)) lines.add (n);
    else
    {
        int sp = -1;   /* the space or hyphen nearest the middle whose two parts fit (the hyphen goes at the break) */
        auto score = [&] (int i) { return (fits (n.substring (0, i)) ? 0 : 1000) + (fits (n.substring (i + 1).trim()) ? 0 : 500) + std::abs (i - n.length() / 2); };
        for (int i = 1; i < n.length() - 1; ++i)
            if ((n[i] == ' ' || n[i] == '-') && (sp < 0 || score (i) < score (sp))) sp = i;
        String a = sp > 0 ? n.substring (0, sp) : cut (n);
        lines.add (cut (a));
        lines.add (cut (n.substring (sp > 0 ? sp + 1 : a.length()).trim()));
    }
    const float lh = np * 9.0f;
    auto area = r.withTop (r.getBottom() - 4.0f - lh * (float) lines.size()).withHeight (lh * (float) lines.size()).reduced (6, 0);
    for (int i = 0; i < lines.size(); ++i)
        dots::draw (g, lines[i], area.withTop (area.getY() + lh * (float) i).withHeight (lh), np, hover ? theme::TEXT : theme::TEXT.withAlpha (0.62f), false);
}
}
