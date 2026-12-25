/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* THE PLUGIN'S CARD: a plugin says itself what it is - its shelf, its colours, the code on its tile, what kind of instrument, what it does
 * with pitch bend, what Dawn says about it. A small file inside the plugin, Contents/Resources/swtd-card.json (the format and its check:
 * swtd-common, card/README.md). So a new plugin needs no new D4WN. A plugin without a card: the lists in InstrumentIcons.h, MicroTune.h,
 * SynthTips.h, TrigStrip.h, MasterPage.cpp and Session.cpp know it, as before. New plugins go into no list any more: they bring a card. */
#pragma once
#include "Common.h"
#include "MicroTune.h"
#include <map>
#include <optional>

namespace card
{
struct Card
{
    String shelf;                    /* SYNTH, INSTR, DRUM, FX - or a new one: it gets a tab of its own */
    String code, tile;               /* the big letters on the tile; the name under them (a space: where it may break) */
    uint32 body = 0, accent = 0, steps = 0;   /* ARGB; 0: not said. steps: a drum machine's light in BEAT */
    String kind;                     /* keys wind brass strings guitar bass voice drums pad synth modular effect - an unknown one counts as synth */
    std::optional<microtune::Fits> pitch;
    bool beat = false;               /* a drum machine that speaks SWTD Link: it becomes the BEAT machine */
    String roles, genres, tip;       /* what Dawn says about it, and when */
    bool operator== (const Card& o) const { return shelf == o.shelf && code == o.code && tile == o.tile && body == o.body && accent == o.accent && steps == o.steps && kind == o.kind && pitch == o.pitch && beat == o.beat && roles == o.roles && genres == o.genres && tip == o.tip; }
};

/* the card of the plugin at this path (the bundle, or the file inside it); not there: a file that doesn't exist */
File fileOf (const String& plugin);

/* a card that cannot be read is no card (why: in words). What a newer card says beyond this is left alone */
std::optional<Card> parse (const String& json, String& why);

/* every card D4WN knows, by the plugin's name. Message thread */
class Deck
{
public:
    static Deck& get();
    const Card* of (const String& pluginName) const;                         /* nullptr: it has none */
    bool refresh (const Array<PluginDescription>&);                           /* reads what is new or changed since the last time; true: something is different now */
private:
    struct Read { int64 stamp = 0; std::optional<Card> card; };
    std::map<String, Read> files;      /* by the card's path */
    std::map<String, Card> cards;      /* by the plugin's name, upper case */
};

inline const Card* of (const String& pluginName) { return Deck::get().of (pluginName); }
inline bool isKind (const String& pluginName, const char* kind) { auto* c = of (pluginName); return c != nullptr && c->kind == kind; }

/* what it does with bent notes: its card, else the list */
inline microtune::Fits fits (const String& pluginName)
{
    if (auto* c = of (pluginName); c != nullptr && c->pitch) return *c->pitch;
    return microtune::fits (pluginName.toStdString());
}
}
