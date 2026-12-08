#include "MusicXml.h"
#include <algorithm>
#include <cmath>

namespace v2l
{
namespace
{
struct Value { int len; const char* type; bool dot; };
const Value values[] = { { 16, "whole", false }, { 12, "half", true }, { 8, "half", false }, { 6, "quarter", true },
                         { 4, "quarter", false }, { 3, "eighth", true }, { 2, "eighth", false }, { 1, "16th", false } };

/** Splits a length in 16ths into notatable values, longest first. */
std::vector<const Value*> split (int len)
{
    std::vector<const Value*> out;
    for (const auto& v : values)
        while (len >= v.len) { out.push_back (&v); len -= v.len; }
    return out;
}

int majorFifths (int root) // key signature of a major key, root 0 = C
{
    static const int f[] = { 0, -5, 2, -3, 4, -1, 6, 1, -4, 3, -2, 5 };
    return f[((root % 12) + 12) % 12];
}

struct Slot { int on, off, pitch; Articulation art; }; // in 16ths

juce::XmlElement* add (juce::XmlElement& parent, const char* tag, const juce::String& text = {})
{
    auto* e = parent.createNewChildElement (tag);
    if (text.isNotEmpty()) e->addTextElement (text);
    return e;
}
} // namespace

juce::String toMusicXml (const std::vector<TickNote>& notes, const Take& take, const LeadSheetOptions& o)
{
    // 1. Notes on a 16th grid, one at a time (a lead sheet is a single line).
    const double sixteenth = o.ppq / 4.0;
    std::vector<Slot> slots;
    for (auto& n : notes)
    {
        const int on = (int) std::lround (n.on / sixteenth);
        slots.push_back ({ on, std::max (on + 1, (int) std::lround (n.off / sixteenth)), n.pitch, n.articulation });
    }
    std::stable_sort (slots.begin(), slots.end(), [] (const Slot& a, const Slot& b) { return a.on < b.on; });
    for (size_t i = 0; i + 1 < slots.size(); ++i)
        slots[i].off = std::min (slots[i].off, slots[i + 1].on);
    slots.erase (std::remove_if (slots.begin(), slots.end(), [] (const Slot& s) { return s.off <= s.on; }), slots.end());

    // 2. Key, transposition and spelling.
    const int transpose = o.tenorBb ? 14 : 0; // B-flat tenor sax is written a major 9th above concert pitch
    const int writtenRoot = o.keyRoot + (o.tenorBb ? 2 : 0);
    const int fifths = majorFifths (o.minorKey ? writtenRoot + 3 : writtenRoot);
    static const char* sharpSteps[] = { "C", "C", "D", "D", "E", "F", "F", "G", "G", "A", "A", "B" };
    static const int sharpAlter[] = { 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0 };
    static const char* flatSteps[] = { "C", "D", "D", "E", "E", "F", "G", "G", "A", "A", "B", "B" };
    static const int flatAlter[] = { 0, -1, 0, -1, 0, 0, -1, 0, -1, 0, -1, 0 };

    const bool tsValid = take.pos.valid && take.pos.tsNum > 0 && take.pos.tsDen > 0;
    const int beats = tsValid ? take.pos.tsNum : 4, beatType = tsValid ? take.pos.tsDen : 4;
    const int measureLen = std::max (1, beats * 16 / beatType);
    const int end = slots.empty() ? measureLen : slots.back().off;
    const int measures = std::max (1, (end + measureLen - 1) / measureLen);
    const double bpm = take.pos.valid && take.pos.bpm > 0 ? take.pos.bpm : 120.0;

    // 3. Document.
    juce::XmlElement score ("score-partwise");
    score.setAttribute ("version", "4.0");
    add (*add (score, "work"), "work-title", o.title);
    auto* scorePart = add (*add (score, "part-list"), "score-part");
    scorePart->setAttribute ("id", "P1");
    add (*scorePart, "part-name", o.tenorBb ? "Tenor Sax" : "Lead");
    auto* part = add (score, "part");
    part->setAttribute ("id", "P1");

    auto addNote = [] (juce::XmlElement& measure, int len16, const Value& v, const Slot* s, int written, bool tieStop, bool tieStart,
                       bool first, bool last, bool flats)
    {
        auto* n = add (measure, "note");
        if (s == nullptr) add (*n, "rest");
        else
        {
            auto* p = add (*n, "pitch");
            const int pc = written % 12;
            add (*p, "step", flats ? flatSteps[pc] : sharpSteps[pc]);
            if (const int alter = flats ? flatAlter[pc] : sharpAlter[pc]; alter != 0) add (*p, "alter", juce::String (alter));
            add (*p, "octave", juce::String (written / 12 - 1));
        }
        add (*n, "duration", juce::String (len16));
        if (tieStop) add (*n, "tie")->setAttribute ("type", "stop");
        if (tieStart) add (*n, "tie")->setAttribute ("type", "start");
        add (*n, "voice", "1");
        add (*n, "type", v.type);
        if (v.dot) add (*n, "dot");
        if (s == nullptr) return;

        juce::StringArray marks;
        if (first && s->art == Articulation::Staccato) marks.add ("staccato");
        if (first && s->art == Articulation::Staccatissimo) marks.add ("staccatissimo");
        if (first && (s->art == Articulation::MarcatoLong || s->art == Articulation::MarcatoMedium)) marks.add ("accent");
        if (first && (s->art == Articulation::Rip || s->art == Articulation::Grace || s->art == Articulation::GraceVibrato)) marks.add ("scoop");
        if (last && s->art == Articulation::Fall) marks.add ("falloff");
        if (! tieStop && ! tieStart && marks.isEmpty()) return;
        auto* notations = add (*n, "notations");
        if (tieStop) add (*notations, "tied")->setAttribute ("type", "stop");
        if (tieStart) add (*notations, "tied")->setAttribute ("type", "start");
        if (! marks.isEmpty())
        {
            auto* arts = add (*notations, "articulations");
            for (auto& m : marks) add (*arts, m.toRawUTF8());
        }
    };

    size_t next = 0;
    for (int m = 0; m < measures; ++m)
    {
        auto* measure = add (*part, "measure");
        measure->setAttribute ("number", m + 1);
        if (m == 0)
        {
            auto* attr = add (*measure, "attributes");
            add (*attr, "divisions", "4");
            auto* key = add (*attr, "key");
            add (*key, "fifths", juce::String (fifths));
            add (*key, "mode", o.minorKey ? "minor" : "major");
            auto* time = add (*attr, "time");
            add (*time, "beats", juce::String (beats));
            add (*time, "beat-type", juce::String (beatType));
            auto* clef = add (*attr, "clef");
            add (*clef, "sign", "G");
            add (*clef, "line", "2");
            if (o.tenorBb)
            {
                auto* tr = add (*attr, "transpose"); // written -> sounding: down a major 9th
                add (*tr, "diatonic", "-1");
                add (*tr, "chromatic", "-2");
                add (*tr, "octave-change", "-1");
            }
            auto* dir = add (*measure, "direction");
            dir->setAttribute ("placement", "above");
            auto* met = add (*add (*dir, "direction-type"), "metronome");
            add (*met, "beat-unit", "quarter");
            add (*met, "per-minute", juce::String (juce::roundToInt (bpm)));
            add (*dir, "sound")->setAttribute ("tempo", bpm);
        }

        const int start = m * measureLen, stop = start + measureLen;
        int cursor = start;
        auto rest = [&] (int upTo)
        {
            for (auto* v : split (upTo - cursor)) addNote (*measure, v->len, *v, nullptr, 0, false, false, false, false, false);
            cursor = upTo;
        };
        while (next < slots.size() && slots[next].on < stop)
        {
            const auto& s = slots[next];
            if (s.on > cursor) rest (s.on);
            const int from = std::max (s.on, start), to = std::min (s.off, stop);
            const auto pieces = split (to - from);
            for (size_t k = 0; k < pieces.size(); ++k)
            {
                const bool firstPiece = from == s.on && k == 0, lastPiece = to == s.off && k + 1 == pieces.size();
                addNote (*measure, pieces[k]->len, *pieces[k], &s, s.pitch + transpose,
                         ! firstPiece, ! lastPiece, firstPiece, lastPiece, fifths < 0);
            }
            cursor = to;
            if (s.off > stop) break; // continues (tied) into the next measure
            ++next;
        }
        if (cursor < stop) rest (stop);
    }

    juce::XmlElement::TextFormat fmt;
    fmt.dtd = "<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 4.0 Partwise//EN\" \"http://www.musicxml.org/dtds/partwise.dtd\">";
    return score.toString (fmt);
}
} // namespace v2l
