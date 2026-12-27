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
    auto tree = edit->state.createCopy();
    ZipFile::Builder zip;
    std::map<String, String> packed;          /* the file here -> its name in the pack */
    StringArray names;
    const File home = file.getParentDirectory();
    int64 bytes = 0; int gone = 0;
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
            bytes += f.getSize();
        }
        t = packTag + ("audio/" + name);
        return true; });
    const String song = isUntitled() ? String ("My song") : file.getFileNameWithoutExtension();
    auto xml = tree.createXml();
    if (xml == nullptr) { say ("PACK SONG failed: the song could not be written"); return false; }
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
    if (! ok) { tmp.deleteFile(); say ("PACK SONG failed - the file was not written (disk full or no rights?)"); return false; }
    say ("Packed: " + song + " with " + String (names.size()) + (names.size() == 1 ? " audio file" : " audio files") + (presets ? ", " + String (kept) + (kept == 1 ? " preset" : " presets") : String()) + ", "
         + File::descriptionOfSizeInBytes (to.getSize()) + (gone > 0 ? ". " + String (gone) + " file(s) were missing already" : String()) + ". On the other computer: FILE > Open");
    return true;
}

/* a pack becomes a song in a folder of its own; returns the song */
File Session::unpackSong (const File& pack)
{
    ZipFile zip (pack);
    if (zip.getNumEntries() == 0 || zip.getIndexOfFileName ("song.d4wn") < 0) return {};
    const String name = pack.getFileNameWithoutExtension();
    File dir = songsFolder().getChildFile (name);
    if (dir.exists()) dir = songsFolder().getNonexistentChildFile (name, {}, true);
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
