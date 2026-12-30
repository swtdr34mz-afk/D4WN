/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 swtdr34mz - D4WN */
/* PACK SONG: one file (.d4wnpack, a zip) with everything a song needs on another computer - the song, its recordings and
 * samples (also the ones a drum machine keeps in its own state), and the presets you saved in its SWTD plugins. Opening it
 * unpacks it into a folder of its own in the songs folder. Existing presets are never touched. */
#include "Session.h"
#include "StateBridge.h"
#include "KitPlugin.h"

namespace
{
const char* const packTag = "d4wnpack:/";

bool isAudioName (const String& p)
{
    static const StringArray ext { "wav", "aif", "aiff", "flac", "ogg", "mp3", "m4a", "caf", "w64" };
    return p.length() > 4 && p.length() < 2000 && ext.contains (p.fromLastOccurrenceOf (".", false, false).toLowerCase());
}

/* every text of a song: its own settings and, inside the plugins' sounds, theirs */
void eachSongText (ValueTree v, const std::function<bool (String&)>& f)
{
    for (int i = 0; i < v.getNumProperties(); ++i)
    {
        const auto id = v.getPropertyName (i);
        if (! v[id].isString()) continue;
        String t = v[id].toString();
        if (id == te::IDs::state && v.hasType (te::IDs::PLUGIN))
        {
            MemoryBlock chunk;
            if (chunk.fromBase64Encoding (t) && statebridge::eachText (chunk, f, v[te::IDs::filename].toString())) v.setProperty (id, chunk.toBase64Encoding(), nullptr);
        }
        else if (t.length() < 4000 && f (t)) v.setProperty (id, t, nullptr);
    }
    for (auto c : v) eachSongText (c, f);
}

String plain (const String& s) { return s.toLowerCase().retainCharacters ("abcdefghijklmnopqrstuvwxyz0123456789"); }

/* Documents/swtdr34mz/<plugin>: where the SWTD plugins keep what the player saves (swtd-common, SwtdFolder.h) */
File swtdRoot()
{
    const auto docs = File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("swtdr34mz"), app = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("swtdr34mz");
    return ! docs.isDirectory() && app.isDirectory() ? app : docs;
}
File swtdFolder (const String& plugin)
{
    for (auto& d : swtdRoot().findChildFiles (File::findDirectories, false)) if (plain (d.getFileName()) == plain (plugin)) return d;
    return {};
}
bool isPresetFolder (const String& n) { static const StringArray f { "Programs", "Presets", "Patches", "Kits", "Sounds", "Samples", "Chains", "Patterns", "Imported", "Resampled" }; return f.contains (n, true); }
}

bool Session::packSong (const File& to, bool presets)
{
    edit->flushState();
    const auto p = writePack (edit->state.createCopy(), to, presets, {});
    if (! p.ok) { say ("PACK SONG failed - the file was not written (disk full or no rights?)"); return false; }
    say ("Packed: " + (isUntitled() ? String ("My song") : file.getFileNameWithoutExtension()) + " with " + String (p.audio) + (p.audio == 1 ? " audio file" : " audio files") + (presets ? ", " + String (p.presets) + (p.presets == 1 ? " preset" : " presets") : String()) + ", "
         + File::descriptionOfSizeInBytes (to.getSize()) + (p.gone > 0 ? ". " + String (p.gone) + " file(s) were missing already" : String()) + ". On the other computer: FILE > Open");
    return true;
}

/* about: a few lines that can be read without unpacking (templates) */
Session::Packed Session::writePack (ValueTree tree, const File& to, bool presets, const String& about)
{
    ZipFile::Builder zip;
    if (about.isNotEmpty()) zip.addEntry (new MemoryInputStream (about.toRawUTF8(), about.getNumBytesAsUTF8(), true), 0, "about.txt", Time::getCurrentTime());
    std::map<String, String> packed;          /* the file here -> its name in the pack */
    StringArray names;
    const File home = file.getParentDirectory();
    int gone = 0;
    eachSongText (tree, [&] (String& t) {
        if (! isAudioName (t)) return false;
        const File f = File::isAbsolutePath (t) ? File (t) : home.getChildFile (t);
        if (! f.existsAsFile()) { gone += File::isAbsolutePath (t) ? 1 : 0; return false; }
        auto& name = packed[f.getFullPathName()];
        if (name.isEmpty())
        {
            name = f.getFileName();
            for (int i = 2; names.contains (name, true); ++i) name = f.getFileNameWithoutExtension() + " " + String (i) + f.getFileExtension();
            names.add (name);
            zip.addFile (f, 3, "audio/" + name);
        }
        t = packTag + ("audio/" + name);
        return true; });
    auto xml = tree.createXml();
    if (xml == nullptr) return {};
    const auto text = xml->toString();
    zip.addEntry (new MemoryInputStream (text.toRawUTF8(), text.getNumBytesAsUTF8(), true), 6, "song.d4wn", Time::getCurrentTime());
    int kept = 0;
    if (presets)
    {
        StringArray done;
        for (auto* t : te::getAllTracks (*edit))
            for (auto* p : t->pluginList.getPlugins())
            {
                if (! isSwtdPlugin (*p)) continue;
                const File dir = swtdFolder (p->getName());
                if (dir == File() || done.contains (dir.getFileName())) continue;
                done.add (dir.getFileName());
                int64 size = 0;
                for (auto& sub : dir.findChildFiles (File::findDirectories, false))
                    if (isPresetFolder (sub.getFileName()))
                        for (auto& f : sub.findChildFiles (File::findFiles, true))
                        {
                            size += f.getSize();
                            if (size > 60 * 1024 * 1024 || f.getFileName().startsWithChar ('.')) continue;
                            zip.addFile (f, 6, "presets/" + dir.getFileName() + "/" + f.getRelativePathFrom (dir).replaceCharacter ('\\', '/'));
                            ++kept;
                        }
            }
    }
    const File tmp = to.getSiblingFile (to.getFileName() + ".packing");
    tmp.deleteFile();
    bool ok = false;
    {
        FileOutputStream o (tmp);
        ok = o.openedOk() && zip.writeToStream (o, nullptr);
        o.flush();
        ok = ok && o.getStatus().wasOk();
    }
    ok = ok && (! to.existsAsFile() || to.deleteFile()) && tmp.moveFileTo (to);
    if (! ok) { tmp.deleteFile(); return {}; }
    return { true, names.size(), kept, gone };
}

/* a pack becomes a song in a folder of its own; returns the song */
File Session::unpackSong (const File& pack) { return unpackSong (pack, songsFolder(), pack.getFileNameWithoutExtension()); }
File Session::unpackSong (const File& pack, const File& parent, const String& name)
{
    ZipFile zip (pack);
    if (zip.getNumEntries() == 0 || zip.getIndexOfFileName ("song.d4wn") < 0) return {};
    File dir = parent.getChildFile (name);
    if (dir.exists()) dir = parent.getNonexistentChildFile (name, {}, true);
    if (! dir.createDirectory()) return {};
    const File root = swtdRoot();
    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        const auto n = zip.getEntry (i)->filename.replaceCharacter ('\\', '/');
        if (n.contains ("..") || n.startsWithChar ('/') || n.containsChar (':')) continue;   /* never outside its folder */
        File to;
        if (n.startsWith ("audio/") || n == "song.d4wn") to = dir.getChildFile (n);
        else if (n.startsWith ("presets/"))
        {
            const auto rest = n.fromFirstOccurrenceOf ("/", false, false), plug = rest.upToFirstOccurrenceOf ("/", false, false);
            const File have = swtdFolder (plug);
            to = (have != File() ? have : root.getChildFile (plug)).getChildFile (rest.fromFirstOccurrenceOf ("/", false, false));
            if (to.exists()) continue;                                                       /* yours stay as they are */
        }
        else continue;
        to.getParentDirectory().createDirectory();
        std::unique_ptr<InputStream> in (zip.createStreamForEntry (i));
        FileOutputStream o (to);
        if (in == nullptr || ! o.openedOk() || o.writeFromInputStream (*in, -1) < 0) { say ("Could not unpack " + n); return {}; }
    }
    const File raw = dir.getChildFile ("song.d4wn"), song = dir.getChildFile (name + ".d4wn");
    auto xml = XmlDocument::parse (raw);
    auto tree = xml != nullptr ? ValueTree::fromXml (*xml) : ValueTree();
    if (! tree.isValid()) return {};
    eachSongText (tree, [&] (String& t) { if (! t.startsWith (packTag)) return false; t = dir.getChildFile (t.fromFirstOccurrenceOf (packTag, false, false)).getFullPathName(); return true; });
    if (auto out = tree.createXml(); out == nullptr || ! out->writeTo (song)) return {};
    if (raw != song) raw.deleteFile();
    return song;
}

/* ---------------------------------------------------------------------------------------------- MY TEMPLATES ---
   A template is a pack with another ending, in Documents/D4WN/Templates: its samples are in it, so it still works when the
   song it came from is gone. A new song from it gets copies of its own, the template itself is never opened. */
static const Identifier templateID ("d4wnTemplate");      /* the template a song was started from */
static const char* const templateEnd = ".d4wntemplate";

File Session::templatesFolder() { return d4wnHome().getChildFile ("Templates"); }

/* the tracks with all that is on them, without what was played: no clips, no automation, no sections, one tempo. A drum
   track keeps one empty pattern with its lanes, as a new song has it */
static void emptyTheTracks (ValueTree v)
{
    for (int i = v.getNumChildren(); --i >= 0;)
    {
        auto c = v.getChild (i);
        const auto type = c.getType().toString();
        if (c.hasType (te::IDs::AUTOMATIONCURVE)) { v.removeChild (i, nullptr); continue; }
        if (! v.hasType (te::IDs::PLUGIN) && type.endsWith ("CLIP")) { v.removeChild (i, nullptr); continue; }
        if (! v.hasType (te::IDs::PLUGIN)) emptyTheTracks (c);        /* (what a plugin calls a CLIP is its own) */
    }
    if (v.hasType (te::IDs::TEMPOSEQUENCE))
        for (auto id : { te::IDs::TEMPO, te::IDs::TIMESIG })
            for (int i = v.getNumChildren(), first = v.indexOf (v.getChildWithName (id)); --i > first;) if (v.getChild (i).hasType (id)) v.removeChild (i, nullptr);
}

static ValueTree firstOf (const ValueTree& v, const Identifier& type)
{
    for (auto c : v) { if (c.hasType (type)) return c; if (! c.hasType (te::IDs::TRACK)) if (auto f = firstOf (c, type); f.isValid()) return f; }
    return {};
}

static void eachTrack (ValueTree v, const std::function<void (ValueTree)>& f)
{
    for (int i = 0; i < v.getNumChildren(); ++i) { auto c = v.getChild (i); if (c.hasType (te::IDs::TRACK) || c.hasType (te::IDs::FOLDERTRACK)) f (c); eachTrack (c, f); }
}

/* every setting of a step clip that belongs to the beat, not to the drums */
static ValueTree emptyPattern (const ValueTree& from, int steps, double seconds)
{
    ValueTree clip (te::IDs::STEPCLIP);
    for (auto id : { te::IDs::id, te::IDs::name, te::IDs::colour, te::IDs::type }) if (from.hasProperty (id)) clip.setProperty (id, from[id], nullptr);
    clip.setProperty (te::IDs::start, 0.0, nullptr); clip.setProperty (te::IDs::length, seconds, nullptr); clip.setProperty (te::IDs::offset, 0.0, nullptr);
    clip.setProperty (te::IDs::repeatSequence, true, nullptr); clip.setProperty (te::IDs::sequence, "0", nullptr); clip.setProperty ("d4wnOnce", true, nullptr);
    clip.addChild (from.getChildWithName (te::IDs::CHANNELS).createCopy(), -1, nullptr);
    ValueTree pattern (te::IDs::PATTERN), patterns (te::IDs::PATTERNS);
    pattern.setProperty (te::IDs::numNotes, steps, nullptr); pattern.setProperty (te::IDs::noteLength, 0.25, nullptr);
    for (int i = 0; i < from.getChildWithName (te::IDs::CHANNELS).getNumChildren(); ++i) pattern.addChild (ValueTree (te::IDs::CHANNEL), -1, nullptr);
    patterns.addChild (pattern, -1, nullptr); clip.addChild (patterns, -1, nullptr);
    return clip;
}

bool Session::saveTemplate (const String& name, bool withClips)
{
    const auto legal = File::createLegalFileName (name.trim());
    if (legal.isEmpty()) { say ("The template needs a name"); return false; }
    edit->flushState();
    auto tree = edit->state.createCopy();
    tree.removeProperty (templateID, nullptr);
    eachTrack (tree, [] (ValueTree t) { t.removeProperty (te::IDs::solo, nullptr); });          /* a new song that opens on SOLO sounds broken */
    if (auto tr = tree.getChildWithName (te::IDs::TRANSPORT); tr.isValid()) tr.setProperty (te::IDs::position, 0.0, nullptr);
    if (! withClips)
    {
        const auto sig = bars::at (*edit, 0).sig;
        const auto secs = [this] (double beat) { return edit->tempoSequence.toTime (te::BeatPosition::fromBeats (beat)).inSeconds(); };
        const double four = secs (bars::span (*edit, 0, 4));          /* four bars, as in a new song */
        std::vector<std::pair<ValueTree, ValueTree>> beats;
        eachTrack (tree, [&] (ValueTree t) { if (auto c = firstOf (t, te::IDs::STEPCLIP); c.isValid()) beats.push_back ({ t, emptyPattern (c, sig.steps(), four) }); });
        emptyTheTracks (tree);
        for (auto& [t, c] : beats) t.addChild (c, -1, nullptr);
        if (auto tr = tree.getChildWithName (te::IDs::TRANSPORT); tr.isValid()) { tr.setProperty (te::IDs::loopPoint1, 0.0, nullptr); tr.setProperty (te::IDs::loopPoint2, four, nullptr); }
    }
    /* what its tile shows */
    StringArray colours;
    for (auto* t : tracks()) colours.add (t->getColour().toString());
    String about;
    about << "tracks=" << tracks().size() << "\nbpm=" << String (bpm(), 2) << "\nsig=" << bars::at (*edit, 0).sig.text() << "\nclips=" << (int) withClips << "\ncolours=" << colours.joinIntoString (",") << "\n";
    templatesFolder().createDirectory();
    const auto to = templatesFolder().getChildFile (legal + templateEnd);
    const auto p = writePack (tree, to, false, about);
    if (! p.ok) { say ("The template was not written (disk full or no rights?)"); return false; }
    say ("Template saved: " + legal + ". You find it on the start screen, under MINE");
    return true;
}

std::vector<Session::Template> Session::templates()
{
    std::vector<Template> out;
    auto files = templatesFolder().findChildFiles (File::findFiles, false, String ("*") + templateEnd);
    std::sort (files.begin(), files.end(), [] (const File& a, const File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });
    for (auto& f : files)
    {
        ZipFile zip (f);
        if (zip.getIndexOfFileName ("song.d4wn") < 0) continue;       /* (not one of ours, or half a file) */
        Template t; t.file = f; t.name = f.getFileNameWithoutExtension();
        if (const int i = zip.getIndexOfFileName ("about.txt"); i >= 0)
            if (std::unique_ptr<InputStream> in { zip.createStreamForEntry (i) })
                for (auto& line : StringArray::fromLines (in->readEntireStreamAsString()))
                {
                    const auto key = line.upToFirstOccurrenceOf ("=", false, false), val = line.fromFirstOccurrenceOf ("=", false, false);
                    if (key == "tracks") t.tracks = val.getIntValue(); else if (key == "bpm") t.bpm = val.getDoubleValue(); else if (key == "sig") t.sig = val;
                    else if (key == "clips") t.clips = val.getIntValue() != 0;
                    else if (key == "colours") for (auto& c : StringArray::fromTokens (val, ",", {})) t.colours.add (Colour::fromString (c));
                }
        out.push_back (std::move (t));
    }
    return out;
}

bool Session::songFromTemplate (const File& tpl, const File& parent, const String& name)
{
    const auto song = unpackSong (tpl, parent, name);
    if (song == File() || ! load (song)) { say ("Could not open the template " + tpl.getFileNameWithoutExtension()); return false; }
    edit->state.setProperty (templateID, tpl.getFileNameWithoutExtension(), nullptr);
    edit->getUndoManager().clearUndoHistory();
    edit->resetChangedStatus();
    markFresh();                                                 /* gone again if you never save it ... */
    freshAudio = song.getSiblingFile ("audio");                  /* ... with the samples it got */
    return true;
}
String Session::templateOfSong() const { return edit->state[templateID].toString(); }

StringArray Session::soloed() const
{
    StringArray names;
    if (edit != nullptr) for (auto* t : te::getAllTracks (*edit)) if (t->isSolo (false)) names.add (t->getName());
    return names;
}

void Session::soloOff()
{
    for (auto* t : te::getAllTracks (*edit)) if (t->isSolo (false)) t->setSolo (false);
    say ("SOLO is off: every track plays");
}

/* after a song opened: what it needs and this computer does not have, in one sentence */
String Session::whatIsMissing()
{
    StringArray plugins;
    for (auto* t : te::getAllTracks (*edit))
        for (auto* p : t->pluginList.getPlugins())
            if (auto* e = dynamic_cast<te::ExternalPlugin*> (p); e != nullptr && e->isMissing()) plugins.addIfNotAlreadyThere (e->getName());
    int audio = 0;
    for (auto* a : audioClips()) if (! a->getSourceFileReference().getFile().existsAsFile()) ++audio;
    for (auto* t : tracks()) for (auto* p : t->pluginList.getPlugins()) if (auto* k = dynamic_cast<KitPlugin*> (p)) audio += k->missing;
    StringArray synths;
    for (auto* t : hardwareTracks()) if (auto* i = hardwareOf (*t); i != nullptr && i->outputDevice.get().isNotEmpty() && ! externalIsThere (*t)) synths.addIfNotAlreadyThere (shortPort (i->outputDevice.get()));
    String s;
    if (synths.size() > 0) s << "Not plugged in: " << synths.joinIntoString (", ") << ". ";
    if (plugins.size() > 0) s << "Not installed here: " << plugins.joinIntoString (", ") << " (its sound stays in the song). ";
    if (audio > 0) s << audio << (audio == 1 ? " recording or sample is" : " recordings or samples are") << " not on this computer - on the other one use FILE > Pack song, it takes everything along";
    return s;
}
