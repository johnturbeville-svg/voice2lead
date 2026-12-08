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
            expect (img.isValid() && img.getWidth() == 160 && img.getHeight() == 160);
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
            for (auto [w, h] : { std::pair { 1100, 330 }, std::pair { 1120, 420 }, std::pair { 2000, 1000 } })
            {
                ed->setSize (w, h);
                keep (ed->createComponentSnapshot (ed->getLocalBounds()), "editor-" + juce::String (w) + "x" + juce::String (h));
                for (auto* c : ed->getChildren())
                    if (c->isVisible())
                        expect (ed->getLocalBounds().contains (c->getBounds()), c->getName() + " fits at " + juce::String (w));
            }
        }
    }
};

static LookTest lookTest;
