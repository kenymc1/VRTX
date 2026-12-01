// VRTX - draws the app icon from the same logo code the plugin window uses.
// Usage: CktIconRender out.png [size]
// The result is kept in Resources/icon and used for the standalone app on Mac and Windows.
#include <juce_gui_basics/juce_gui_basics.h>
#include "gui/CktLookAndFeel.h"
#include <cstdio>

using namespace ckt::ui;

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: CktIconRender out.png [size]\n"); return 2; }
    const int size = argc > 2 ? std::atoi (argv[2]) : 1024;
    juce::ScopedJuceInitialiser_GUI gui;

    // the logo, large, on its own, cropped to what it covers
    const float k = 12.0f;
    juce::Image logo (juce::Image::ARGB, (int) (260 * k), (int) (90 * k), true);
    {
        juce::Graphics g (logo);
        g.addTransform (juce::AffineTransform::scale (k));
        drawLogo (g, { 20.0f, 10.0f, 210.0f, 60.0f }, "VRTX");
    }
    int x0 = logo.getWidth(), y0 = logo.getHeight(), x1 = 0, y1 = 0;
    for (int y = 0; y < logo.getHeight(); ++y)
        for (int x = 0; x < logo.getWidth(); ++x)
            if (logo.getPixelAt (x, y).getAlpha() > 8) { x0 = std::min (x0, x); y0 = std::min (y0, y); x1 = std::max (x1, x); y1 = std::max (y1, y); }
    // what the logo covers, in its own 210 x 60 drawing units
    const auto box = juce::Rectangle<float> ((float) x0, (float) y0, (float) (x1 - x0 + 1), (float) (y1 - y0 + 1)) / k;

    // a dark rounded tile with a violet glow, the logo in the middle
    juce::Image icon (juce::Image::ARGB, size, size, true);
    {
        juce::Graphics g (icon);
        const float s = (float) size;
        const auto tile = juce::Rectangle<float> (s, s).reduced (s * 0.06f);   // the margin Apple's icon grid leaves
        const float rad = tile.getWidth() * 0.225f;
        juce::ColourGradient bg (col::panel.brighter (0.15f), tile.getX(), tile.getY(), col::bg.darker (0.3f), tile.getX(), tile.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (tile, rad);
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip; clip.addRoundedRectangle (tile, rad);
            g.reduceClipRegion (clip);
            juce::ColourGradient glow (col::violet().acc.withAlpha (0.42f), tile.getCentreX(), tile.getCentreY(),
                                       col::violet().deep.withAlpha (0.0f), tile.getCentreX(), tile.getY() - tile.getHeight() * 0.05f, true);
            g.setGradientFill (glow);
            g.fillRect (tile);
        }
        g.setColour (col::violet().acc.withAlpha (0.55f));
        g.drawRoundedRectangle (tile.reduced (s * 0.004f), rad, s * 0.006f);

        const float w = tile.getWidth() * 0.8f;
        const float scale = w / box.getWidth();
        const auto dest = juce::Rectangle<float> (w, box.getHeight() * scale).withCentre (tile.getCentre());
        // drawn straight onto the tile (not pasted as a picture) so the colours stay as bright as in the plugin
        g.addTransform (juce::AffineTransform::translation (-box.getX(), -box.getY()).scaled (scale).translated (dest.getX(), dest.getY()));
        drawLogo (g, { 20.0f, 10.0f, 210.0f, 60.0f }, "VRTX");
    }

    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    out.deleteFile();
    juce::FileOutputStream os (out);
    if (! os.openedOk() || ! juce::PNGImageFormat().writeImageToStream (icon, os)) { std::printf ("could not write %s\n", argv[1]); return 1; }
    std::printf ("wrote %s (%d x %d)\n", out.getFullPathName().toRawUTF8(), size, size);
    return 0;
}
