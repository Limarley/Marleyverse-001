#include "DreamScene.h"
#include "BinaryData.h"
#include <cmath>

namespace dream
{
using namespace juce;

static Font load (const char* data, int size, float height)
{
    // JUCE caches these itself. A static cache here would outlive JUCE and crash the host on exit.
    return Font (FontOptions (Typeface::createSystemTypefaceFor (data, (size_t) size)).withHeight (height));
}
Font label (float h)  { return load (BinaryData::PoppinsMedium_ttf, BinaryData::PoppinsMedium_ttfSize, h); }
Font pixel (float h)  { return load (BinaryData::PressStart2PRegular_ttf, BinaryData::PressStart2PRegular_ttfSize, h); }
Font screen (float h) { return load (BinaryData::VT323Regular_ttf, BinaryData::VT323Regular_ttfSize, h); }

//==============================================================================
static float hash (int x, int y)
{
    auto n = (uint32_t) (x * 374761393 + y * 668265263);
    n = (n ^ (n >> 13)) * 1274126177u;
    return (float) ((n ^ (n >> 16)) & 0xffff) / 65535.0f;
}
static float noise (float x, float y)
{
    const int xi = (int) std::floor (x), yi = (int) std::floor (y);
    auto ease = [] (float t) { return t * t * (3.0f - 2.0f * t); };
    const float u = ease (x - (float) xi), v = ease (y - (float) yi);
    return jmap (v, jmap (u, hash (xi, yi), hash (xi + 1, yi)), jmap (u, hash (xi, yi + 1), hash (xi + 1, yi + 1)));
}
static float fbm (float x, float y)
{
    float s = 0, a = 0.5f;
    for (int i = 0; i < 6; ++i) { s += a * noise (x, y); x = x * 2.03f + 11.0f; y = y * 2.03f + 5.0f; a *= 0.5f; }
    return s;
}

Scene::Scene()
{
    setInterceptsMouseClicks (false, false);
    setBufferedToImage (true);

    // Soft cumulus layer, lit from above
    clouds = Image (Image::ARGB, 600, 330, true);
    Image::BitmapData px (clouds, Image::BitmapData::writeOnly);
    for (int y = 0; y < clouds.getHeight(); ++y)
        for (int x = 0; x < clouds.getWidth(); ++x)
        {
            const float fx = (float) x / 105.0f, fy = (float) y / 62.0f;
            const float d = fbm (fx, fy), above = fbm (fx - 0.03f, fy - 0.16f);
            const float cover = jlimit (0.0f, 1.0f, (d - 0.46f) * 5.0f);
            const float light = jlimit (0.0f, 1.0f, 0.62f + (d - above) * 3.4f);
            const auto c = Colour (0xff120a22).interpolatedWith (Colour (0xff7d6a9e), light * light);
            px.setPixelColour (x, y, c.withAlpha (cover * 0.88f));
        }
}

void Scene::paint (Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    const float w = area.getWidth(), h = area.getHeight(), horizon = 612.0f;

    ColourGradient skyFill (Colour (0xff05030d), 0, 0, Colour (0xff7a2148), 0, horizon, false);
    skyFill.addColour (0.30, Colour (0xff130b2b));
    skyFill.addColour (0.65, Colour (0xff3a1650));
    g.setGradientFill (skyFill);
    g.fillRect (area);

    // A pale moon rising behind the eye
    const juce::Point<float> moon (w / 2, 104.0f);
    ColourGradient halo (Colour (0xffb9a2e8).withAlpha (0.50f), moon.x, moon.y, Colour (0x00b9a2e8), moon.x + 330, moon.y, true);
    g.setGradientFill (halo); g.fillEllipse (moon.x - 330, moon.y - 330, 660, 660);
    g.setGradientFill (ColourGradient (Colour (0xffd9cfe6), moon.x - 40, moon.y - 60, Colour (0xff57487a), moon.x + 90, moon.y + 120, true));
    g.fillEllipse (moon.x - 134, moon.y - 134, 268, 268);
    g.setOpacity (0.16f);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (clouds, { 0, 0, w, horizon });

    // Checkerboard floor
    ColourGradient floorFill (Colour (0xff6b2147), 0, horizon, Colour (0xff47306b), 0, h, false);
    g.setGradientFill (floorFill);
    g.fillRect (0.0f, horizon, w, h - horizon);
    const float vx = w / 2;
    auto rowY = [&] (int r) { return horizon + (h - horizon) * 1.25f / (1.0f + 0.62f * (float) r); };
    for (int r = 0; r < 26; ++r)
        for (int c = -22; c < 22; ++c)
            if (((r + c) & 1) == 0)
            {
                const float y0 = rowY (r), y1 = rowY (r + 1), k0 = (y0 - horizon) / (h - horizon), k1 = (y1 - horizon) / (h - horizon);
                Path q;
                q.addQuadrilateral (vx + (float) c * 150 * k0, y0, vx + (float) (c + 1) * 150 * k0, y0,
                                    vx + (float) (c + 1) * 150 * k1, y1, vx + (float) c * 150 * k1, y1);
                g.setColour (Colour (0xff07040f).withAlpha (jlimit (0.0f, 0.94f, k0 * 1.6f)));
                g.fillPath (q);
            }
    g.setGradientFill (ColourGradient (Colour (0xffd0405f).withAlpha (0.45f), 0, horizon - 26, Colour (0x00d0405f), 0, horizon + 46, false));
    g.fillRect (0.0f, horizon - 26, w, 72.0f);

    // Sparkles
    Random rnd (7);
    for (int i = 0; i < 22; ++i)
    {
        const float x = rnd.nextFloat() * w, y = rnd.nextFloat() * 170.0f, s = 1.5f + rnd.nextFloat() * 5.0f;
        const float d = s > 4.5f ? 3.0f : 2.0f; // square stars, like pixels
        g.setColour (Colours::white.withAlpha (0.25f + rnd.nextFloat() * 0.6f));
        g.fillRect (std::floor (x), std::floor (y), d, d);
    }

    // Instrument body
    const auto b = body();
    for (int i = 0; i < 12; ++i)
    {
        g.setColour (Colours::black.withAlpha (0.07f));
        g.fillEllipse (b.getX() - 24 + (float) i * 7, b.getBottom() - 22 + (float) i * 1.6f, b.getWidth() + 48 - (float) i * 14, 48.0f - (float) i * 3);
    }
    Path shell; shell.addRoundedRectangle (b, 34.0f);
    ColourGradient plastic (Colour (0xff4a2b78).withAlpha (0.84f), 0, b.getY(), Colour (0xff0d0619).withAlpha (0.96f), 0, b.getBottom(), false);
    plastic.addColour (0.25, Colour (0xff28143f).withAlpha (0.91f));
    g.setGradientFill (plastic);
    g.fillPath (shell);
    {
        Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (shell);

        // Light pooling at the edges
        g.setGradientFill (ColourGradient (lilac.withAlpha (0.24f), 0, b.getY(), Colours::transparentWhite, 0, b.getY() + 26, false));
        g.fillRect (b.withHeight (26));
        g.setGradientFill (ColourGradient (Colours::transparentBlack, 0, b.getBottom() - 40, Colour (0xffc22a55).withAlpha (0.26f), 0, b.getBottom(), false));
        g.fillRect (b.withTop (b.getBottom() - 40));
        g.setGradientFill (ColourGradient (lilac.withAlpha (0.09f), b.getX(), 0, Colours::transparentWhite, b.getX() + 40, 0, false));
        g.fillRect (b.withWidth (40));
    }
    g.setGradientFill (ColourGradient (lilac.withAlpha (0.60f), 0, b.getY(), red.withAlpha (0.22f), 0, b.getBottom(), false));
    g.drawRoundedRectangle (b.reduced (0.8f), 34, 1.6f);

    // Wordmark
    g.setColour (cream);
    g.setFont (pixel (24));
    g.drawText ("MARLEYVERSE-001", Rectangle<float> (60, 62, 380, 28), Justification::centredLeft, false);

    // A door standing in the sky
    Rectangle<float> door (1010, 34, 54, 98);
    g.setGradientFill (ColourGradient (red.withAlpha (0.50f), door.getCentreX(), door.getCentreY(), red.withAlpha (0.0f), door.getCentreX() + 120, door.getCentreY(), true));
    g.fillEllipse (door.getCentreX() - 120, door.getCentreY() - 120, 240, 240);
    g.setGradientFill (ColourGradient (Colour (0xff4a0716), 0, door.getY(), Colour (0xffff6a3c), 0, door.getBottom(), false));
    g.fillRect (door);
    g.setColour (Colour (0xff1a0f24)); g.drawRect (door.expanded (3, 3).withBottom (door.getBottom()), 3.0f);
    Path leaf; leaf.addQuadrilateral (door.getRight(), door.getY(), door.getRight() + 32, door.getY() - 9, door.getRight() + 32, door.getBottom() + 12, door.getRight(), door.getBottom());
    g.setGradientFill (ColourGradient (Colour (0xff7a2430), door.getRight(), 0, Colour (0xff1a0d22), door.getRight() + 32, 0, false)); g.fillPath (leaf);
    g.setColour (orange); g.fillEllipse (door.getRight() + 23, door.getCentreY() + 3, 5, 5);
}

//==============================================================================
Eye::Eye (std::function<float()> l) : getLevel (std::move (l))
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void Eye::timerCallback()
{
    if (! isShowing()) return;
    const auto p = getMouseXYRelative().toFloat() - getLocalBounds().toFloat().getCentre();
    const float d = jmax (1.0f, p.getDistanceFromOrigin());
    const auto want = p * (jmin (1.0f, d / 260.0f) / d);
    const float level = jlimit (0.0f, 1.0f, getLevel());
    const float wantPupil = 0.36f + 0.34f * std::sqrt (level);
    if (--untilBlink <= 0) { blink = 8; untilBlink = 100 + Random::getSystemRandom().nextInt (170); }
    const float wantLid = blink > 0 ? 0.04f : 1.0f;
    if (blink > 0) --blink;
    const auto before = gaze; const float pb = pupil, lb = lid;
    gaze += (want - gaze) * 0.18f;
    pupil += (wantPupil - pupil) * 0.3f;
    lid += (wantLid - lid) * 0.5f;
    if (before.getDistanceFrom (gaze) > 0.002f || std::abs (pb - pupil) > 0.002f || std::abs (lb - lid) > 0.004f) repaint();
}

void Eye::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (10, 8);
    const auto c = b.getCentre();
    const float w = b.getWidth() / 2, h = b.getHeight() / 2 * jmax (0.03f, lid);
    Path almond;
    almond.startNewSubPath (c.x - w, c.y);
    almond.cubicTo (c.x - w * 0.45f, c.y - h * 1.32f, c.x + w * 0.45f, c.y - h * 1.32f, c.x + w, c.y);
    almond.cubicTo (c.x + w * 0.45f, c.y + h * 1.32f, c.x - w * 0.45f, c.y + h * 1.32f, c.x - w, c.y);
    almond.closeSubPath();
    g.setColour (ink.withAlpha (0.55f)); g.strokePath (almond, PathStrokeType (12, PathStrokeType::curved));
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (almond);
        g.setGradientFill (ColourGradient (Colour (0xffe4dcec), c.x, c.y, Colour (0xff6a4672), c.x + w, c.y, true)); g.fillPath (almond);
        const float r = b.getHeight() * 0.40f;
        const auto i = c + juce::Point<float> (gaze.x * w * 0.42f, gaze.y * b.getHeight() * 0.16f);
        ColourGradient iris (Colour (0xffff7a3c), i.x, i.y, Colour (0xff25052e), i.x + r, i.y, true);
        iris.addColour (0.55, Colour (0xffd9264a)); iris.addColour (0.8, Colour (0xff7a1450));
        g.setGradientFill (iris); g.fillEllipse (i.x - r, i.y - r, r * 2, r * 2);
        g.setColour (Colours::white.withAlpha (0.22f));
        for (int k = 0; k < 36; ++k) { const float a = (float) k * MathConstants<float>::twoPi / 36; g.drawLine (i.x + std::cos (a) * r * 0.5f, i.y + std::sin (a) * r * 0.5f, i.x + std::cos (a) * r * 0.95f, i.y + std::sin (a) * r * 0.95f, 1); }
        const float p = r * pupil; g.setColour (ink); g.fillEllipse (i.x - p, i.y - p, p * 2, p * 2);
        g.setColour (Colours::white); g.fillEllipse (i.x - r * 0.45f, i.y - r * 0.55f, r * 0.34f, r * 0.34f); g.fillEllipse (i.x + r * 0.22f, i.y + r * 0.25f, r * 0.15f, r * 0.15f);
        g.setGradientFill (ColourGradient (ink.withAlpha (0.75f), 0, c.y - h, Colours::transparentBlack, 0, c.y - h * 0.3f, false)); g.fillPath (almond);
    }
    g.setColour (ink); g.strokePath (almond, PathStrokeType (3, PathStrokeType::curved));
    if (lid > 0.3f)
        for (int k = -4; k <= 4; ++k)
        {
            const float t = (float) k / 5.0f, x = c.x + t * w * 0.95f, y = c.y - h * (1.0f - t * t) * 0.98f;
            g.drawLine (x, y, x + t * 13, y - 9 * (1 - std::abs (t) * 0.5f), 2.4f);
        }
}
}
