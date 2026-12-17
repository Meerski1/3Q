#include "Views3D.h"
#include "PluginEditor.h"
#include "BandOps.h"
#include "GlassLookAndFeel.h"
#include "UiFonts.h"

using namespace anim;

namespace
{
const float kFreqLabels[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };

juce::String freqLabel (float f)
{
    return f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f);
}

void drawSphere (juce::Graphics& g, juce::Point<float> p, float r, juce::Colour c)
{
    juce::ColourGradient grad (c.brighter (0.9f), p.x - r * 0.35f, p.y - r * 0.4f, c.darker (0.6f), p.x + r, p.y + r, true);
    grad.addColour (0.45, c);
    g.setGradientFill (grad);
    g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
}

void drawHint (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text)
{
    g.setColour (juce::Colours::white.withAlpha (0.75f));
    g.setFont (ui::font (12.5f));
    g.drawText (text, area.removeFromBottom (24).reduced (14, 0), juce::Justification::centredLeft);
}
} // namespace

//==============================================================================
// EQ3DView
//==============================================================================
EQ3DView::EQ3DView (ThreeQProcessor& p, const Look& l, EQDisplay& d) : proc (p), look (l), display (d)
{
    rows.assign ((size_t) kRows, std::vector<float> ((size_t) kPts, -120.0f));
    setOpaque (false);

    floatButton.setClickingTogglesState (true);
    floatButton.setToggleState (true, juce::dontSendNotification);
    floatButton.onClick = [this] { floating = floatButton.getToggleState(); };
    resetButton.onClick = [this]
    {
        baseYaw = -0.32f; basePitch = 0.34f; zoom = 1.0f;
        lastInteractMs = -10000.0;
    };
    addAndMakeVisible (floatButton);
    addAndMakeVisible (resetButton);
}

void EQ3DView::resized()
{
    resetButton.setBounds (getWidth() - 104, 10, 92, 24);
    floatButton.setBounds (getWidth() - 166, 10, 56, 24);
}

float EQ3DView::xOfFreq (float f) const
{
    return -kX + 2.0f * kX * std::log (juce::jlimit (20.0f, 20000.0f, f) / 20.0f) / std::log (1000.0f);
}

float EQ3DView::freqOfX (float x) const
{
    return 20.0f * std::pow (1000.0f, (x + kX) / (2.0f * kX));
}

void EQ3DView::interacted()
{
    lastInteractMs = juce::Time::getMillisecondCounterHiRes();
}

void EQ3DView::tick (double now)
{
    nowMs = now;

    // Push a new slice of spectrum into the time waterfall
    if (now - lastRowMs > 45.0)
    {
        lastRowMs = now;
        newest = (newest + 1) % kRows;
        auto& row = rows[(size_t) newest];
        for (int i = 0; i < kPts; ++i)
        {
            const float x0 = -kX + 2.0f * kX * (float) i / (float) (kPts - 1);
            const float x1 = -kX + 2.0f * kX * (float) (i + 1) / (float) (kPts - 1);
            row[(size_t) i] = display.spectrumDbBetween (freqOfX (x0), freqOfX (x1));
        }
    }

    // Gentle floating sway when you're not touching it
    float swayYaw = 0.0f, swayPitch = 0.0f;
    if (floating)
    {
        const float amount = easeInOutCubic (juce::jlimit (0.0f, 1.0f, (float) ((now - lastInteractMs - 1500.0) / 2500.0)));
        const float t = (float) (now / 1000.0);
        swayYaw = amount * 0.17f * std::sin (t * 0.33f);
        swayPitch = amount * 0.05f * std::sin (t * 0.21f);
    }

    cam.yaw = baseYaw + swayYaw;
    cam.pitch = basePitch + swayPitch;
    cam.zoom = zoom;
    cam.distance = 4.4f;
    cam.viewport = getLocalBounds().toFloat().reduced (10.0f).withTrimmedBottom (44.0f);
}

int EQ3DView::hitNode (juce::Point<float> s) const
{
    int best = -1;
    float bestD = 14.0f;
    for (int b = 0; b < ThreeQProcessor::numBands; ++b)
    {
        if (! bandops::isOn (proc, b))
            continue;
        const float g = eq::typeUsesGain (bandops::typeOf (proc, b)) ? juce::jlimit (-24.0f, 24.0f, bandops::get (proc, b, "gain")) : 0.0f;
        const auto p = cam.project ({ xOfFreq (bandops::get (proc, b, "freq")), yOfGain (g), zFront });
        const float d = p.getDistanceFrom (s);
        if (d < bestD) { bestD = d; best = b; }
    }
    return best;
}

void EQ3DView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    drawGlass (g, bounds, look.colours[Look::Background], look.glass, 12.0f);

    juce::Graphics::ScopedSaveState save (g);
    juce::Path clip;
    clip.addRoundedRectangle (bounds, 12.0f);
    g.reduceClipRegion (clip);

    const auto white = juce::Colours::white;
    auto line3 = [&] (Vec3 a, Vec3 b, float thickness) { g.drawLine (juce::Line<float> (cam.project (a), cam.project (b)), thickness); };

    // ---- Floor grid
    g.setFont (ui::font (11.0f));
    for (float f : kFreqLabels)
    {
        const float x = xOfFreq (f);
        g.setColour (white.withAlpha (0.08f));
        line3 ({ x, floorY, zFront }, { x, floorY, zBack }, 1.0f);
        const auto lp = cam.project ({ x, floorY, zFront - 0.12f });
        g.setColour (white.withAlpha (0.85f));
        g.drawText (freqLabel (f), juce::Rectangle<float> (lp.x - 20, lp.y - 7, 40, 14), juce::Justification::centred);
    }
    for (int k = 0; k <= 5; ++k)
    {
        const float z = zFront + (zBack - zFront) * (float) k / 5.0f;
        g.setColour (white.withAlpha (k == 0 ? 0.14f : 0.06f));
        line3 ({ -kX, floorY, z }, { kX, floorY, z }, 1.0f);
    }

    // ---- Time waterfall ("4D": the 4th dimension is time)
    const bool fromFront = std::cos (cam.yaw) > 0.0f;
    auto drawWaterfall = [&]
    {
        const auto c = look.colours[Look::Analyzer];
        for (int k = 0; k < kRows; ++k)
        {
            const int age = fromFront ? (kRows - 1 - k) : k; // far rows first
            const auto& row = rows[(size_t) ((newest - age + kRows) % kRows)];
            const float z = zFront + 0.1f + (zBack - zFront - 0.1f) * (float) age / (float) (kRows - 1);
            const float fade = 1.0f - (float) age / (float) kRows;

            juce::Path top, area;
            area.startNewSubPath (cam.project ({ -kX, floorY, z }));
            for (int i = 0; i < kPts; ++i)
            {
                const float x = -kX + 2.0f * kX * (float) i / (float) (kPts - 1);
                const auto p = cam.project ({ x, yOfDb (row[(size_t) i]), z });
                area.lineTo (p);
                if (i == 0) top.startNewSubPath (p); else top.lineTo (p);
            }
            area.lineTo (cam.project ({ kX, floorY, z }));
            area.closeSubPath();

            g.setColour (c.withMultipliedAlpha (0.015f + 0.07f * fade * fade));
            g.fillPath (area);
            g.setColour (c.withMultipliedAlpha (age == 0 ? 0.95f : 0.05f + 0.5f * fade * fade));
            g.strokePath (top, juce::PathStrokeType (age == 0 ? 1.8f : 0.9f));
        }
    };

    // ---- EQ curve standing in 3D
    auto drawCurve = [&]
    {
        const bandops::Response resp (proc);
        const int sel = display.getSelectedBand();
        const bool hasSel = sel >= 0 && bandops::isOn (proc, sel);

        // Front-plane guide lines
        for (int db : { -12, 0, 12 })
        {
            g.setColour (white.withAlpha (db == 0 ? 0.22f : 0.07f));
            line3 ({ -kX, yOfGain ((float) db), zFront }, { kX, yOfGain ((float) db), zFront }, 1.0f);
        }

        constexpr int N = 200;
        juce::Path front, ribbon, selPath;
        std::vector<juce::Point<float>> backPts;
        backPts.reserve (N);

        for (int i = 0; i < N; ++i)
        {
            const float x = -kX + 2.0f * kX * (float) i / (float) (N - 1);
            const double f = freqOfX (x);
            const float y = yOfGain (juce::jlimit (-30.0f, 30.0f, resp.db (f)));
            const auto fp = cam.project ({ x, y, zFront });
            backPts.push_back (cam.project ({ x, y, zFront + 0.16f }));
            if (i == 0) { front.startNewSubPath (fp); ribbon.startNewSubPath (fp); }
            else        { front.lineTo (fp); ribbon.lineTo (fp); }

            if (hasSel)
            {
                const auto sp = cam.project ({ x, yOfGain (juce::jlimit (-30.0f, 30.0f, resp.db (f, sel))), zFront });
                if (i == 0) selPath.startNewSubPath (cam.project ({ x, 0.0f, zFront }));
                selPath.lineTo (sp);
            }
        }
        for (auto it = backPts.rbegin(); it != backPts.rend(); ++it)
            ribbon.lineTo (*it);
        ribbon.closeSubPath();

        if (hasSel)
        {
            selPath.lineTo (cam.project ({ kX, 0.0f, zFront }));
            selPath.closeSubPath();
            g.setColour (look.band (sel).withMultipliedAlpha (0.25f));
            g.fillPath (selPath);
        }

        const auto curve = look.colours[Look::Curve];
        g.setColour (curve.withMultipliedAlpha (0.14f));
        g.fillPath (ribbon);
        g.setColour (curve.withMultipliedAlpha (0.18f));
        g.strokePath (front, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (curve);
        g.strokePath (front, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Band dots on stems
        for (int b = 0; b < ThreeQProcessor::numBands; ++b)
        {
            if (! bandops::isOn (proc, b))
                continue;
            const float gain = eq::typeUsesGain (bandops::typeOf (proc, b)) ? juce::jlimit (-24.0f, 24.0f, bandops::get (proc, b, "gain")) : 0.0f;
            const Vec3 pos { xOfFreq (bandops::get (proc, b, "freq")), yOfGain (gain), zFront };
            const auto p = cam.project (pos);
            const auto fp = cam.project ({ pos.x, floorY, zFront });
            const auto c = look.band (b);
            const bool isSel = (b == sel), isHot = (b == hovered || b == dragNode);

            const float dashes[] = { 4.0f, 4.0f };
            g.setColour (c.withAlpha (0.4f));
            g.drawDashedLine (juce::Line<float> (p, fp), dashes, 2, 1.2f);
            g.setColour (c.withAlpha (0.45f));
            g.fillEllipse (fp.x - 4, fp.y - 2, 8, 4);

            const float r = juce::jlimit (5.0f, 15.0f, 0.06f * cam.scaleAt (pos)) * (isSel || isHot ? 1.2f : 1.0f);
            g.setColour (c.withAlpha (0.25f));
            g.fillEllipse (p.x - r - 6, p.y - r - 6, (r + 6) * 2, (r + 6) * 2);
            drawSphere (g, p, r, c);
            if (isSel)
            {
                g.setColour (white);
                g.drawEllipse (p.x - r, p.y - r, r * 2, r * 2, 1.6f);
            }
            g.setColour (juce::Colours::black.withAlpha (0.75f));
            g.setFont (ui::font (juce::jmax (9.0f, r * 1.1f), true));
            g.drawText (juce::String (b + 1), juce::Rectangle<float> (p.x - r, p.y - r, r * 2, r * 2), juce::Justification::centred);
        }
    };

    if (fromFront) { drawWaterfall(); drawCurve(); }
    else           { drawCurve(); drawWaterfall(); }

    drawHint (g, bounds, "Drag: spin   Drag dots: EQ   Scroll: zoom (or Q on a dot)   Double-click: add/remove band");
}

void EQ3DView::mouseDown (const juce::MouseEvent& e)
{
    lastMouse = e.position;
    interacted();
    const int hit = hitNode (e.position);

    if (e.mods.isPopupMenu())
    {
        if (hit >= 0)
        {
            display.setSelectedBand (hit);
            bandops::showBandMenu (proc, hit, [safe = juce::Component::SafePointer<EQDisplay> (&display), hit]
            {
                if (safe != nullptr && safe->getSelectedBand() == hit)
                    safe->setSelectedBand (-1);
            });
        }
        return;
    }

    if (hit >= 0)
    {
        dragNode = hit;
        display.setSelectedBand (hit);
        bandops::gesture (proc, ThreeQProcessor::paramID (hit, "freq"), true);
        bandops::gesture (proc, ThreeQProcessor::paramID (hit, "gain"), true);
    }
    else
    {
        rotating = true;
    }
}

void EQ3DView::mouseDrag (const juce::MouseEvent& e)
{
    interacted();

    if (dragNode >= 0)
    {
        Vec3 h;
        if (cam.rayToPlane (e.position, 2, zFront, h))
        {
            bandops::set (proc, dragNode, "freq", juce::jlimit (20.0f, 20000.0f, freqOfX (juce::jlimit (-kX, kX, h.x))), false);
            if (eq::typeUsesGain (bandops::typeOf (proc, dragNode)))
                bandops::set (proc, dragNode, "gain", juce::jlimit (-30.0f, 30.0f, gainOfY (h.y)), false);
        }
    }
    else if (rotating)
    {
        const auto d = e.position - lastMouse;
        baseYaw += d.x * 0.008f;
        basePitch = juce::jlimit (-0.15f, 1.35f, basePitch + d.y * 0.006f);
        cam.yaw = baseYaw;
        cam.pitch = basePitch;
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }
    lastMouse = e.position;
}

void EQ3DView::mouseUp (const juce::MouseEvent&)
{
    if (dragNode >= 0)
    {
        bandops::gesture (proc, ThreeQProcessor::paramID (dragNode, "freq"), false);
        bandops::gesture (proc, ThreeQProcessor::paramID (dragNode, "gain"), false);
    }
    dragNode = -1;
    rotating = false;
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

void EQ3DView::mouseMove (const juce::MouseEvent& e)
{
    const int h = hitNode (e.position);
    if (h != hovered)
    {
        hovered = h;
        setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
}

void EQ3DView::mouseDoubleClick (const juce::MouseEvent& e)
{
    interacted();
    const int hit = hitNode (e.position);
    if (hit >= 0)
    {
        bandops::set (proc, hit, "on", 0.0f);
        if (display.getSelectedBand() == hit)
            display.setSelectedBand (-1);
        return;
    }

    Vec3 h;
    if (cam.rayToPlane (e.position, 2, zFront, h) && std::abs (h.x) <= kX)
    {
        const int b = bandops::addBand (proc, freqOfX (h.x), juce::jlimit (-30.0f, 30.0f, gainOfY (h.y)));
        if (b >= 0)
            display.setSelectedBand (b);
    }
}

void EQ3DView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    interacted();
    const float delta = w.deltaY != 0.0f ? w.deltaY : w.deltaX;
    const int hit = hitNode (e.position);
    if (hit >= 0)
        bandops::set (proc, hit, "q", juce::jlimit (0.1f, 18.0f, bandops::get (proc, hit, "q") * std::exp (delta * 1.5f)));
    else
        zoom = juce::jlimit (0.45f, 2.6f, zoom * std::exp (delta * 0.6f));
}

//==============================================================================
// SpaceView
//==============================================================================
SpaceView::SpaceView (ThreeQProcessor& p, const Look& l) : proc (p), look (l)
{
    setOpaque (false);
    resetButton.onClick = [this] { yaw = 0.35f; pitch = 0.62f; zoom = 1.0f; };
    addAndMakeVisible (resetButton);
}

void SpaceView::resized()
{
    resetButton.setBounds (getWidth() - 104, 10, 92, 24);
}

void SpaceView::tick (double now)
{
    nowMs = now;
    cam.yaw = yaw;
    cam.pitch = pitch;
    cam.zoom = zoom;
    cam.distance = 5.6f;
    cam.viewport = getLocalBounds().toFloat().reduced (10.0f).withTrimmedBottom (10.0f);
}

Vec3 SpaceView::soundPosition() const
{
    const bool on = bandops::get (proc, "sp_on") > 0.5f;
    const bool orbiting = on && bandops::get (proc, "sp_orbit") > 0.0005f;
    const float azDeg = orbiting ? proc.effectiveAzimuth.load() : bandops::get (proc, "sp_az");
    const float a = azDeg * juce::MathConstants<float>::pi / 180.0f;
    const float e = bandops::get (proc, "sp_el") * juce::MathConstants<float>::pi / 180.0f;
    const float r = radiusFor (bandops::get (proc, "sp_dist") / 100.0f);
    return { r * std::sin (a) * std::cos (e), r * std::sin (e), r * std::cos (a) * std::cos (e) };
}

void SpaceView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    drawGlass (g, bounds, look.colours[Look::Background], look.glass, 12.0f);

    juce::Graphics::ScopedSaveState save (g);
    juce::Path clip;
    clip.addRoundedRectangle (bounds, 12.0f);
    g.reduceClipRegion (clip);

    const auto white = juce::Colours::white;
    const auto accent = look.colours[Look::Accent];
    const bool on = bandops::get (proc, "sp_on") > 0.5f;
    const float orbitHz = bandops::get (proc, "sp_orbit");
    const float pi = juce::MathConstants<float>::pi;
    const float headDepth = cam.depth ({ 0, 0, 0 });

    auto frontness = [&] (Vec3 p, float span) { return juce::jlimit (0.0f, 1.0f, (headDepth - cam.depth (p)) / span * 0.5f + 0.5f); };

    // ---- Floor rings and compass
    for (float rr : { 0.6f, 1.1f, 1.6f })
    {
        juce::Path ring;
        for (int i = 0; i <= 96; ++i)
        {
            const float a = 2.0f * pi * (float) i / 96.0f;
            const auto p = cam.project ({ rr * std::sin (a), floorY, rr * std::cos (a) });
            if (i == 0) ring.startNewSubPath (p); else ring.lineTo (p);
        }
        g.setColour (white.withAlpha (0.1f));
        g.strokePath (ring, juce::PathStrokeType (1.0f));
    }
    g.setColour (white.withAlpha (0.07f));
    g.drawLine (juce::Line<float> (cam.project ({ -1.7f, floorY, 0 }), cam.project ({ 1.7f, floorY, 0 })), 1.0f);
    g.drawLine (juce::Line<float> (cam.project ({ 0, floorY, -1.7f }), cam.project ({ 0, floorY, 1.7f })), 1.0f);

    g.setFont (ui::font (11.0f, true));
    const std::pair<const char*, Vec3> compass[] = { { "FRONT", { 0, floorY, 1.9f } }, { "BACK", { 0, floorY, -1.9f } },
                                                     { "LEFT", { -1.95f, floorY, 0 } }, { "RIGHT", { 1.95f, floorY, 0 } } };
    for (auto& [text, pos] : compass)
    {
        const auto p = cam.project (pos);
        g.setColour (white.withAlpha (0.85f));
        g.drawText (text, juce::Rectangle<float> (p.x - 30, p.y - 8, 60, 16), juce::Justification::centred);
    }

    // ---- Wireframe sphere the sound lives on
    const float r = radiusFor (bandops::get (proc, "sp_dist") / 100.0f);
    auto segment = [&] (Vec3 a, Vec3 b)
    {
        const float f = frontness ((a + b) * 0.5f, r * 2.0f);
        g.setColour (accent.withAlpha ((0.04f + 0.16f * f) * (on ? 1.0f : 0.6f)));
        g.drawLine (juce::Line<float> (cam.project (a), cam.project (b)), 1.0f);
    };
    auto onSphere = [&] (float az, float el) { return Vec3 { r * std::sin (az) * std::cos (el), r * std::sin (el), r * std::cos (az) * std::cos (el) }; };

    for (float elDeg : { -30.0f, 0.0f, 30.0f, 60.0f })
        for (int i = 0; i < 64; ++i)
            segment (onSphere (2.0f * pi * (float) i / 64.0f, elDeg * pi / 180.0f),
                     onSphere (2.0f * pi * (float) (i + 1) / 64.0f, elDeg * pi / 180.0f));
    for (int k = 0; k < 12; ++k)
        for (int i = 0; i < 20; ++i)
        {
            const float az = 2.0f * pi * (float) k / 12.0f;
            const float e0 = (-40.0f + 120.0f * (float) i / 20.0f) * pi / 180.0f;
            const float e1 = (-40.0f + 120.0f * (float) (i + 1) / 20.0f) * pi / 180.0f;
            segment (onSphere (az, e0), onSphere (az, e1));
        }

    // ---- Orbit path
    const Vec3 sound = soundPosition();
    if (on && orbitHz > 0.0005f)
    {
        juce::Path orbit;
        for (int i = 0; i <= 96; ++i)
        {
            const float a = 2.0f * pi * (float) i / 96.0f;
            const auto p = cam.project ({ r * std::sin (a) * std::cos (std::asin (sound.y / r)), sound.y,
                                          r * std::cos (a) * std::cos (std::asin (sound.y / r)) });
            if (i == 0) orbit.startNewSubPath (p); else orbit.lineTo (p);
        }
        g.setColour (accent.withAlpha (0.45f));
        g.strokePath (orbit, juce::PathStrokeType (1.6f));
    }

    // ---- Sound guide lines
    const auto sp = cam.project (sound);
    const auto shadow = cam.project ({ sound.x, floorY, sound.z });
    const float dashes[] = { 4.0f, 5.0f };
    g.setColour (accent.withAlpha (0.4f));
    g.drawDashedLine (juce::Line<float> (sp, shadow), dashes, 2, 1.2f);
    g.fillEllipse (shadow.x - 9, shadow.y - 3, 18, 6);
    g.setColour (accent.withAlpha (0.22f));
    g.drawLine (juce::Line<float> (sp, cam.project ({ 0, 0, 0 })), 1.2f);

    // ---- Head with headphones, and the sound orb (drawn back to front)
    auto drawHead = [&]
    {
        const Vec3 origin { 0, 0, 0 };
        const auto c = cam.project (origin);
        const float R = headR * cam.scaleAt (origin);
        const Vec3 cupL { -0.25f, 0.0f, 0.0f }, cupR { 0.25f, 0.0f, 0.0f }, nose { 0.0f, 0.0f, headR * 1.05f };

        auto drawCup = [&] (Vec3 cup)
        {
            const auto p = cam.project (cup);
            const float cr = 0.075f * cam.scaleAt (cup);
            drawSphere (g, p, cr, accent.darker (0.2f));
        };
        auto drawNose = [&]
        {
            const auto p = cam.project (nose);
            const float nr = 0.045f * cam.scaleAt (nose);
            g.setColour (juce::Colour (0xffd9dde6));
            g.fillEllipse (p.x - nr, p.y - nr, nr * 2, nr * 2);
        };

        const bool noseInFront = cam.depth (nose) < headDepth;
        if (cam.depth (cupL) > headDepth) drawCup (cupL);
        if (cam.depth (cupR) > headDepth) drawCup (cupR);
        if (! noseInFront) drawNose();

        drawSphere (g, c, R, juce::Colour (0xffc9ced8));

        if (noseInFront) drawNose();
        if (cam.depth (cupL) <= headDepth) drawCup (cupL);
        if (cam.depth (cupR) <= headDepth) drawCup (cupR);

        juce::Path band;
        for (int i = 0; i <= 32; ++i)
        {
            const float a = pi * (float) i / 32.0f;
            const auto p = cam.project ({ 0.25f * std::cos (a), 0.25f * std::sin (a), 0.0f });
            if (i == 0) band.startNewSubPath (p); else band.lineTo (p);
        }
        g.setColour (accent);
        g.strokePath (band, juce::PathStrokeType (juce::jmax (2.0f, R * 0.12f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };

    auto drawOrb = [&]
    {
        const float scale = cam.scaleAt (sound);
        const float rr = 0.09f * scale;
        const float bright = on ? 1.0f : 0.45f;

        // Pulsing sound waves
        for (int k = 0; k < 3; ++k)
        {
            const float ph = (float) std::fmod (nowMs / 1000.0 * 0.8 + (double) k / 3.0, 1.0);
            const float wr = rr * (1.0f + ph * 2.6f);
            g.setColour (accent.withAlpha ((1.0f - ph) * 0.55f * bright));
            g.drawEllipse (sp.x - wr, sp.y - wr, wr * 2, wr * 2, 1.5f);
        }

        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.55f * bright), sp.x, sp.y,
                                                 accent.withAlpha (0.0f), sp.x + rr * 2.8f, sp.y, true));
        g.fillEllipse (sp.x - rr * 2.8f, sp.y - rr * 2.8f, rr * 5.6f, rr * 5.6f);
        drawSphere (g, sp, rr, on ? accent.brighter (0.3f) : juce::Colour (0xff8a8f9a));

        g.setColour (white.withAlpha (0.9f * bright));
        g.setFont (ui::font (12.0f, true));
        g.drawText ("SOUND", juce::Rectangle<float> (sp.x - 40, sp.y - rr - 22, 80, 16), juce::Justification::centred);
    };

    if (cam.depth (sound) > headDepth) { drawOrb(); drawHead(); }
    else                               { drawHead(); drawOrb(); }

    if (! on)
    {
        g.setColour (white.withAlpha (0.75f));
        g.setFont (ui::font (14.0f));
        g.drawText ("3D Audio is off: drag the SOUND ball (or click Enable below) to turn it on",
                    bounds.withHeight (44.0f).translated (0, 8), juce::Justification::centred);
    }

    drawHint (g, bounds, "Drag SOUND: move it around your head   Shift+drag: height   Drag space: spin view   Use headphones!");
}

void SpaceView::mouseDown (const juce::MouseEvent& e)
{
    lastMouse = e.position;
    const auto sound = soundPosition();
    const float grab = juce::jmax (18.0f, 0.09f * cam.scaleAt (sound) * 1.8f);

    if (cam.project (sound).getDistanceFrom (e.position) < grab)
    {
        dragOrb = true;
        for (auto* id : { "sp_az", "sp_dist", "sp_el" })
            bandops::gesture (proc, id, true);
        if (bandops::get (proc, "sp_on") < 0.5f)
            bandops::set (proc, "sp_on", 1.0f);
    }
    else
    {
        rotating = true;
    }
}

void SpaceView::mouseDrag (const juce::MouseEvent& e)
{
    const auto d = e.position - lastMouse;
    lastMouse = e.position;

    if (dragOrb)
    {
        if (e.mods.isShiftDown())
        {
            bandops::set (proc, "sp_el", juce::jlimit (-40.0f, 80.0f, bandops::get (proc, "sp_el") - d.y * 0.6f), false);
            return;
        }

        Vec3 h;
        if (cam.rayToPlane (e.position, 1, soundPosition().y, h))
        {
            const float azHit = std::atan2 (h.x, h.z) * 180.0f / juce::MathConstants<float>::pi;
            const float el = bandops::get (proc, "sp_el") * juce::MathConstants<float>::pi / 180.0f;
            const float radius = std::sqrt (h.x * h.x + h.z * h.z) / juce::jmax (0.25f, std::cos (el));
            const float dist = juce::jlimit (0.0f, 100.0f, (radius - 0.6f) / 1.0f * 100.0f);

            // While orbiting, keep the orbit going from where you drop it
            float offset = 0.0f;
            if (bandops::get (proc, "sp_orbit") > 0.0005f)
                offset = proc.effectiveAzimuth.load() - bandops::get (proc, "sp_az");
            float az = std::fmod (azHit - offset + 540.0f, 360.0f) - 180.0f;

            bandops::set (proc, "sp_az", az, false);
            bandops::set (proc, "sp_dist", dist, false);
        }
    }
    else if (rotating)
    {
        yaw += d.x * 0.008f;
        pitch = juce::jlimit (0.05f, 1.45f, pitch + d.y * 0.006f);
        cam.yaw = yaw;
        cam.pitch = pitch;
    }
}

void SpaceView::mouseUp (const juce::MouseEvent&)
{
    if (dragOrb)
        for (auto* id : { "sp_az", "sp_dist", "sp_el" })
            bandops::gesture (proc, id, false);
    dragOrb = false;
    rotating = false;
}

void SpaceView::mouseDoubleClick (const juce::MouseEvent&)
{
    yaw = 0.35f; pitch = 0.62f; zoom = 1.0f;
}

void SpaceView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float delta = w.deltaY != 0.0f ? w.deltaY : w.deltaX;
    const auto sound = soundPosition();
    if (cam.project (sound).getDistanceFrom (e.position) < 30.0f)
        bandops::set (proc, "sp_el", juce::jlimit (-40.0f, 80.0f, bandops::get (proc, "sp_el") + delta * 25.0f));
    else
        zoom = juce::jlimit (0.5f, 2.4f, zoom * std::exp (delta * 0.6f));
}
