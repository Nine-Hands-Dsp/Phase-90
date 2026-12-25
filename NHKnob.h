#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace nh
{
struct KnobStyle      // hors de la classe : GCC / Clang refusent `Style s = {}` sur une struct interne a initialiseurs
{
    float startAngle = juce::degreesToRadians (-135.0f);
    float endAngle   = juce::degreesToRadians ( 135.0f);
    juce::Point<float> shadowOffset { 0.025f, 0.025f };   // lumiere en haut a gauche a 45 deg -> ombre a 45 deg vers le bas a droite
    float dragPixels = 250.0f;
};

// Potard en calques : ombre, couronne, chapeau, usure et index tournent ensemble au meme angle, nets
// (aucun flou de mouvement) ; les reflets restent fixes. Calques reduits une fois a la taille physique
// (par moities successives : bords nets) puis tournes a 1:1.
class Knob : public juce::Component, private juce::Timer
{
public:
    struct Layers { juce::Image shadow, crown, cap, wear, marker, highlight; };

    using Style = KnobStyle;

    Knob (juce::RangedAudioParameter& p, Layers l, Style s = {})
        : param (p), layers (std::move (l)), style (s),
          attachment (p, [this] (float v) { target = param.convertTo0to1 (v); }, nullptr)
    {
        attachment.sendInitialUpdate();
        startTimerHz (30);
    }

    std::function<void (const juce::MouseEvent&)> onRightClick;
    void setForcedScale (float s) { forcedScale = s; resizeSettle = 1; }   // outil de captures

    void resized() override { resizeSettle = frame.isValid() ? 3 : 1; }

    void paint (juce::Graphics& g) override
    {
        paintScale = (float) g.getInternalContext().getPhysicalPixelScaleFactor();   // lecture seule
        if (frame.isValid()) g.drawImage (frame, getLocalBounds().toFloat());
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick (e); return; }
        dragging = true; lastY = e.position.y; attachment.beginGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const auto range = style.dragPixels * (e.mods.isShiftDown() ? 5.0f : 1.0f);
        const auto dy = e.position.y - lastY; lastY = e.position.y;
        setNormalised (target - dy / range, true);
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragging) attachment.endGesture(); dragging = false; }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) setNormalised (param.getDefaultValue(), false); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const float d = std::abs (w.deltaY) > 1.0e-6f ? w.deltaY : w.deltaX;
        setNormalised (target + d * (w.isReversed ? -1.0f : 1.0f) * (e.mods.isShiftDown() ? 0.01f : 0.05f), false);
    }

private:
    float angleFor (float v) const { return style.startAngle + v * (style.endAngle - style.startAngle); }

    void setNormalised (float v, bool inGesture)
    {
        target = juce::jlimit (0.0f, 1.0f, v);
        const auto plain = param.convertFrom0to1 (target);
        if (inGesture) attachment.setValueAsPartOfGesture (plain);
        else           attachment.setValueAsCompleteGesture (plain);
    }

    float currentScale() const
    {
        if (forcedScale > 0.0f) return forcedScale;
        return juce::jlimit (1.0f, 4.0f, juce::jmax ((float) juce::Component::getApproximateScaleFactorForComponent (this), paintScale));
    }

    static juce::Image fit (const juce::Image& src, int px)
    {
        if (src.isNull() || px <= 0) return {};
        juce::Image cur = src;
        while (cur.getWidth() / 2 >= px)                 // jamais plus de 2x d'un coup
        {
            juce::Image half (juce::Image::ARGB, cur.getWidth() / 2, cur.getHeight() / 2, true);
            juce::Graphics g (half);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (cur, half.getBounds().toFloat());
            cur = half;
        }
        juce::Image out (juce::Image::ARGB, px, px, true);
        juce::Graphics g (out);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (cur, juce::Rectangle<float> (0.0f, 0.0f, (float) px, (float) px), juce::RectanglePlacement::centred);
        return out;
    }

    juce::AffineTransform place (const juce::Image& img, juce::Point<float> c, float a) const
    {
        return juce::AffineTransform::translation (-img.getWidth() * 0.5f, -img.getHeight() * 0.5f)
                   .scaled (1.0f / scale).rotated (a).translated (c.x, c.y);
    }

    void timerCallback() override
    {
        if (++scaleTick >= 8)
        {
            scaleTick = 0;
            if (std::abs (currentScale() - scale) > 0.01f && resizeSettle == 0) resizeSettle = 1;
        }
        if (resizeSettle > 0 && --resizeSettle == 0) { rebuildCache(); dirty = true; }

        const auto a = angleFor (target);
        if ((dirty || std::abs (a - drawnAngle) > 1.0e-4f) && stack.isValid())
        {
            renderFrame (a);
            drawnAngle = a; dirty = false;
            repaint();
        }
    }

    void renderFrame (float a)
    {
        const int w = juce::roundToInt (getWidth() * scale), h = juce::roundToInt (getHeight() * scale);
        if (w <= 0 || h <= 0) return;
        if (frame.getWidth() != w || frame.getHeight() != h) frame = juce::Image (juce::Image::ARGB, w, h, true);
        frame.clear (frame.getBounds());
        juce::Graphics g (frame);
        g.addTransform (juce::AffineTransform::scale (scale));
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        const auto b = getLocalBounds().toFloat();
        const auto d = juce::jmin (b.getWidth(), b.getHeight());
        const auto c = b.getCentre();
        if (shadowCache.isValid()) g.drawImageTransformed (shadowCache, place (shadowCache, c + style.shadowOffset * d, a), false);
        g.drawImageTransformed (stack, place (stack, c, a), false);
        if (highlightCache.isValid()) g.drawImageTransformed (highlightCache, place (highlightCache, c, 0.0f), false);
    }

    void rebuildCache()
    {
        scale = currentScale();
        const int px = juce::roundToInt (juce::jmin (getWidth(), getHeight()) * scale);
        if (px <= 0) return;
        shadowCache = fit (layers.shadow, px);
        highlightCache = fit (layers.highlight, px);
        stack = juce::Image (juce::Image::ARGB, px, px, true);
        juce::Graphics g (stack);
        for (auto* l : { &layers.crown, &layers.cap, &layers.wear, &layers.marker })
            if (l->isValid()) g.drawImageAt (fit (*l, px), 0, 0);
    }

    juce::RangedAudioParameter& param;
    Layers layers;
    Style style;
    juce::ParameterAttachment attachment;
    juce::Image stack, shadowCache, highlightCache, frame;
    float scale = 1.0f, target = 0.0f, lastY = 0.0f, paintScale = 0.0f, forcedScale = 0.0f;
    float drawnAngle = 1.0e9f;
    int resizeSettle = 0, scaleTick = 0;
    bool dragging = false, dirty = true;
};
} // namespace nh
