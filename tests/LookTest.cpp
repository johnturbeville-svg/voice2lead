#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"
#include "VrfxLook.h"

namespace
{
float brightnessAt (const juce::Image& img, int x, int y) { return img.getPixelAt (x, y).getPerceivedBrightness(); }

/** V2L_SNAPSHOT=dir writes the image there, for a person to look at. */
void keep (const juce::Image& img, const juce::String& name)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("V2L_SNAPSHOT", {});
    if (dir.isEmpty()) return;
    juce::File file (dir + "/" + name + ".png");
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat().writeImageToStream (img, out);
}
} // namespace

struct LookTest : juce::UnitTest
{
    LookTest() : juce::UnitTest ("Look", "v2l-plugin") {}

    void runTest() override
    {
        beginTest ("portraitLoads");
        {
            const auto img = vrfxPortrait();
            expect (img.isValid() && img.getWidth() == 512 && img.getHeight() == 512, "sharp at 200% scaling");
        }

        beginTest ("logoBarDrawsChromeAndGlass");
        {
            LogoBar bar;
            bar.setSize (1100, 64);
            const auto img = bar.createComponentSnapshot (bar.getLocalBounds());
            keep (img, "logo-bar");
            expect (brightnessAt (img, 330, 8) > 0.5f, "chrome bar");
            const int glassX = (int) (1100 * 0.66f) + 16;
            expect (brightnessAt (img, glassX, 44) < 0.25f, "black glass behind VR.FX");
        }

        beginTest ("logoBarWithoutPortrait");
        {
            LogoBar bar;
            bar.setPortrait ({});
            bar.setSize (1100, 64);
            const auto img = bar.createComponentSnapshot (bar.getLocalBounds());
            expect (brightnessAt (img, 330, 8) > 0.5f, "still a chrome bar");
        }

        beginTest ("editorPaintsAtMinAndMaxSize");
        {
            Voice2LeadProcessor proc;
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
            expect (ed->findChildWithID ("logoBar") != nullptr, "the logo bar is in the editor");
            for (auto [w, h] : { std::pair { 1190, 380 }, std::pair { 1210, 440 }, std::pair { 2000, 1000 } })
            {
                ed->setSize (w, h);
                keep (ed->createComponentSnapshot (ed->getLocalBounds()), "editor-" + juce::String (w) + "x" + juce::String (h));
                for (auto* c : ed->getChildren())
                    if (c->isVisible())
                        expect (ed->getLocalBounds().contains (c->getBounds()), c->getName() + " fits at " + juce::String (w));
            }
        }

        beginTest ("editorWithNotesPaints");
        {
            // A short sung-like line (5 notes, gaps between phrases) through the real import path.
            juce::AudioBuffer<float> buf (1, 44100 * 4);
            const double hz[] = { 220.0, 246.9, 277.2, 329.6, 293.7 };
            double phase = 0;
            for (int i = 0; i < buf.getNumSamples(); ++i)
            {
                const double t = i / 44100.0;
                const int k = juce::jmin (4, (int) (t / 0.8));
                const double local = t - k * 0.8;
                const float env = local < 0.65 ? (float) juce::jmin (1.0, local / 0.03) : 0.0f;
                phase += juce::MathConstants<double>::twoPi * hz[k] * (1.0 + 0.004 * std::sin (6.0 * juce::MathConstants<double>::twoPi * t)) / 44100.0;
                buf.setSample (0, i, 0.4f * env * (float) std::sin (phase));
            }
            auto file = juce::File::createTempFile (".wav");
            {
                std::unique_ptr<juce::AudioFormatWriter> w (juce::WavAudioFormat().createWriterFor (new juce::FileOutputStream (file), 44100, 1, 16, {}, 0));
                w->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
            }
            Voice2LeadProcessor proc;
            expect (proc.loadAudioFile (file));
            for (int i = 0; i < 500 && proc.getPerformance().notes.empty(); ++i) { proc.handleUpdateNowIfNeeded(); juce::Thread::sleep (10); }
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
            ed->setSize (1210, 440);
            keep (ed->createComponentSnapshot (ed->getLocalBounds()), "editor-with-notes");
            expect (proc.getPerformance().notes.size() >= 4, juce::String ((int) proc.getPerformance().notes.size()) + " notes");
            juce::Button* copy = nullptr;
            for (auto* c : ed->getChildren())
                if (auto* b = dynamic_cast<juce::Button*> (c); b != nullptr && b->getButtonText() == "Copy MIDI") copy = b;
            expect (copy != nullptr && copy->isEnabled(), "Copy MIDI is ready once there are notes");
            file.deleteFile();
        }

        beginTest ("triggersPanelFits");
        {
            Voice2LeadProcessor proc;
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
            ed->setSize (1190, 380); // the smallest the window goes
            juce::Button* tr = nullptr;
            for (auto* c : ed->getChildren())
                if (auto* b = dynamic_cast<juce::Button*> (c); b != nullptr && b->getButtonText() == "Triggers...") tr = b;
            expect (tr != nullptr && tr->isVisible());
            if (tr != nullptr)
            {
                tr->onClick();
                juce::CallOutBox* box = nullptr;
                for (auto* c : ed->getChildren()) if (auto* b = dynamic_cast<juce::CallOutBox*> (c)) box = b;
                expect (box != nullptr && ed->getLocalBounds().contains (box->getBounds()), "the panel opens inside the plugin window");
                keep (ed->createComponentSnapshot (ed->getLocalBounds()), "triggers-panel");
            }
        }

        beginTest ("keyswitchPanelFitsAndShowsJohnsSlots");
        {
            Voice2LeadProcessor proc;
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
            ed->setSize (1210, 440);
            juce::Button* ks = nullptr;
            for (auto* c : ed->getChildren())
                if (auto* b = dynamic_cast<juce::Button*> (c); b != nullptr && b->getButtonText() == "Keyswitches...") ks = b;
            expect (ks != nullptr);
            if (ks != nullptr)
            {
                ks->onClick(); // triggerClick is async
                juce::CallOutBox* box = nullptr;
                for (auto* c : ed->getChildren()) if (auto* b = dynamic_cast<juce::CallOutBox*> (c)) box = b;
                expect (box != nullptr, "the panel opens inside the plugin window");
                if (box != nullptr)
                {
                    expect (ed->getLocalBounds().contains (box->getBounds()), "panel fits in the editor");
                    keep (ed->createComponentSnapshot (ed->getLocalBounds()), "keyswitch-panel");
                    int g1 = 0;
                    std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
                    {
                        for (auto* child : c.getChildren())
                        {
                            if (auto* cb = dynamic_cast<juce::ComboBox*> (child); cb != nullptr && cb->getTitle() == "Keyswitch G-1" && cb->getText() == "Rips") ++g1;
                            walk (*child);
                        }
                    };
                    walk (*box);
                    expectEquals (g1, 1, "G-1 shows Rips");
                    box->dismiss();
                }
            }
        }

        beginTest ("disabledButtonsStayReadable");
        {
            VrfxLookAndFeel look;
            juce::TextButton b ("Undo");
            b.setLookAndFeel (&look);
            b.setSize (110, 36);
            b.setEnabled (false);
            const auto img = b.createComponentSnapshot (b.getLocalBounds());
            keep (img, "disabled-button");
            auto lum = [] (juce::Colour c)
            {
                auto lin = [] (float v) { return v <= 0.03928f ? v / 12.92f : std::pow ((v + 0.055f) / 1.055f, 2.4f); };
                return 0.2126f * lin (c.getFloatRed()) + 0.7152f * lin (c.getFloatGreen()) + 0.0722f * lin (c.getFloatBlue());
            };
            float lo = 1.0f, hi = 0.0f;
            for (int x = 30; x < 80; ++x)
                for (int y = 10; y < 26; ++y) { const float l = lum (img.getPixelAt (x, y)); lo = juce::jmin (lo, l); hi = juce::jmax (hi, l); }
            const float ratio = (hi + 0.05f) / (lo + 0.05f);
            expect (ratio >= 4.5f, "text contrast " + juce::String (ratio, 2) + ":1");
            b.setLookAndFeel (nullptr);
        }

        beginTest ("tabFollowsThePanels");
        {
            Voice2LeadProcessor proc;
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
            ed->setSize (1210, 440);
            const auto order = ed->createKeyboardFocusTraverser()->getAllComponents (ed.get());
            auto at = [&order] (const juce::String& title)
            {
                for (size_t i = 0; i < order.size(); ++i)
                    if (auto* b = dynamic_cast<juce::Button*> (order[i]); b != nullptr && b->getButtonText() == title) return (int) i;
                return -1;
            };
            // Panel by panel, top to bottom inside each: Record, Wait for Play, Load, ... Notes only, Profile, Keep takes.
            const int record = at (juce::String::fromUTF8 ("\xe2\x97\x8f Record")), arm = at ("Wait for Play"), load = at ("Load..."), notesOnly = at ("Notes only"), profile = at ("Keyswitches..."), keep = at ("Keep takes");
            expect (record >= 0 && record < arm && arm < load && load < notesOnly && notesOnly < profile && profile < keep,
                    juce::String (arm) + " " + juce::String (load) + " " + juce::String (notesOnly) + " " + juce::String (profile) + " " + juce::String (keep));
        }

        beginTest ("everyControlTakesKeyboardFocus");
        {
            Voice2LeadProcessor proc;
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
            const auto reachable = ed->createKeyboardFocusTraverser()->getAllComponents (ed.get());
            int controls = 0;
            std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
            {
                for (auto* child : c.getChildren())
                {
                    const bool control = dynamic_cast<juce::Button*> (child) || dynamic_cast<juce::ComboBox*> (child) || dynamic_cast<juce::Slider*> (child);
                    if (control && child->isVisible() && child->isEnabled()) // disabled ones are skipped by Tab, as they should be
                    {
                        ++controls;
                        expect (child->getWantsKeyboardFocus() && std::find (reachable.begin(), reachable.end(), child) != reachable.end(),
                                child->getName() + " / " + child->getTitle() + " is reachable with Tab");
                    }
                    else walk (*child);
                }
            };
            walk (*ed);
            expect (controls > 15, juce::String (controls) + " controls");
        }
    }
};

static LookTest lookTest;
